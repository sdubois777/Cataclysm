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
MIST_BELOW_M = 9.0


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
#: The thin mist round the player's feet, on the lowest sheet only: it never hides more than this.
FOG_MIST_AT_MOST = 0.14
#: Deep purple, darker than the floor (about 0.065): the linear colour where it is thinnest. Its wisps are up to 1.8 times as light.
FOG_COLOUR = (0.030, 0.009, 0.075)

# --- the light that takes voidlings off -------------------------------------------------------------------------------------------------------------

#: THE CORE BEGINS OVER A CREATURE'S HEAD, as shares of its height (`FCataclysmCleansingLight::CoreHeightCm`): whoever stands in the light is not hidden.
BEAM_CORE_BEGINS, BEAM_CORE_WHOLE = 0.06, 0.20
#: What the shaft adds to what is seen through it, at most, where the camera looks through its middle: one wall of it.
BEAM_SHAFT_AT_MOST = 0.26
