"""The measures of what the Void's dungeons lay on the floor: a chasm, a seal of the Hollow, the fog of the dark floor, the light that takes voidlings off.

Pure Python, because `tools/generate_void_dungeons.py` (inside the editor) and `tools/tests/test_void_dungeon_looks.py` (on GitHub) both read it. The game holds
the same figures in `CataclysmDungeonModifierEffects.h`, `CataclysmHollowSeals.h` and `CataclysmVoidFloorLooks.h`; the test compares them.
"""
from __future__ import annotations

import math

# --- a chasm of Those in the Dark -------------------------------------------------------------------------------------------------------------------

#: The ring that falls, in cm: `UCataclysmDungeonModifierEffects::ThoseInTheDarkMarkRadiusCm`. THE HOLE THAT IS SEEN NEVER REACHES PAST IT.
HOLE_CM = 200.0
#: How far the sagged, cracked floor is drawn past the ring: `ACataclysmChasm::LipCm`.
LIP_CM = 70.0
#: How far the chasm pulls: `UCataclysmDungeonModifierEffects::ThoseInTheDarkPullWithinCm`.
PULL_CM = 800.0
#: The hole's edge as a share of the ring, by its bearing: a middle and three waves of (how much, how many round, where it begins).
EDGE_MIDDLE = 0.925
EDGE_WAVES = ((0.035, 3, 1.3), (0.025, 7, 0.4), (0.015, 13, 2.2))
#: The shaft is read down the line of sight in this many steps of this many cm. Past the last there is no wall, only what lies far below.
SHAFT_STEPS, SHAFT_STEP_CM = 12, 34.0
#: How far below the floor the drifting mist lies, in metres, for how far aside it is seen as the camera looks.
MIST_BELOW_M = 16.0
#: WHAT GLIMMERS FAR DOWN, at most, as a share of the chasm's violet. Until 2026-12-30 the mist gave up to 0.26 and the last steps of the wall 0.05,
#: drawn at (109, 54, 152) and (43, 17, 68) of 255 beside a black gap: a bright patch as if a piece were cut out. By the same light this is drawn at
#: about (28, 9, 47): the darkest purple that is still seen in a hole of (4, 2, 4).
GLIMMER = 0.024
#: The mist takes away at most this share of it.
GLIMMER_DRIFTS = 0.45
#: IT FADES OUT TO EVERY SIDE, from two even circles and not from the torn edge: over the first two figures (cm inside the shaft's deepest step; the
#: first lies outside it, so that the light runs on over the lowest folds), and over the last two (cm inside the hole's edge at the top).
GLIMMER_FROM_THE_WALL, GLIMMER_FROM_THE_EDGE = (-90.0, 90.0), (20.0, 105.0)


def edge_share(turn: float) -> float:
    """How far the hole's edge lies from its middle at this bearing, in radians, as a share of the ring that falls."""
    return EDGE_MIDDLE + sum(much * math.sin(times * turn + begins) for much, times, begins in EDGE_WAVES)


def edge_words(turn: str) -> str:
    """The same in the shader's words."""
    return "(" + " + ".join([str(EDGE_MIDDLE)] + [f"{much} * sin({float(times)} * ({turn}) + {begins})" for much, times, begins in EDGE_WAVES]) + ")"


# --- a seal of the Hollow ---------------------------------------------------------------------------------------------------------------------------

#: How many waves a seal has: `FCataclysmHollowSeal::WavesASeal`. The light reaches a ring as each comes, and the eye with the last.
SEAL_WAVES = 3
#: The outermost ring as a share of the seal's radius. The light begins there.
SEAL_OUTER_RING = 0.90
#: The rings, as shares of the seal's radius, from the rim inward: the first is lit from the first moment, each next one as a wave comes.
SEAL_RINGS = tuple(SEAL_OUTER_RING * (1.0 - ring / SEAL_WAVES) for ring in range(SEAL_WAVES))
#: The bearings, in radians, of the channels that join one ring to the next: UNEVEN, and fewer toward the middle.
SEAL_CHANNELS = ((0.31, 1.07, 2.05, 2.78, 3.71, 4.66, 5.52), (0.72, 2.31, 3.95, 5.21))
#: The eye in the middle: half its width and half its height when open, as shares of the radius. It shuts in the last eighth of the hold.
SEAL_EYE_WIDE, SEAL_EYE_OPEN, SEAL_EYE_SHUTS_FROM = 0.22, 0.10, 0.88


def filled_at(share_of_radius: float) -> float:
    """How far a seal must be held, 0 to 1, for the light to reach a line this far from its middle."""
    return 1.0 - share_of_radius / SEAL_OUTER_RING


# --- the fog of the dark floor ----------------------------------------------------------------------------------------------------------------------

#: `ACataclysmDarkFog::SheetCount`: the sheets the fog is drawn on, lowest first.
FOG_SHEETS = 3
#: THE LOWEST SHEET, which lies at a creature's knee, begins to thicken at `ACataclysmDarkFog::ClearShare` of what the player sees. The highest, which
#: would lie over a creature's head, begins at this share and is whole a little past what is seen: nobody who is shown is under all three.
FOG_HIGHEST_FROM, FOG_HIGHEST_WHOLE = 0.80, 1.12
#: How much of what is behind it each sheet hides where it is whole, lowest first. Together they leave less than a fiftieth.
FOG_COVERS = (0.62, 0.74, 0.86)
#: The thin veil over the ground the player sees, on the lowest sheet only: it hides between a tenth and a seventh, more where a billow lies.
FOG_VEIL_AT_LEAST, FOG_MIST_AT_MOST = 0.10, 0.14
#: Deep purple, darker than the floor (about 0.065): the linear colour, which a billow's dark side and light side multiply by these. THE LIGHT SIDE IS
#: MORE THAN TWICE THE DARK ONE, so the billows are seen; the dark one is not black. 0.7 and 1.8 until the owner's build of 2026-12-30, in which the
#: fog was a smooth curtain.
FOG_COLOUR = (0.030, 0.009, 0.075)
FOG_DARK, FOG_LIGHT = 0.55, 1.9
#: How large the billows are, in cm, the large ones and the small ones that roll against them. The noise's largest clouds are a quarter of its picture.
FOG_BILLOWS_CM = (600.0, 300.0)
NOISE_CLOUDS_ACROSS = 4
#: THE EDGE IS UNEVEN: the fog begins up to this many cm nearer or further than its measure. NEARER ONLY ON THE LOWEST SHEET, which lies at a creature's
#: knee; the two above only ever begin further out, so nobody is hidden nearer than before.
FOG_EDGE_CM = 150.0
#: Wisps reach this far into the clear ground from where the lowest sheet begins, on that sheet only, and hide at most this much.
FOG_WISPS_REACH_CM, FOG_WISPS_AT_MOST = 300.0, 0.38

# --- the light that takes voidlings off -------------------------------------------------------------------------------------------------------------

#: THE CORE BEGINS OVER A CREATURE'S HEAD, as shares of its height (`FCataclysmCleansingLight::CoreHeightCm`): whoever stands in the light is not hidden.
BEAM_CORE_BEGINS, BEAM_CORE_WHOLE = 0.06, 0.20
#: What the shaft adds to what is seen through it, at most, where the camera looks through its middle: one wall of it.
BEAM_SHAFT_AT_MOST = 0.26
#: The shaft's own measures, in cm: `ShaftFootShare` of the voidlings' light, `ShaftTopRadiusCm` and `ShaftHeightCm`.
BEAM_FOOT_CM, BEAM_TOP_CM, BEAM_HIGH_CM = 270.0, 110.0, 2200.0
#: DUST IN SUNLIGHT, in the shaft's lowest part only, up to this share of its height.
MOTES_UP_TO = 0.35
#: THE TWO LAYERS, the first on the shaft's near wall and the second on its far one, so that both are seen through each other and a pixel works out one:
#: how many columns of cells stand round the shaft, how tall a cell is in cm, and the smallest mote's radius in cm. THE COUNTS SHARE NO DIVISOR.
MOTE_LAYERS = ((53, 29.0, 1.0), (31, 43.0, 1.6))
#: How much larger the largest mote's radius is, in cm; the share of the cells that hold a mote; how far from its cell's middle one may lie, as a share of
#: the cell, so that none is cut off at its cell's side; how many cells a second the slowest column rises and how many more the fastest; and how bright.
MOTES_VARY, MOTES_FILL, MOTE_STRAYS, MOTES_RISE, MOTES_SHINE = 1.4, 0.40, 0.76, (0.25, 0.5), 1.3


def mote_words() -> str:
    """The motes in the shader's words: sets `Motes` from `UV`, `Up`, `Now` and `Facing`, which is over nought on the near wall.

    EACH COLUMN HAS ITS OWN SPEED (`Own`) AND EACH CELL ITS OWN NUMBERS (`Lot`): where in the cell its mote lies, whether it has one and how bright,
    how large it is and when it is seen. A cell keeps its numbers as it rises.
    """
    near, far = MOTE_LAYERS
    turn = 2.0 * math.pi
    kinds = [f"float4({around}.0, {round(BEAM_HIGH_CM / tall, 4)}, {round(1.0 / around, 6)}, {tall})" for around, tall, _ in (near, far)]
    return f"""
    float4 Kind = (Facing > 0.0 ? {kinds[0]} : {kinds[1]});
    float2 At = float2(UV.x, Up) * Kind.xy;
    float Column = floor(At.x), Own = frac(sin(Column * 12.9898 + Kind.x) * 43758.5453);
    At += float2(0.0, Own * 97.0 - Now * ({MOTES_RISE[0]} + {MOTES_RISE[1]} * Own));
    float2 Cell = float2(Column, floor(At.y));
    float3 Lot = frac(Cell.xyx * float3(0.1031, 0.1030, 0.0973) + Kind.z);
    Lot += dot(Lot, Lot.yxz + 33.33);
    Lot = frac((Lot.xxy + Lot.yzz) * Lot.zyx);
    float2 Off = (At - Cell - {round(0.5 - 0.5 * MOTE_STRAYS, 3)} - {MOTE_STRAYS} * Lot.xy) * float2({round(turn * BEAM_FOOT_CM, 3)} - {round(turn * (BEAM_FOOT_CM - BEAM_TOP_CM), 3)} * Up, Kind.w) * float2(Kind.z, 1.0);
    float Large = (Facing > 0.0 ? {near[2]} : {far[2]}) + {MOTES_VARY} * frac(Lot.z * 61.0), Dim = saturate(1.0 - length(Off) / Large);
    Motes = {MOTES_SHINE} * saturate(1.8 * Dim) * saturate(1.0 - {round(1.0 / MOTES_FILL, 4)} * Lot.z) * saturate(0.5 + sin(Now * (0.4 + Lot.x) + Lot.y * 40.0));
"""
