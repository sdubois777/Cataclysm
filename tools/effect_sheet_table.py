"""The simulated picture sequences of our effects: every number of a sheet in one place.

Plain numbers and nothing imported but `math` and `tools/dungeon_light.py`, so that Blender's Python (`tools/models/effect_sequences.py`), the ordinary one
(`tools/effect_sheets.py`, the tests) and the editor's (`tools/generate_lit_effect_materials.py`) can all read the file.

A SHEET is `across` x `across` cells of `cell` points. It holds `variants` sequences of `frames` pictures each, one after
another, row by row from the upper left. Each cell keeps `BORDER` empty points on every side, so that a smaller copy of
the sheet and a neighbour's picture never show at a sprite's edge.

TWO PICTURES ARE ONE SHEET (`tools/models/gas_kit.py` says how they are rendered):
    T_FX_Seq_<name>_Sides   R lit from the picture's right, G from above, B from its left, A from below
    T_FX_Seq_<name>_Body    R lit by the open sky, G the coverage, B heat (a sheet with `thick`: how thick the liquid is)
The five lights are already multiplied by the coverage. `A` of the first is never 0 (see `tools/effect_sheets.py`).
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dungeon_light  # noqa: E402

#: The empty points at each side of a cell, at a cell of 256.
BORDER = 8
#: The game's camera looks this many degrees down.
CAMERA_DOWN = 60.0


def sun_in_the_picture(yaw: float = dungeon_light.SUN_YAW, pitch: float = dungeon_light.SUN_PITCH, down: float = CAMERA_DOWN) -> tuple[float, float, float]:
    """Where the sun stands for the game's camera: (to the right, up, toward the camera), of length 1.

    `yaw` is where the light GOES on the floor, 0 up the picture and 90 to its right, and `pitch` how steeply it falls."""
    goes, falls, leans = math.radians(yaw), math.radians(pitch), math.radians(down)
    # To the sun, in the floor's own directions: across the picture, up the picture along the floor, away from the floor.
    across, along, high = -math.sin(goes) * math.cos(falls), -math.cos(goes) * math.cos(falls), math.sin(falls)
    return across, along * math.sin(leans) + high * math.cos(leans), -along * math.cos(leans) + high * math.sin(leans)


def part_of(colour: tuple, share: float) -> tuple[float, ...]:
    """A light's hue, `share` of the way from white to the dungeon's own, and as bright as white where it is brightest."""
    mixed = [1.0 + (one - 1.0) * share for one in colour]
    return tuple(round(one / max(mixed), 4) for one in mixed)


#: THE HUE OF THE TWO LIGHTS in `M_FX_Lit`: only a part of the dungeon's, because the colours the effects give are no bare stone's but already seen ones.
SUN_HUE, SKY_HUE = part_of(dungeon_light.SUN_COLOUR, 0.5), part_of(dungeon_light.SKY_COLOUR, 0.25)
#: What an unlit material gives is seen about this many times as light on the dungeon's floor: 0.061 at 90 of 255 and 0.122 at 130, in the pictures of 2026-12-30.
SEEN = 1.75
#: Dust in the middle of the colours the effects give it.
DUST = 0.16


def sun_on_the_floor() -> tuple[float, float]:
    """Where the dungeon's sun stands round a thing on the floor, seen with the camera: (to the right, behind it), of length 1.

    For a sheet with `lies`: its sprite lies on the floor and is turned there, so its four lights stand round the upright."""
    right, up, toward = sun_in_the_picture()
    down = math.radians(CAMERA_DOWN)
    behind = up * math.sin(down) - toward * math.cos(down)
    long = math.hypot(right, behind)
    return right / long, behind / long


def side_weights(right: float, up: float) -> tuple[float, float, float, float]:
    """How much of each side's light a sun gives that stands at (right, up) in a picture: right, up, left, down. They add up to 1.

    THE MATERIAL DOES THE SAME (`tools/generate_lit_effect_materials.py`): each side counts by the square of the sun's share on it."""
    long = math.hypot(right, up) or 1.0
    right, up = right / long, up / long
    return max(right, 0.0) ** 2, max(up, 0.0) ** 2, max(-right, 0.0) ** 2, max(-up, 0.0) ** 2


def turned(right: float, up: float, clockwise_degrees: float) -> tuple[float, float]:
    """The sun's place in a picture's own directions when its sprite is turned clockwise on the screen (Niagara's `SpriteRotation`)."""
    a = math.radians(clockwise_degrees)
    return right * math.cos(a) - up * math.sin(a), right * math.sin(a) + up * math.cos(a)


#: `gain` and `sky_gain` raise the lights as they were rendered, so that the brightest lit side of a sheet is near 1.
#: `width_m` is how many metres one cell shows from left to right. `first` is the simulation's frame of a variant's first
#: picture and `step` how many of its frames lie between two pictures (the gas sheets and the stones; the liquid has `first_s` and `fps`). `seeds` are the variants' own numbers.
SHEETS = {
    # A BALL OF DUST that is there at once, rolls, spreads, tears open and is gone. In place of the one round spot.
    "Puff": {"gain": 1.0, "sky_gain": 1.6, "across": 8, "cell": 256, "variants": 4, "frames": 16, "width_m": 2.2, "first": 6, "step": 1, "seeds": (11, 23, 37, 41)},
    # WHAT A BLUNT BLOW THROWS OUT OF A STONE FLOOR: low, in uneven tongues, seen from the game's camera.
    "Burst": {"gain": 1.0, "sky_gain": 1.6, "across": 8, "cell": 256, "variants": 2, "frames": 32, "width_m": 4.5, "first": 2, "step": 2, "seeds": (22, 7),
              "lies": True},
    # THE WAVE: dust that a blow on the ground drives outward ALONG THE FLOOR, from half a metre to three metres in 0.6 seconds, and that is gone 0.27 s
    # later (21 pictures, 24 a second). Its front rolls and is very uneven: a third of the way round is almost open, elsewhere two or three thick tongues
    # reach furthest, and behind the front only a thin veil is left. The first two run all the way round; THE THIRD RUNS OVER 120 DEGREES, toward its
    # picture's top, for a blow with a direction (`arc`). `from_above`: rendered from straight above and not from the game's camera, because its sprite
    # lies on the floor and the game's camera then leans over it once; a picture that was leaned over already would be squeezed twice.
    "Wave": {"gain": 1.0, "sky_gain": 1.6, "across": 8, "cell": 256, "variants": 3, "frames": 21, "width_m": 7.0, "first": 2, "step": 2, "seeds": (31, 58, 77),
             "lies": True, "from_above": True, "arc": (2,)},
    # WHAT A BLADE DRAGS: ash that a scythe mows off the floor, over a sweep of 150 degrees about the one who swings, thin where the sweep began and
    # thicker where it ends. The blade comes from the picture's right and leaves to its left, and the blow goes toward its top; the pivot is under
    # the picture's middle (`DRAGGED` in `tools/effect_sheets.py`). Simulated gas (`tools/models/swing_drag.py`, two runs), a hundredth of a second a
    # picture of the runs; the sheet shows their first 0.24 s: a blade's stroke of 0.08 s and what hangs behind it. For one sprite that lies level.
    "Drag": {"gain": 1.0, "sky_gain": 1.0, "across": 8, "cell": 256, "variants": 2, "frames": 32, "width_m": 3.41, "per_second": 133, "lies": True,
             "swing": True},
    # SIXTEEN BROKEN STONES, no two alike. One cell each and no movement.
    "Stones": {"gain": 1.25, "sky_gain": 1.3, "across": 4, "cell": 256, "variants": 16, "frames": 1, "width_m": 0.34, "first": 1, "step": 1, "seeds": tuple(range(101, 117))},
    # WHAT A BLOW THROWS OUT OF A BODY: thick liquid from Blender's own liquid simulation (`tools/models/blood_liquid.py`, the kind `blunt`, the seeds 1 and 2),
    # torn into strings and drops by `tools/effect_sheets.py liquid`. One opaque sheet that leaves the wound within a twentieth of a second, thins into a
    # skin, tears, and flies on. Simulated flying to the picture's right and kept flying to its top, where a sprite that follows its speed has its front.
    # THE WOUND is `mouth_m` from the picture's hind edge, at half its width. Its pictures are `fps` a second apart and the first is `first_s` after the blow.
    # `thick`: the blue of `_Body` is no heat but THE THICKNESS of the liquid, 1 - exp(-cm / 4): the material makes a thin place brighter and clearer.
    "Blood": {"gain": 0.7, "sky_gain": 0.8, "across": 8, "cell": 256, "variants": 2, "frames": 32, "width_m": 3.2, "first_s": 0.02, "fps": 53.45, "mouth_m": 0.12,
              "seeds": (1, 2), "flies_up": True, "thick": True},
}
