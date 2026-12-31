"""Death's silent village in the engine: its pictures, its two materials and its 142 models, all our own. Runs inside the editor:

    python tools/models/village_bake.py ...                       the 14 surfaces as pictures (`CATACLYSM_VILLAGE_PICTURES`)
    blender ... --python tools/models/village_export.py -- <folder>   the pieces as FBX   (`CATACLYSM_VILLAGE_PIECES`)
    python tools/village_noise.py <that folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_village.py

Everything is made again from scratch into `/Game/Models/Village`, which the packaged game takes in; `ACataclysmVillageGround`
wears it. `CATACLYSM_VILLAGE_ONLY=materials` makes the materials alone, from the pictures already in the game.

TWO MATERIALS (`docs/Death_Village_Plan.md`, "To build this in the engine").

`M_Village_Piece`, and an instance of it for each look a piece has (`MI_Village_wood` ...): the look's picture, times the corner's
tone, frost where the face looks up; each instance of a piece lies on another part of its picture. NOTHING OF A PIECE IS DRAWN
NEARER TO THE CAMERA THAN 5 TO 6.2 M (`village_measure.NOT_DRAWN`): there it thins out by a pattern of points and is gone, so
that a tree or a roof never hides a fight; its shadow stays whole. The camera is 7.8 m over the ground, so only what is higher
than 1.6 m can come that near.

`M_Village_Ground`, after `village_draw.ground_look`: the game gives it four pictures of the floor (`Wide`: where frost lies,
the lee, the dry backs, a point a metre; `Fine` and `Fine2`: worn, mud, fresh earth, soot, ice, the road, its churned band, a
point every half metre; `Lane`: how far along the road a place lies and how far to its side) and reads them by the place in the
world. An open grave's own strip wears it too and tells its fresh earth and its depth by its corners' colour.

WHERE THE GAME DIFFERS FROM THE DRAWING, as the order of 2026-12-30 asks:
- the frost's rim and its isles come from `T_Village_noise` read at 2.7 m and 0.9 m lumps, not from the cells of `which`;
- the lane is the trodden earth made darker, with wide shallow ruts, not the drawing's blue-black band with thin lines;
- the bare earth carries the dead grass's straw in lumps of 10 to 40 cm wherever nobody walked;
- fresh wood (the look `coffin`) is at most 1.3 times as light as the ground on the screen, 1.6 in the makers' yard; stone's
  lit tops are at most 100 of 255; frost on a piece is as light as frost on the ground, where the drawing's was near white.
Every number of that is in `LOOKS`, `GROUND_PARTS` and `FROSTED` below. NONE OF THEM HAS BEEN SEEN IN THE ENGINE YET.
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Models/Village"
KINDS = ("colour", "normal", "rough_height")
#: The 14 surfaces (`village_surfaces.PICTURES`) and how many cm each covers, across and up
SURFACES = {"earth_a": (800, 800), "earth_b": (640, 640), "trodden": (512, 512), "dug": (400, 400), "road": (512, 2048), "boards": (400, 400), "shakes": (400, 400),
            "coffin": (400, 400), "field_stone": (400, 400), "chapel_stone": (400, 400), "grave_stone": (400, 400), "bone": (400, 400), "cloth": (400, 400), "bark": (400, 400)}
#: FROST ON A PIECE: the ground's frost is 0.137 as light (the picture `earth_a`); the drawing's was 0.32 and stood out white on every roof
FROSTED = "float3(0.165, 0.177, 0.190)"
MOSS = "float3(0.020, 0.027, 0.012)"
#: EVERY LOOK WITH A PICTURE: its picture; how dark its darkest and lightest tone are; `Dark`, by which the whole is darkened;
#: how much frost lies on what looks up; how much moss; and whether the piece's place (the makers' yard) lightens it.
#: `Dark`: stone 0.60 in the drawing gave lit tops of 103 to 127 of 255, and 100 is the most the order allows: 0.60 x (100 / 127) ^ 2.2.
#: Fresh wood: the picture is 0.183 as light and the ground 0.085; 1.3 times on the screen is 1.78 times as light, so the lightest
#: coffin (tone 1.15) is 0.151: 0.151 / 0.183 / 1.15.
LOOKS = {"wood": ("boards", 0.62, 1.38, 1.0, 0.40, 0.0, 0.0), "roof": ("shakes", 0.50, 1.45, 1.0, 0.62, 0.35, 0.0), "coffin": ("coffin", 0.62, 1.15, 0.72, 0.22, 0.0, 1.0),
         "stone": ("field_stone", 0.62, 1.38, 0.36, 0.20, 0.10, 0.0), "mortar": ("chapel_stone", 0.62, 1.38, 0.45, 0.0, 0.0, 0.0), "grave": ("grave_stone", 0.62, 1.38, 0.36, 0.15, 0.10, 0.0),
         "bark": ("bark", 0.90, 1.10, 1.0, 0.22, 0.0, 0.0), "thorn": ("bark", 0.62, 1.38, 1.0, 0.30, 0.0, 0.0), "rope": ("cloth", 0.62, 1.38, 1.0, 0.0, 0.0, 0.0),
         "linen": ("cloth", 0.62, 1.38, 1.0, 0.0, 0.0, 0.0), "bone": ("bone", 0.62, 1.38, 0.80, 0.0, 0.0, 0.0), "clod": ("dug", 0.62, 1.38, 1.0, 0.0, 0.0, 0.0)}
#: Looks that are one colour (`village_draw.PLAIN`): colour, roughness, how much it is metal
PLAIN = {"iron": ((0.050, 0.037, 0.028), 0.8, 0.5), "dark": ((0.003, 0.003, 0.004), 0.2, 0.0), "ware": ((0.140, 0.118, 0.094), 0.75, 0.0), "root": ((0.060, 0.043, 0.030), 0.9, 0.0),
         "carved": ((0.050, 0.048, 0.043), 0.95, 0.0), "leather": ((0.075, 0.046, 0.028), 0.65, 0.0)}
#: What a slot wears that is not an instance of the pieces' material
OTHER = {"ground": "M_Village_Ground", "grass": "M_Village_Tuft", "pebble": "M_Village_Pebble", "flame": "M_Village_Flame", "prints": "M_Village_Prints"}
#: Between these distances from the camera, in cm, a piece thins out and is gone (`village_measure.NOT_DRAWN`)
NOT_DRAWN = (500.0, 620.0)
#: What the game tells the ground's material about a floor, and what stands there until it does: where the floor's corner lies, how
#: far apart the points of its pictures are, and how many there are
FLOOR = {"FromX": 0.0, "FromY": 0.0, "Step": 50.0, "Points": 545.0, "WideStep": 100.0, "WidePoints": 273.0}
#: THE GROUND'S NUMBERS, the drawing's unless said (`village_draw`): the olive under the bare earth and how much of it; how far the
#: frost's rim reaches and how much of the earth it covers; what moves the rim and by how much; the lane, soot, ice and the pit.
GROUND_PARTS = {
    "OLIVE": "float3(0.040, 0.034, 0.017)", "EARTH_OLIVE": "0.38", "TRODDEN_OLIVE": "0.30", "SOFT_LOW": "0.415", "SOFT_HIGH": "0.585", "THICKEST": "0.90", "THROUGH": "0.5",
    # THE GAME'S: lumps of 10 cm, of half a metre, of 2.7 m and of 0.9 m move the rim.
    "SPECK": "0.20", "RAGGED": "0.26", "ISLES_WIDE": "0.30", "ISLES_SMALL": "0.24",
    "LEE": "0.12", "WORN": "0.55", "DRY": "0.50", "FRESH": "0.60", "SOOT_KEEPS": "0.80", "SOOT_COVER": "0.88", "SOOT": "float3(0.0065, 0.0062, 0.0064)",
    # THE GAME'S LANE: the trodden earth at so much of its lightness covers so much of the band; the ruts' picture so strongly, read
    # so many of its smaller copies down (wide and shallow), and so much of the earth's relief is smoothed away in them.
    "CHURNED_DARK": "0.62", "CHURNED_COVER": "0.72", "RUTS": "0.75", "RUTS_SOFT": "1.5", "RUTS_RELIEF": "0.5",
    # THE GAME'S GRASS: the dead grass's two colours, and how much of the bare earth they cover where nobody walked.
    "STRAW_DARK": "float3(0.060, 0.046, 0.028)", "STRAW_LIGHT": "float3(0.165, 0.138, 0.087)",
    "ICE": "float3(0.012, 0.016, 0.022)", "ICE_FROST": "float3(0.150, 0.162, 0.175)", "PIT": "float3(0.0045, 0.0040, 0.0036)",
    "BARE_ROUGH": "0.92", "FROST_ROUGH": "0.80",
}

#: THE SMALL SCENE'S LOOK IN THE WHOLE VILLAGE (the order of 2026-12-31, in one go): its pictures, made by
#: `tools/generate_village_small.py`, lie in this folder. Where one of them is missing the village keeps the look it was first drawn with.
SMALL = f"{HERE}/Small"
SMALL_PICTURES = ("grass_colour", "frosted_colour", "grass_slopes", "frosted_slopes", "bare_colour", "ice_colour", "rut_masks", "torn", "straw",
                  "old_wood_colour", "old_wood_slopes", "old_wood_mask", "bark_colour", "bark_slopes", "bark_mask")
#: Frost on a piece and on the road, as the small scene has it (`generate_village_small.FROST`)
SMALL_FROST = "float3(0.40, 0.41, 0.42)"
#: WHAT WAS DRAWN FOR THE FIRST NIGHT IS LIT SO MANY TIMES under the accepted one, which is about a fifth as strong: the small
#: scene's dead grass is 0.133 as light and the first earth was 0.072 (the pictures' means, measured 2026-12-31), so every picture
#: and colour that stays stands to the ground as it stood. A JUDGEMENT, seen in one film only.
OLD_LIGHT = 1.85
#: The looks that take a picture of the small scene: the picture, its darkest and lightest tone (`generate_village_small.SKIN`), and
#: how many times a piece's own unfolding (4 m a picture) holds it (the small scene's pictures are 2 m)
SMALL_LOOKS = {"wood": ("old_wood", 0.84, 1.16, 2.0), "bark": ("bark", 0.84, 1.16, 2.0)}
#: The small scene's own tree where the plan has one: its bark is unfolded in metres, and its twigs are one dark colour
SMALL_TREE = {"small_bark": ("bark", 0.84, 1.16, 0.5)}
SMALL_TWIG = ((0.050, 0.044, 0.038), 0.9, 0.0)


def small_is_there() -> bool:
    missing = [name for name in SMALL_PICTURES if not unreal.EditorAssetLibrary.does_asset_exist(f"{SMALL}/T_Small_{name}")]
    if missing:
        unreal.log_warning(f"VILLAGE: THE SMALL SCENE'S LOOK IS LEFT OUT, the village keeps its first look: not in {SMALL}: {', '.join(missing)}")
    return not missing


# THE GROUND WITH THE SMALL SCENE'S PICTURES: three parts of `GROUND` are written anew, and what stays of the first night is lit `OLD_LIGHT` times.
SMALL_EARTH = """
float2 OnTrodden = Turned.On(At, 512, -0.31);
// THE SMALL SCENE'S FLOOR: dead grass, and frosted grass where frost lies, each in two lays of the same tile, the second turned and
// at another size, so that the eye finds no tile coming again.
float2 Lay = float2(Where.y, -Where.x);
float2 On1 = Lay / 300.0;
float2 On2 = float2(Lay.x * 0.829 - Lay.y * 0.559, Lay.x * 0.559 + Lay.y * 0.829) / 437.0 + 0.37;
float Second = smoothstep(0.42, 0.58, Torn.Sample(NoiseSampler, Lay / 2300.0 + 0.11).r);
float3 White = lerp(FrostedC.Sample(GrassCSampler, On1).rgb, FrostedC.Sample(GrassCSampler, On2).rgb, Second);
float3 Brown = lerp(GrassC.Sample(GrassCSampler, On1).rgb, GrassC.Sample(GrassCSampler, On2).rgb, Second) * lerp(0.86, 1.10, smoothstep(0.25, 0.75, Region));
float3 Colour = lerp(Brown, White, Frost);
float Coarse = lerp(0.92, 0.62, Frost);
float2 S1 = lerp(GrassS.Sample(GrassSSampler, On1).rg, FrostedS.Sample(GrassSSampler, On1).rg, Frost) * 2 - 1;
float2 S2 = lerp(GrassS.Sample(GrassSSampler, On2).rg, FrostedS.Sample(GrassSSampler, On2).rg, Frost) * 2 - 1;
// A SLOPE of the second lay is turned back; green is up the picture. Then from the drawing's right and up to the world's X and Y.
float2 Laid = lerp(float2(S1.r, -S1.g), float2(S2.r * 0.829 - S2.g * 0.559, -S2.r * 0.559 - S2.g * 0.829), Second);
float2 Way = float2(-Laid.y, Laid.x);
"""
SMALL_LANE = """
// THE LANE IS THE SMALL SCENE'S ROAD: bare earth, darker in the ruts' bottoms but never black, ice where water stood in a rut, less
// frost on it and none in the ruts. Its strip of 4 x 8 m lies along the road by the lane's own measure. ITS RUTS ARE SEEN BY THEIR
// COLOUR ONLY: which way the road runs at a point is not told to the material, so their slopes are left out.
float2 OnRut = float2((Run.g * 65535.0 - 32768.0) / 2.0 / 400.0 + 0.5, -Run.r * 65535.0 / 800.0);
float3 M = RutM.SampleBias(GrassCSampler, OnRut, RUTS_SOFT).rgb;
float Band = saturate(max(Churn * CHURNED_COVER, On * M.b));
float Bottom = On * M.r, Stood = On * saturate(M.g * 2.5), Inside = On * smoothstep(0.55, 1.0, M.g);
float3 Bare = BareC.Sample(GrassCSampler, Lay / 200.0).rgb * EARTH_LIGHT * lerp(1.0, RUT_DARK, Bottom) * lerp(1.0, 0.72, Stood);
float FrostOnRoad = Frost * 0.4 * (1 - Bottom) * (1 - Stood);
float3 Earth = lerp(lerp(Bare, IceC.Sample(GrassCSampler, Lay / 100.0).rgb, Inside * 0.85), FROST_SMALL, FrostOnRoad * 0.88);
Colour = lerp(Colour, Earth, Band);
Coarse = lerp(Coarse, lerp(lerp(0.90, 0.62, FrostOnRoad), 0.55, Stood), Band);
Way *= 1 - Band * RUTS_RELIEF;
"""


def small_ground(words: str) -> str:
    """`GROUND` with the small scene's floor and road in it. Each part it replaces must be found exactly once."""
    def between(first: str, last: str, new: str) -> None:
        nonlocal words
        if words.count(first) != 1 or words.count(last) != 1:
            fx.stop(f"the ground's words have changed: {first[:40]!r} or {last[:40]!r} is not there once")
        a, b = words.index(first), words.index(last) + len(last)
        words = words[:a] + new.strip("\n") + words[b:]

    between("float2 OnWhite = ", "Turned.Slope(EarthASlopes.Sample(EarthASlopesSampler, OnWhite).rg * 2 - 1, 0.0), Frost);", SMALL_EARTH)
    between("// THE LANE is a churned band", "Way *= 1 - InRuts * RUTS_RELIEF;", SMALL_LANE)
    for old, new in (("float3 Trod = lerp(TroddenColour.Sample(EarthASampler, OnTrodden).rgb, OLIVE, TRODDEN_OLIVE);",
                      "float3 Trod = lerp(TroddenColour.Sample(EarthASampler, OnTrodden).rgb, OLIVE, TRODDEN_OLIVE) * OLD_LIGHT;"),
                     ("DugColour.Sample(EarthASampler, Turned.On(At, 400, 0.9)).rgb, Fresh", "DugColour.Sample(EarthASampler, Turned.On(At, 400, 0.9)).rgb * OLD_LIGHT, Fresh"),
                     ("Colour = lerp(Colour, SOOT, Soot", "Colour = lerp(Colour, SOOT * OLD_LIGHT, Soot"),
                     ("lerp(ICE, ICE_FROST, Lumps * 0.55), Sheet);", "lerp(ICE, ICE_FROST, Lumps * 0.55) * OLD_LIGHT, Sheet);"),
                     ("Colour = lerp(Colour, PIT, Pit", "Colour = lerp(Colour, PIT * OLD_LIGHT, Pit")):
        if words.count(old) != 1:
            fx.stop(f"the ground's words have changed: {old[:50]!r} is not there once")
        words = words.replace(old, new)
    return words.replace("EarthASampler", "GrassCSampler")


TURNS = """
struct FTurned
{
    // A place of the drawing (across, then up, in cm) on a picture `Size` cm wide that is turned by `Angle`: what `village_draw.by_place` gives.
    float2 On(float2 At, float2 Size, float Angle)
    {
        float S, C;
        sincos(Angle, S, C);
        float2 P = At / Size;
        P = float2(C * P.x - S * P.y, S * P.x + C * P.y);
        // A picture's first row is its top in the engine and its bottom in the drawing.
        return float2(P.x, -P.y);
    }
    // What a picture of slopes says there, as a direction in the game's world: the game's X is up the drawing, its Y across.
    float2 Slope(float2 Way, float Angle)
    {
        float S, C;
        sincos(-Angle, S, C);
        // Green points down the picture in the engine, which is down the drawing before the turn.
        float2 D = float2(Way.x, -Way.y);
        D = float2(C * D.x - S * D.y, S * D.x + C * D.y);
        return float2(D.y, D.x);
    }
};
FTurned Turned;
"""

GROUND = TURNS + """
float2 At = Where.yx;
float2 Wider = ((Where.xy - float2(FromX, FromY)) / WideStep + 0.5) / WidePoints;
float2 Finer = ((Where.xy - float2(FromX, FromY)) / Step + 0.5) / Points;
float3 Far = Wide.SampleLevel(WideSampler, Wider, 0).rgb;
float4 Near = Fine.SampleLevel(WideSampler, Finer, 0);
float3 More = Fine2.SampleLevel(WideSampler, Finer, 0).rgb;
float2 Run = Lane.SampleLevel(WideSampler, Finer, 0).rg;

// AN OPEN GRAVE'S OWN STRIP says so in blue, its fresh earth in red and its depth in green. No road, soot, ice or dry back lies on it.
float Strip = Tint.b, Land = 1 - Strip;
float Cold = Far.r, Lee = Far.g, Dry = Far.b * Land;
float Worn = Near.r, Mud = Near.g, Fresh = max(Near.b, Tint.r * Strip), Soot = Near.a * Land;
float Spilt = More.r * Land, On = More.g * Land, Churn = More.b * Land;
float Pit = lerp(saturate((Fresh - 0.45) / 0.55), Tint.g, Strip);

// CHANCE in the world at five sizes: lumps of half a metre (the frost's own), of 10 cm, of 2.7 m, of 0.9 m, and of 21 m.
float Lumps = Noise.Sample(NoiseSampler, Turned.On(At, 400, 0.6)).g;
float Speck = Noise.Sample(NoiseSampler, Turned.On(At, 320, 1.7)).b;
float Wide1 = Noise.Sample(NoiseSampler, Turned.On(At, 2160, 0.9)).r;
float Small1 = Noise.Sample(NoiseSampler, Turned.On(At, 720, 2.1)).r;
float Region = Noise.Sample(NoiseSampler, Turned.On(At, 16800, 0.7)).g;

// WHERE FROST LIES the land says; its rim is torn and breaks into isles.
float Much = Cold + (Speck - 0.5) * SPECK + (Lumps - 0.5) * RAGGED + (Wide1 - 0.5) * ISLES_WIDE + (Small1 - 0.5) * ISLES_SMALL;
Much += Lee * LEE - Worn * WORN - Soot * SOOT_KEEPS - Dry * DRY - Fresh * FRESH;
float Frost = smoothstep(SOFT_LOW, SOFT_HIGH, Much) * lerp(THROUGH, 1.0, smoothstep(0.2, 0.8, Lumps)) * THICKEST;

float2 OnWhite = Turned.On(At, 800, 0.0), OnBrown = Turned.On(At, 640, 0.47), OnTrodden = Turned.On(At, 512, -0.31);
float3 White = EarthA.Sample(EarthASampler, OnWhite).rgb;
float3 Brown = lerp(EarthB.Sample(EarthASampler, OnBrown).rgb, OLIVE, EARTH_OLIVE) * lerp(0.74, 1.16, smoothstep(0.25, 0.75, Region));
// DEAD GRASS where nobody walked: straw in lumps of 10 to 40 cm, under the tufts that stand in it.
float Blades = Noise.Sample(NoiseSampler, Turned.On(At, 320, 0.25)).r, Fine1 = Noise.Sample(NoiseSampler, Turned.On(At, 90, 1.1)).b;
float Walked = saturate(max(max(Worn, Mud), max(max(On, Churn), Fresh)) * 1.6);
float Grown = Grass * (1 - Walked) * smoothstep(0.30, 0.62, Blades * 0.7 + Fine1 * 0.3);
Brown = lerp(Brown, lerp(STRAW_DARK, STRAW_LIGHT, Fine1), Grown);
float3 Colour = lerp(Brown, White, Frost);
float Coarse = lerp(BARE_ROUGH, FROST_ROUGH, Frost);
float2 Way = lerp(Turned.Slope(EarthBSlopes.Sample(EarthASlopesSampler, OnBrown).rg * 2 - 1, 0.47), Turned.Slope(EarthASlopes.Sample(EarthASlopesSampler, OnWhite).rg * 2 - 1, 0.0), Frost);

// MUD before the doors and the worn paths, then dug earth.
float Wet = max(Mud, Worn * 0.75);
float3 Trod = lerp(TroddenColour.Sample(EarthASampler, OnTrodden).rgb, OLIVE, TRODDEN_OLIVE);
Colour = lerp(Colour, Trod, Wet);
Coarse = lerp(Coarse, TroddenMask.Sample(EarthASampler, OnTrodden).r, Wet);
Colour = lerp(Colour, DugColour.Sample(EarthASampler, Turned.On(At, 400, 0.9)).rgb, Fresh * 0.95);

// THE LANE is a churned band of the trodden earth, darker; the road's own picture lies in its ruts, wide and shallow.
Colour = lerp(Colour, Trod * CHURNED_DARK, Churn * CHURNED_COVER);
Coarse = lerp(Coarse, 0.80, Churn);
// `Lane` holds centimetres along the road, and half centimetres to its side from 32768: the road's picture is 512 cm wide and 2048 long.
float2 OnRoad = float2((Run.g * 65535.0 - 32768.0) / 2.0 / 512.0 + 0.5, -Run.r * 65535.0 / 2048.0);
float3 Ruts = RoadMask.SampleBias(EarthASampler, OnRoad, RUTS_SOFT).rgb;
float InRuts = On * RUTS * Ruts.b;
Colour = lerp(Colour, RoadColour.SampleBias(EarthASampler, OnRoad, RUTS_SOFT).rgb, InRuts);
Coarse = lerp(Coarse, Ruts.r, InRuts);
// SHALLOW: the ruts are seen by their colour; the earth's own relief is taken away in them.
Way *= 1 - InRuts * RUTS_RELIEF;

Colour = lerp(Colour, SOOT, Soot * SOOT_COVER);
Coarse = lerp(Coarse, 0.95, Soot);
// A SHEET OF ICE where water was spilt: dark, with frost grown on it from its edge.
float Sheet = smoothstep(0.44, 0.56, Spilt + (Lumps - 0.5) * 0.35);
Colour = lerp(Colour, lerp(ICE, ICE_FROST, Lumps * 0.55), Sheet);
Coarse = lerp(Coarse, lerp(0.45, 0.7, Lumps), Sheet);
Way *= 1 - Sheet;
Colour = lerp(Colour, PIT, Pit * 0.70);

Skin = normalize(N + float3(Way * Relief, 0));
Rough = Coarse;
return Colour * Bright;
"""

PIECE = """
// EACH INSTANCE lies on another part of its picture.
float2 At = UV * Scale + frac(Luck * float2(37.13, 91.71));
float3 Seen = Colour.Sample(ColourSampler, At).rgb * lerp(ToneLow, ToneHigh, Tone.r) * Dark * lerp(1.0, Lighter, ByPlace);
float3 Told = Mask.Sample(ColourSampler, At).rgb;
Seen = lerp(Seen, Plain.rgb, Flat);
// MOSS in patches and FROST on what looks up, each by the place in the world.
float Up = saturate((N.z - 0.25) / 0.55);
float3 Chance = Noise.Sample(NoiseSampler, Where.xy / 900).rgb;
Seen = lerp(Seen, MOSS, Moss * Up * smoothstep(0.55, 0.75, Chance.g));
Seen = lerp(Seen, FROSTED, Frost * Up * smoothstep(0.15, 0.85, Noise.Sample(NoiseSampler, Where.xy / 400).r));
Rough = lerp(Told.r, PlainRough, Flat);
float2 Way = Normals.Sample(NormalsSampler, At).rg * 2 - 1;
Skin = normalize(lerp(float3(Way, sqrt(saturate(1 - dot(Way, Way)))), float3(0, 0, 1), Flat));
return Seen * Bright;
"""

#: 1 where a point of the picture is drawn. NEAR THE CAMERA more and more points are left out, in a pattern that changes from point to point.
SEEN_FROM = """
float Far = saturate((distance(Where, Eye) - NearFrom) / (NearTo - NearFrom));
float Chance = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715))));
return Far > Chance ? 1.0 : 0.0;
"""

# A TUFT AS THE SMALL SCENE HAS IT: a card that carries the picture of five to nine thin blades; frost on them where the land is
# frosted and more towards the tips (the foot is at the picture's lower edge, which a file brought in has at 1).
CARD = """
float2 Wider = ((Where.xy - float2(FromX, FromY)) / WideStep + 0.5) / WidePoints;
float Cold = Wide.SampleLevel(WideSampler, Wider, 0).r;
float4 P = Straw.Sample(StrawSampler, UV);
Cover = P.a;
float3 Seen = P.rgb * lerp(0.86, 1.10, Tone.r);
return lerp(Seen, float3(0.47, 0.48, 0.49), smoothstep(0.42, 0.60, Cold) * lerp(0.45, 0.85, 1 - UV.y)) * Bright;
"""

TUFT = """
float2 Wider = ((Where.xy - float2(FromX, FromY)) / WideStep + 0.5) / WidePoints;
float Cold = Wide.SampleLevel(WideSampler, Wider, 0).r;
float3 Seen = lerp(float3(0.060, 0.046, 0.028), float3(0.225, 0.188, 0.118), Tone.r);
// FROST on the blades where the land is frosted, more towards their tips.
Seen = lerp(Seen, FROSTED, smoothstep(0.42, 0.60, Cold) * lerp(0.35, 0.75, UV.y));
return Seen * Bright;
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


def wanted_pictures() -> dict:
    """Every picture the game takes in: its name there, and the file it comes from."""
    out = {}
    for surface in SURFACES:
        out |= {f"T_Village_{surface}_colour": f"{surface}_colour.png", f"T_Village_{surface}_normal": f"{surface}_slopes.png", f"T_Village_{surface}_rough_height": f"{surface}_rough_height.png"}
    return out


def pictures(folder: pathlib.Path, pieces: pathlib.Path) -> None:
    kinds, wrap = unreal.TextureCompressionSettings, unreal.TextureAddress.TA_WRAP
    files = {name: folder / file for name, file in wanted_pictures().items()} | {"T_Village_noise": pieces / "village_noise.png", "T_Village_prints": pieces / "village_prints.png"}
    for name, file in files.items():
        import_file(file, name)
        made = there(f"{HERE}/{name}")
        slopes = name.endswith("_normal")
        # NEVER STREAMED, for the reason `generate_dungeon_stone.py` gives. A PICTURE OF SLOPES has green up, as the drawing reads it; the engine reads green down.
        for key, value in {"srgb": name.endswith("_colour"), "compression_settings": kinds.TC_NORMALMAP if slopes else kinds.TC_BC7, "address_x": wrap, "address_y": wrap, "never_stream": True,
                           "flip_green_channel": slopes}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)


def begun(name: str, tangent: bool):
    replace(f"{HERE}/M_Village_{name}")
    made = fx.create(f"M_Village_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", tangent)
    return made, fx.Graph(made)


def picture(g, name: str, sampler: str, parameter: str | None = None):
    kind = getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}")
    if parameter:
        return g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=parameter, texture=there(f"{HERE}/{name}"), sampler_type=kind)
    return g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{HERE}/{name}"), sampler_type=kind)


def number(g, name: str, value: float):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def small_picture(g, name: str, sampler: str):
    kind = getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}")
    return g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{SMALL}/T_Small_{name}"), sampler_type=kind)


def written(words: str, small: bool = False) -> str:
    """Our shader words with every number of `GROUND_PARTS`, the frost and the moss put in. With the small scene's look, its frost."""
    more = {"EARTH_LIGHT": "1.5", "RUT_DARK": "0.70", "FROST_SMALL": SMALL_FROST, "OLD_LIGHT": str(OLD_LIGHT)}
    for part, much in (GROUND_PARTS | more | {"FROSTED": SMALL_FROST if small else FROSTED, "MOSS": MOSS}).items():
        words = re.sub(rf"\b{part}\b", much, words)
    return words


def finish(g, made, seen, shine: float = 0.3) -> None:
    g.out((seen, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((seen, "Skin"), unreal.MaterialProperty.MP_NORMAL)
    g.out((seen, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(shine), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def floor_told(g) -> dict:
    """What the game tells a material about the floor: its corner, its pictures' points, and where frost lies."""
    return {name: number(g, name, value) for name, value in FLOOR.items()} | {"Wide": picture(g, "T_Village_noise", "LINEAR_COLOR", "Wide")}


def ground_material(small: bool) -> None:
    made, g = begun("Ground", False)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Tint": g.node(unreal.MaterialExpressionVertexColor)}
    asked |= floor_told(g) | {name: picture(g, "T_Village_noise", "LINEAR_COLOR", name) for name in ("Fine", "Fine2", "Lane")}
    asked |= {"Noise": picture(g, "T_Village_noise", "LINEAR_COLOR"), "EarthA": picture(g, "T_Village_earth_a_colour", "COLOR"), "EarthB": picture(g, "T_Village_earth_b_colour", "COLOR"),
              "EarthASlopes": picture(g, "T_Village_earth_a_normal", "NORMAL"), "EarthBSlopes": picture(g, "T_Village_earth_b_normal", "NORMAL"),
              "TroddenColour": picture(g, "T_Village_trodden_colour", "COLOR"), "TroddenMask": picture(g, "T_Village_trodden_rough_height", "LINEAR_COLOR"),
              "DugColour": picture(g, "T_Village_dug_colour", "COLOR"), "RoadColour": picture(g, "T_Village_road_colour", "COLOR"),
              "RoadMask": picture(g, "T_Village_road_rough_height", "LINEAR_COLOR")}
    asked |= {"Bright": number(g, "Bright", 1.0), "Grass": number(g, "Grass", 0.55), "Relief": number(g, "Relief", 1.0)}
    words = GROUND
    if small:
        for gone in ("EarthA", "EarthB", "EarthASlopes", "EarthBSlopes", "RoadColour", "RoadMask"):
            del asked[gone]
        asked |= {"GrassC": small_picture(g, "grass_colour", "COLOR"), "FrostedC": small_picture(g, "frosted_colour", "COLOR"), "GrassS": small_picture(g, "grass_slopes", "NORMAL"),
                  "FrostedS": small_picture(g, "frosted_slopes", "NORMAL"), "BareC": small_picture(g, "bare_colour", "COLOR"), "IceC": small_picture(g, "ice_colour", "COLOR"),
                  "RutM": small_picture(g, "rut_masks", "LINEAR_COLOR"), "Torn": small_picture(g, "torn", "LINEAR_COLOR")}
        words = small_ground(GROUND)
    finish(g, made, code(g, written(words, small), asked, THREE, (("Skin", THREE), ("Rough", ONE))), 0.25 if small else 0.3)


def piece_material(small: bool) -> None:
    made, g = begun("Piece", True)
    # THINNED OUT NEAR THE CAMERA, and thin cloth and twigs are seen from both sides, as the drawing draws them.
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    where = g.node(unreal.MaterialExpressionWorldPosition)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Tone": g.node(unreal.MaterialExpressionVertexColor), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Where": where,
             "Luck": g.node(unreal.MaterialExpressionPerInstanceRandom), "Lighter": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=0, const_default_value=1.0),
             "Colour": picture(g, "T_Village_boards_colour", "COLOR", "Colour"), "Normals": picture(g, "T_Village_boards_normal", "NORMAL", "Normals"),
             "Mask": picture(g, "T_Village_boards_rough_height", "LINEAR_COLOR", "Mask"), "Noise": picture(g, "T_Village_noise", "LINEAR_COLOR"),
             "Plain": g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Plain", default_value=unreal.LinearColor(0.05, 0.05, 0.05, 1.0))}
    asked |= {name: number(g, name, value) for name, value in {"ToneLow": 0.62, "ToneHigh": 1.38, "Dark": 1.0, "Frost": 0.0, "Moss": 0.0, "ByPlace": 0.0, "Flat": 0.0, "PlainRough": 0.8, "Bright": 1.0, "Scale": 1.0}.items()}
    seen = code(g, written(PIECE, small), asked, THREE, (("Skin", THREE), ("Rough", ONE)))
    g.out(number(g, "Metal", 0.0), unreal.MaterialProperty.MP_METALLIC)
    near = code(g, SEEN_FROM, {"Where": where, "Eye": g.node(unreal.MaterialExpressionCameraPositionWS), "NearFrom": number(g, "NearFrom", NOT_DRAWN[0]), "NearTo": number(g, "NearTo", NOT_DRAWN[1])}, ONE)
    # ITS SHADOW STAYS WHOLE: where the shadow is drawn, nothing is left out.
    both = g.node(unreal.MaterialExpressionShadowReplace)
    g.wire(near, both, "Default")
    g.wire(g.number(1.0), both, "Shadow")
    g.out(both, unreal.MaterialProperty.MP_OPACITY_MASK)
    finish(g, made, seen)

    def told(one, key: str, value: float) -> None:
        fx.LIBRARY.set_material_instance_scalar_parameter_value(one, key, value)
        if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, key) - value) > 1e-4:
            fx.stop(f"{one.get_name()}: {key} did not take {value}")

    # WITH THE SMALL SCENE'S LOOK: its own tree's bark and twigs; boards and bark take its pictures; what stays is lit `OLD_LIGHT` times.
    looks = LOOKS | ({"small_bark": LOOKS["bark"]} if small else {})
    plain = PLAIN | ({"twig": SMALL_TWIG} if small else {})
    taken = (SMALL_LOOKS | SMALL_TREE) if small else {}
    for look in (*looks, *plain):
        replace(f"{HERE}/MI_Village_{look}")
        one = fx.create(f"MI_Village_{look}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made)
        if look in looks:
            surface, low, high, dark, frost, moss, by_place = looks[look]
            pictures_of = [f"{HERE}/T_Village_{surface}_{kind}" for kind in KINDS]
            numbers = {"ToneLow": low, "ToneHigh": high, "Dark": dark, "Frost": frost, "Moss": moss, "ByPlace": by_place, "Bright": OLD_LIGHT if small else 1.0}
            if look in taken:
                surface, low, high, scale = taken[look]
                pictures_of = [f"{SMALL}/T_Small_{surface}_{kind}" for kind in ("colour", "slopes", "mask")]
                numbers |= {"ToneLow": low, "ToneHigh": high, "Scale": scale, "Bright": 1.0}
            for key, path in zip(("Colour", "Normals", "Mask"), pictures_of, strict=True):
                fx.LIBRARY.set_material_instance_texture_parameter_value(one, key, there(path))
            for key, value in numbers.items():
                told(one, key, value)
        else:
            colour, rough, metal = plain[look]
            fx.LIBRARY.set_material_instance_vector_parameter_value(one, "Plain", unreal.LinearColor(*colour, 1.0))
            for key, value in {"Flat": 1.0, "PlainRough": rough, "Metal": metal, "Bright": 1.0 if look == "twig" or not small else OLD_LIGHT}.items():
                told(one, key, value)
        fx.save(one)


def card_material() -> None:
    """The small scene's tuft (`generate_village_small.CARD`) for the whole village: frosted where the land is, not by its own points."""
    made, g = begun("Card", False)
    fx.set_and_check(made, "two_sided", True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    foliage = getattr(unreal.MaterialShadingModel, "MSM_TWO_SIDED_FOLIAGE", None)
    if foliage is None:
        unreal.log_warning("VILLAGE: this engine names no two-sided foliage; the tufts are lit from the front only")
    else:
        fx.set_and_check(made, "shading_model", foliage)
    # NOT ASKED BACK: the engine keeps it as a shorter number than Python's 0.35.
    made.set_editor_property("opacity_mask_clip_value", 0.35)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Tone": g.node(unreal.MaterialExpressionVertexColor),
             "Straw": small_picture(g, "straw", "COLOR"), "Bright": number(g, "Bright", 1.0)} | floor_told(g)
    seen = code(g, CARD, asked, THREE, (("Cover", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((seen, "Cover"), unreal.MaterialProperty.MP_OPACITY_MASK)
    # LIT AS THE GROUND UNDER IT: its surface looks up, also from behind.
    g.out(g.triple(0.0, 0.0, 1.0), unreal.MaterialProperty.MP_NORMAL)
    g.out(g.number(0.85), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    if foliage is not None:
        g.out(g.times((seen, "return"), g.number(0.5)), unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def small_materials(small: bool) -> None:
    # A TUFT OF DEAD GRASS: seen from both sides, lit as the ground under it, frosted where the land is.
    made, g = begun("Tuft", True)
    fx.set_and_check(made, "two_sided", True)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Tone": g.node(unreal.MaterialExpressionVertexColor), "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
             "Bright": number(g, "Bright", 1.0)} | floor_told(g)
    g.out(code(g, written(TUFT), asked, THREE), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.85), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)

    # A FINE STONE: `village_looks.stone("pebble", ...)`, darkened as the walls' stone is.
    made, g = begun("Pebble", True)
    g.out(code(g, "return lerp(float3(0.050, 0.047, 0.042), float3(0.150, 0.143, 0.130), Tone.r) * Dark;", {"Tone": g.node(unreal.MaterialExpressionVertexColor), "Dark": number(g, "Dark", 0.6 * (OLD_LIGHT if small else 1.0))}, THREE),
          unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)

    # A CANDLE'S FLAME shines by itself.
    made, g = begun("Flame", True)
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.out(code(g, "return float3(1.0, 0.62, 0.26) * Glow;", {"Glow": number(g, "Glow", 6.0)}, THREE), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)

    # A MARK OF A FOOT: earth pressed dark, as deep as its picture says.
    made, g = begun("Prints", True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Deep": picture(g, "T_Village_prints", "LINEAR_COLOR")}
    g.out(g.triple(0.014, 0.0125, 0.011), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(code(g, "return smoothstep(0.02, 0.25, Deep.Sample(DeepSampler, UV).r) * 0.62;", asked, ONE), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def wears(look: str) -> str:
    """The material of a slot `village_<look>`."""
    if look in OTHER:
        return OTHER[look]
    if look in LOOKS or look in PLAIN:
        return f"MI_Village_{look}"
    return fx.stop(f"no material is made for the look {look}")


def models(folder: pathlib.Path) -> None:
    """Every model. ONE THAT CANNOT BE MADE DOES NOT TAKE THE LATER ONES WITH IT (the tufts and the stones come last): each is
    tried, and the end names all that failed and stops with exit code 1."""
    known = json.loads((folder / "village_pieces.json").read_text())
    failed = []
    for name, told in known.items():
        try:
            model(folder, name, told)
        except (SystemExit, Exception) as why:  # noqa: BLE001 - whatever stops one model is said, and the next is made
            unreal.log_error(f"VILLAGE MODEL {name}: NOT MADE: {type(why).__name__}: {why}")
            failed.append(name)
    if failed:
        fx.stop(f"{len(failed)} of {len(known)} models of the village were NOT MADE: {', '.join(failed)}")


def model(folder: pathlib.Path, name: str, told: dict) -> None:
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    import_file(folder / f"{name}.fbx", f"SM_Village_{name}", ui)
    made = there(f"{HERE}/SM_Village_{name}")
    slots = [str(seen.material_slot_name).removeprefix("village_") for seen in made.static_materials]
    if sorted(slots) != sorted(told["slots"]):
        fx.stop(f"SM_Village_{name} has the slots {slots}, and its file was written with {told['slots']}")
    for slot, look in enumerate(slots):
        made.set_material(slot, there(f"{HERE}/{wears(look)}"))
    fx.save(made)
    size = made.get_bounding_box()
    if made.get_num_triangles(0) != told["triangles"]:
        unreal.log_warning(f"VILLAGE MODEL {name}: {made.get_num_triangles(0)} triangles in the engine, {told['triangles']} in its file")
    unreal.log(f"VILLAGE MODEL {name}: {made.get_num_triangles(0)} triangles, from {size.min} to {size.max}; its file says from {told['low']} to {told['high']}")


def build() -> None:
    if os.environ.get("CATACLYSM_VILLAGE_ONLY") != "materials":
        folder = pathlib.Path(os.environ.get("CATACLYSM_VILLAGE_PICTURES") or fx.stop("CATACLYSM_VILLAGE_PICTURES does not name the folder of the surfaces' pictures"))
        pieces = pathlib.Path(os.environ.get("CATACLYSM_VILLAGE_PIECES") or fx.stop("CATACLYSM_VILLAGE_PIECES does not name the folder of the pieces"))
        missing = [str(folder / file) for file in wanted_pictures().values() if not (folder / file).is_file()]
        missing += [str(pieces / file) for file in ("village_noise.png", "village_prints.png", "village_pieces.json") if not (pieces / file).is_file()]
        if missing:
            fx.stop(f"not there: {', '.join(missing)}")
        pictures(folder, pieces)
    small = small_is_there()
    ground_material(small)
    piece_material(small)
    small_materials(small)
    if small:
        card_material()
    else:
        # NO CARD OF AN EARLIER RUN STAYS, or the game would still sow the small scene's tufts.
        replace(f"{HERE}/M_Village_Card")
    if os.environ.get("CATACLYSM_VILLAGE_ONLY") != "materials":
        models(pieces)
    unreal.log(f"Made Death's village: its pictures, its materials and its models. THE SMALL SCENE'S LOOK: {'taken (ground, road, boards, bark, tree, tufts, frost)' if small else 'LEFT OUT'}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Death's village raised {type(error).__name__}: {error}")
        sys.exit(1)
