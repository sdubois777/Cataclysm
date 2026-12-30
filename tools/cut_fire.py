"""The fire of one cut of a blade, as one surface: the shader words and the numbers of each kind.

`tools/generate_body_materials.py` builds a material from them for each entry of `CUTS`, and `tools/generate_skill_effects.py` (`cut`) lays one sprite
of it in the plane of the cut. Nothing here needs the editor, so the tests read it and a script outside the engine can draw it.

WHY THE WORDS ARE OUR OWN. `M_FX_Sprite` shows a picture and eats it away as the particle's alpha falls. A picture of an arc shown that way was a
smooth filled band, pale yellow over most of its width, with a blunt head (the Greatsword's film of 2026-12-30, second version: "a smooth pale yellow
banana with a cut-off end"). A row of flame sprites along an arc has no clean outer edge and no point at its ends. So the whole cut is drawn at once:
a clean part of a circle outside, white-hot only as a thin line there, then the damage type's colour, then dark tongues that trail inward and back
against the swing, and a point at both ends.

THE PARTICLE'S ALPHA IS ITS AGE: 1 at its birth and 0 at its end. For the first `SWEEP` of its life the fire is drawn from the cut's beginning to
its end with the blade; after that it dies from its beginning, the white line first.

    HALF      the cut reaches this many radians to each side of straight ahead
    SWEEP     the share of the sprite's life in which the blade passes from one end to the other
    WIDTH     how wide the fire is at its widest, as a share of the radius: with 0.5 it reaches halfway in to the user
    POINT     each end runs out to a point over this share of the length
    ALONG, ACROSS, LEAN   how often the noise repeats along the cut and across it, and how far a tongue leans back against the swing
    TEAR      how much shorter the shortest tongue is than the longest
    RAGGED    how soon behind the outer edge the fire has gaps
    FALL      how fast it cools inward: above 1 the hot part is narrow
    LINE      the white-hot line's width as a share of the fire's width at that place
    STREAKS   1 draws fine streaks along the sweep with dark between them; 0 draws tongues
    GAP       with streaks: how much of it is dark
    HOT       how bright the white-hot line is
    COVER     how much of what lies behind it the fire hides
"""
from __future__ import annotations

import math

CUTS = {
    # BACKSWING: ONE WIDE, CLEAN ARC OF FIRE. Half the radius wide, so at 450 cm its tongues end where the sword's tip is.
    "M_FX_CutWide": {"HALF": 1.2217, "SWEEP": 0.2444, "WIDTH": 0.5, "POINT": 0.3, "ALONG": 6.0, "LEAN": 1.3, "ACROSS": 0.5, "SPEED": 0.25, "TEAR": 0.8,
                     "FINER": 2.7, "RAGGED": 2.2, "FALL": 1.3, "LINE": 0.08, "STREAKS": 0.0, "GAP": 0.5, "HOT": 2.6, "COVER": 0.9},
    # THE BASIC ATTACK: LONG, CLEAN AND THIN, fine streaks along the sweep and never a filled band.
    "M_FX_CutThin": {"HALF": 1.2217, "SWEEP": 0.31, "WIDTH": 0.13, "POINT": 0.32, "ALONG": 0.45, "LEAN": 0.0, "ACROSS": 2.6, "SPEED": 0.1, "TEAR": 0.55,
                     "FINER": 2.3, "RAGGED": 2.0, "FALL": 0.6, "LINE": 0.1, "STREAKS": 1.0, "GAP": 0.8, "HOT": 2.4, "COVER": 0.85},
}

#: The outer edge lies at this share of the half sprite, so that nothing is cut off at the sprite's own edge.
EDGE_AT = 0.96

WORDS = """
// ONE CUT OF FIRE AS ONE SURFACE, in the plane of the cut. Up in the picture is ahead of the user and right is the user's right; the cut begins
// on the right and ends on the left, HALF radians to each side. The particle's alpha is 1 at its birth and 0 at its end.
float2 Place = (UV - 0.5) * 2.0;
float Radius = length(Place) / EDGE_AT;
float Far = 0.5 - atan2(Place.x, -Place.y) / (2.0 * HALF);
float Age = 1.0 - Alpha;
float Swept = Age / SWEEP;
float Dies = saturate((Age - SWEEP) / (1.0 - SWEEP));
// A POINT AT BOTH ENDS, at the blade while it is swept, and at its beginning while it dies from there.
float Ends = smoothstep(0.0, POINT, Far) * smoothstep(0.0, POINT, 1.0 - Far);
float Front = smoothstep(0.0, 0.14, Swept * 1.14 - Far);
float Back = smoothstep(0.0, 0.3, Far + 0.3 - Dies * 1.3);
float Band = WIDTH * Ends * Front * Back;
float Deep = (1.0 - Radius) / max(Band, 0.0005);
// TONGUES: the noise long across the fire and leaning back against the swing, or long along it as fine streaks.
float2 At = float2(Far * ALONG + Deep * LEAN + Own * 7.31, Deep * ACROSS + Own * 3.17 - Now * SPEED);
float Coarse = Noise.Sample(NoiseSampler, At).r, Fine = Noise.Sample(NoiseSampler, At * FINER + float2(0.5, Now * SPEED * 0.6)).r;
// EACH TONGUE AS LONG AS THE COARSE NOISE SAYS, and torn by both where it is cooler: whole at the outer edge, gaps toward its inner end.
float Inner = 1.0 - (TEAR + (1.0 - TEAR) * 0.7 * Dies) * (1.0 - smoothstep(0.2, 0.8, Coarse));
float Depth = saturate(Deep / max(Inner, 0.05));
float Torn = saturate(Coarse * Fine * 3.0);
float Warm = pow(1.0 - Depth, FALL) * lerp(1.0, 0.2 + 1.35 * Torn, saturate(0.25 + Deep * RAGGED + Dies)) * (1.0 - 0.6 * Dies);
// WHITE-HOT ONLY AS A THIN LINE ON THE CLEAN OUTER EDGE; it is the first to go.
float Hottest = (1.0 - smoothstep(LINE * 0.5, LINE, Deep)) * (1.0 - Dies) * (1.0 - Dies);
float Seen = smoothstep(0.0, 0.004, 1.0 - Radius) * step(Far, 0.9999) * step(0.0001, Far) * smoothstep(0.06, 0.24, Warm)
    * lerp(1.0, smoothstep(GAP - 0.2, GAP + 0.2, Torn + Hottest), STREAKS);
// DARK RED WHERE IT IS COOL, THE COLOUR ITSELF MADE DEEPER WHERE IT IS WARM, and nothing of it pale but the line.
float3 Dark = Colour * float3(0.42, 0.2, 0.16);
float3 Fire = lerp(Dark * (0.3 + Warm), Colour * float3(1.0, 0.8, 0.65) * (0.25 + 0.55 * Warm), smoothstep(0.3, 0.8, Warm));
Fire = lerp(Fire, float3(1.0, 0.82, 0.55) * HOT, Hottest);
Cover = Seen * COVER;
return Fire * Seen;
"""


def words(name: str) -> str:
    """The shader words of one kind of cut, its numbers first."""
    return "".join(f"const float {key} = {float(value)};\n" for key, value in {**CUTS[name], "EDGE_AT": EDGE_AT}.items()) + WORDS


def smoothstep(low: float, high: float, value: float) -> float:
    share = min(max((value - low) / (high - low), 0.0), 1.0)
    return share * share * (3.0 - 2.0 * share)


def band(name: str, far: float, age: float) -> float:
    """How wide the fire is, as a share of the radius, `far` of the way from the cut's beginning to its end, at `age` of the sprite's life.

    The same arithmetic as `Band` in the words, which a test holds to it.
    """
    its = CUTS[name]
    swept, dies = age / its["SWEEP"], min(max((age - its["SWEEP"]) / (1.0 - its["SWEEP"]), 0.0), 1.0)
    ends = smoothstep(0.0, its["POINT"], far) * smoothstep(0.0, its["POINT"], 1.0 - far)
    return its["WIDTH"] * ends * smoothstep(0.0, 0.14, swept * 1.14 - far) * smoothstep(0.0, 0.3, far + 0.3 - dies * 1.3)


def degrees(name: str) -> float:
    return math.degrees(2.0 * CUTS[name]["HALF"])
