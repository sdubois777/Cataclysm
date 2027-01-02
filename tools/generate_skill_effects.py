"""Build our own skill effects, one for each entry of `SYSTEMS`.

    python tools/run_editor_python.py --allow-rendering tools/generate_skill_effects.py     # one editor, once
    python tools/run_editor_shares.py --allow-rendering tools/generate_skill_effects.py     # up to three, until all are made

It has been run on Unreal 5.9 with `--allow-rendering` only (2026-12-22 and 2026-12-23), so keep the flag.

This runs inside the editor's interpreter, not the system Python (`tools/run_editor_python.py`), after
`tools/generate_effect_materials.py`. It builds those that have no file: to build one anew, remove its `.uasset` from
`game/Content/Effects/Systems/Skills/` and run it again.

HOW A SCRIPT CAN BUILD A NIAGARA SYSTEM. Python has no library for it. The engine's tool registry has: the tools the open
editor offers over its server are run here by `unreal.ToolsetRegistry.execute_tool`, with the same names and the same
arguments. Found 2026-12-22 by reading the engine's plugin.

THE NUMBERS BELOW ARE THE EFFECT. Sizes are in cm at scale 1, and every size and distance is multiplied by the scale the game
spawns the effect with (`Engine.Owner.Scale.x`), because a sprite's size does not follow it by itself.

EACH EFFECT HAS A BEGINNING, A STRIKE AND AN END (`docs/Niagara_Conventions.md` section 5A): a flash of a few frames that
shrinks while everything else grows; something that runs outward and slows down; and what breaks up, falls and cools. Shapes
that only stood there and were eaten away looked flat beside the V1 pack (seen 2026-12-22).

NS_Layer_Demonic reaches 100 cm from its middle, on a floor or on what was struck. NS_Way_Demonic runs 400 cm along its own X.
NS_Cut_Demonic is the arc of a blade's tip, 105 cm out, for a swing that reaches 150 cm along its X, and NS_Nick_Demonic is made for a body 180 cm high.
NS_Body_Glow is made for a body 180 cm high, with its middle at the body's middle, and plays until the game stops it.
`CataclysmSkillVisualsDemonic.cpp` holds these sizes. `User.Floor` says how far below the effect the floor lies.
`User.Strength` says how full what it shows is, 0 to 1 (`FCataclysmVisualPlace::Strength`): an emitter that asks for it writes it into its own `alpha`, `colour` or `grow`.
"""
from __future__ import annotations

import json
import math
import os
import pathlib
import random
import re
import sys
import time

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import burnt_places  # noqa: E402 -- it lies beside this script
import cut_fire  # noqa: E402 -- and so does this
import effect_cover  # noqa: E402 -- and so does this
import effect_settings  # noqa: E402 -- and so does this

FOLDER = "/Game/Effects/Systems/Skills"
EFFECT_TYPE = "/Game/Effects/EffectTypes/FXT_PlayerSkill.FXT_PlayerSkill"
MATERIALS = "/Game/Effects/Materials"
SYSTEM_TOOLS, INFO_TOOLS = "NiagaraToolsets.NiagaraToolset_System", "NiagaraToolsets.NiagaraToolset_Info"
FLOAT, VECTOR = "/Script/Niagara.NiagaraFloat", "/Script/CoreUObject.Vector3f"
MINIMAL = "/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"
START, EMITTER, SPAWN, UPDATE = ("", "EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript")
S = "Engine.Owner.Scale.x"
AGE = "Particles.NormalizedAge"


#: EVERY NUMBER INSIDE `rand` MUST HAVE A POINT: `rand(25)` is another function than `rand(25.0)`, and what it answers put
#: every particle ten thousand kilometres up (seen 2026-12-22).
NUMBER = "(float)Particles.UniqueID"
#: Directions a golden angle apart, so that any count is spread evenly around, where random ones leave gaps.
ROUND = f"{NUMBER} * 2.39996"
OUT = f"float3(cos({ROUND}), sin({ROUND}), 0.0)"
#: A place along the way from 0 to 1, spread evenly for any count by the golden ratio, and the same at every reading.
ALONG = f"frac({NUMBER} * 0.618034)"
#: The way's head needs this long from one end to the other, and what it leaves behind appears once it has passed.
RUN = 0.12
PASSED = f"(Particles.Age < {ALONG} * {RUN} ? 0.0 : 1.0)"
#: A length grows with the scale, and a way's thickness only a little: a thrust of 2.5 m and a dash of 14 m are both about as
#: thick as a body is wide.
THICK = f"pow({S}, 0.4)"
#: The same for a distance to the side of a way, whose own space is stretched by the scale.
BESIDE = f"pow({S}, -0.6)"
FIRE = "User.ElementColour.rgb"
#: A CHIP IS STONE AND NEVER GLOWS: what a Demonic blow breaks off the floor is dark basalt. `MI_FX_Chunk` shows a chip in the colour it is told since
#: 2026-12-30 (it was a dark picture with one glowing side, so chips were told the fire's own colour, and were then seen as bright orange stones). What
#: glows is a spark (`MI_FX_Ember`). The rule for every chip: the colour of its floor's stone, no part of it above about 0.22.
BASALT = "lerp(float3(0.028, 0.026, 0.027), float3(0.120, 0.108, 0.100), rand(1.0))"
ASH = "User.ElementColourDark.rgb"
SOOT = f"{ASH} * 0.3"
#: Fast at first and slowing down, 0 to 1 over a particle's life.
EASE = "(1.0 - pow(1.0 - {age}, 3.0))"

#: One emitter: how many, how long, how large, from where, how fast, in what colour, and how it changes.
#: `burst` makes them at once, `after` that many seconds late; `rate` so many a second for as long as the effect lasts.
#: `follows` keeps them in the effect's own space. `floor` lays them on the ground, and `flat` just as level but at the height it says. `plane` lays
#: one in the plane whose upward side it names, its picture's top along X. `drag` slows them. `light` makes the
#: particle a light of that many cm and draws nothing. `behind` draws it before the effect's other emitters and `front` after them: a flash that
#: dust would hide is drawn in front of the dust.
LAYER = {
    # A mark on the ground that cools. It is under everything else.
    "Scorch": {"material": "MI_FX_Scorch", "burst": 1, "after": 0.05, "life": (1.7, 1.7), "wide": (250, 250),
               "tall": (250, 250), "at": "float3(0, 0, 1)", "floor": True, "colour": FIRE,
               "alpha": "1.0 - {age}", "grow": f"0.75 + 0.25 * {EASE}", "behind": True},
    # THE BEGINNING. White, a few frames, and it shrinks while everything else grows.
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (330, 330), "tall": (330, 330),
              "at": "float3(0, 0, 20)", "colour": f"({FIRE} * 0.6 + 0.4) * 14.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.75 * {age}"},
    # THE AIR AROUND IT GLOWS in the damage type's own colour, which is what ties the fire to the place it is in.
    "Halo": {"material": "MI_FX_Glow", "burst": 1, "life": (0.5, 0.5), "wide": (560, 560), "tall": (560, 560),
             "at": "float3(0, 0, 0)", "colour": f"{FIRE} * 1.3", "alpha": "(1.0 - {age}) * (1.0 - {age})",
             "grow": f"0.6 + 0.4 * {EASE}", "behind": True},
    "Light": {"light": 480.0, "burst": 1, "life": (0.55, 0.55), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)",
              "colour": f"{FIRE} * 30.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    # THE STRIKE. Streaks and a ring that run outward and slow down.
    "Rays": {"material": "MI_FX_Ember", "burst": 18, "life": (0.12, 0.26), "wide": (14, 26), "tall": (90, 190),
             "at": f"{OUT} * 22.0 + float3(0, 0, 10)", "speed": f"({OUT} + float3(0, 0, rand(0.9))) * (420.0 + rand(420.0))",
             "drag": 5.0, "along": True, "colour": f"({FIRE} * 0.7 + 0.3) * 9.0", "alpha": "1.0 - {age} * {age}",
             "grow": "1.0 - 0.6 * {age}"},
    "Ring": {"material": "MI_FX_Ring", "burst": 1, "life": (0.42, 0.42), "wide": (300, 300), "tall": (300, 300),
             "at": "float3(0, 0, 0)", "floor": True, "colour": FIRE, "alpha": "1.0 - 0.95 * {age} * {age}",
             "grow": f"0.12 + 0.88 * {EASE}"},
    # FIRE THROWN OUTWARD, near the ground, that curls up as it slows.
    "Skirt": {"material": "MI_FX_Flame", "burst": 15, "life": (0.3, 0.62), "wide": (75, 125), "tall": (95, 170),
              "at": f"{OUT} * 14.0 + float3(0, 0, -45.0 + rand(25.0))",
              "speed": f"{OUT} * (240.0 + rand(200.0)) + float3(0, 0, 40.0 + rand(120.0))", "drag": 4.5, "along": True,
              "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    # AND THE FIRE THAT RISES from the middle, the tallest at once and the last to go.
    "Flames": {"material": "MI_FX_Flame", "burst": 8, "life": (0.4, 0.85), "wide": (95, 150), "tall": (120, 210),
               "at": f"{OUT} * rand(30.0) + float3(0, 0, -30.0 + rand(30.0))",
               "speed": f"{OUT} * (30.0 + rand(90.0)) + float3(0, 0, 130.0 + rand(170.0))", "drag": 2.2, "along": True,
               "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.3 + 0.9 * {EASE}"},
    # THE END. Smoke that the fire turns into, sparks and splinters of ash that fall.
    "Smoke": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.12, "life": (0.7, 1.3), "wide": (150, 230), "tall": (150, 230),
              "at": f"{OUT} * (15.0 + rand(40.0)) + float3(0, 0, rand(40.0))",
              "speed": f"{OUT} * 45.0 + float3(0, 0, 60.0 + rand(60.0))", "drag": 0.8, "tilt": 180, "colour": f"{ASH} * 1.0",
              "alpha": "0.85 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 38, "life": (0.4, 1.1), "wide": (5, 10), "tall": (24, 52),
               "at": f"{OUT} * 15.0", "speed": f"{OUT} * (120.0 + rand(420.0)) + float3(0, 0, 120.0 + rand(420.0))",
               "drag": 1.2, "falls": -900, "along": True, "colour": f"{FIRE} * (6.0 + rand(10.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    # Fine glowing dust that hangs in the air where the fire was.
    "Dust": {"material": "MI_FX_Ember", "burst": 90, "life": (0.5, 1.3), "wide": (3, 6), "tall": (6, 13),
             "at": f"{OUT} * rand(40.0)",
             "speed": f"{OUT} * (60.0 + rand(520.0)) + float3(0, 0, 20.0 + rand(240.0))", "drag": 3.5, "falls": -60,
             "along": True, "colour": f"{FIRE} * (4.0 + rand(9.0))", "alpha": "1.0 - {age} * {age}",
             "grow": "1.0 - 0.6 * {age}"},
    "Splinters": {"material": "MI_FX_Chunk", "burst": 16, "life": (0.55, 1.0), "wide": (7, 15), "tall": (12, 28),
                  "at": f"{OUT} * 20.0 + float3(0, 0, -20)",
                  "speed": f"{OUT} * (90.0 + rand(260.0)) + float3(0, 0, 200.0 + rand(260.0))", "drag": 0.6, "falls": -980,
                  "tilt": 180, "spin": 540, "colour": BASALT, "alpha": "1.0 - 0.9 * {age} * {age}",
                  "grow": "1.0 - 0.4 * {age}"},
}
GLOW = {
    # IT CATCHES: a flash and a burst of flame as it begins, within half a second. What stays is thin: the outline's glow is the
    # body's own material (`tools/generate_body_materials.py`), and here only small tongues at the feet and a few embers.
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (300, 300), "tall": (380, 380),
              "at": "float3(0, 0, 0)", "follows": True, "colour": f"{FIRE} * 7.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.5 * {age}", "behind": True},
    "Catch": {"material": "MI_FX_Flame", "burst": 14, "life": (0.3, 0.55), "wide": (45, 80), "tall": (90, 160),
              "at": f"{OUT} * 30.0 + float3(0, 0, -80.0 + rand(30.0))",
              "speed": f"{OUT} * (70.0 + rand(60.0)) + float3(0, 0, 200.0 + rand(180.0))", "drag": 2.0, "tilt": 16,
              "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Aura": {"material": "MI_FX_Glow", "rate": 3.0, "life": (0.9, 1.2), "wide": (170, 200), "tall": (240, 270),
             "at": "float3(0, 0, 0)", "follows": True, "colour": f"{FIRE} * 0.3",
             "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Licks": {"material": "MI_FX_Flame", "rate": 9, "life": (0.3, 0.55), "wide": (18, 30), "tall": (36, 62),
              "at": f"{OUT} * (26.0 + rand(12.0)) + float3(0, 0, -84.0 + rand(14.0))",
              "speed": f"{OUT} * rand(12.0) + float3(0.0, 0.0, 50.0 + rand(60.0))", "drag": 0.6, "tilt": 12,
              "colour": f"{FIRE} * (0.6 + rand(0.3))", "alpha": "0.8 * (1.0 - {age})", "grow": f"0.35 + 0.75 * {EASE}"},
    # Embers that stay behind where the body was, which shows the speed.
    "Embers": {"material": "MI_FX_Ember", "rate": 14, "life": (0.45, 1.0), "wide": (4, 7), "tall": (14, 28),
               "at": f"{OUT} * (25.0 + rand(25.0)) + float3(0, 0, -80.0 + rand(140.0))",
               "speed": f"{OUT} * (30.0 + rand(60.0)) + float3(0, 0, 90.0 + rand(130.0))", "along": True, "drag": 0.8,
               "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: SLIPSTREAM PAYS: a ring of flame leaps up round the feet and is gone, while the outline is strong again.
FLARE = {
    "Flash": GLOW["Flash"] | {"wide": (240, 240), "tall": (300, 300), "colour": f"{FIRE} * 5.0"},
    "Catch": GLOW["Catch"] | {"burst": 16, "life": (0.28, 0.5), "wide": (45, 80), "tall": (55, 105), "at": f"{OUT} * 50.0 + float3(0, 0, -84.0)"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 22, "life": (0.3, 0.7), "wide": (4, 8), "tall": (20, 40),
               "at": f"{OUT} * rand(35.0) + float3(0, 0, -60.0 + rand(90.0))",
               "speed": f"{OUT} * (120.0 + rand(200.0)) + float3(0, 0, 150.0 + rand(250.0))", "drag": 1.4, "falls": -700,
               "along": True, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
}
def on_the_floor(high: str) -> str:
    """So far above the floor, whatever the scale and however high the effect was started. NOT WITH `floor`, which lays a particle there itself."""
    return f"float3(0.0, 0.0, {high} - User.Floor / {S})"


#: THE WAVE: dust that a blow on the ground drives outward along the floor (`Wave` in `tools/effect_sheet_table.py`, simulated in Blender), as ONE sheet
#: that lies level a shin's height over the floor like the burst. It stands for every ring of single clouds that ran outward from a blow (the coordinating
#: session, 2026-12-31, on `NS_Slam_Demonic`: "a ring of separate lumps round the blow"; on `NS_War_Heave`: "the lumps round it stand alone"). Its front
#: rolls and is uneven, two or three thick tongues and a third of the way round almost open, and a thin veil lies behind it. In its picture the front
#: begins half a metre from the blow and its tongues have come 3 m after 0.6 s, in a picture 7 m wide: `WAVE_FRONT` is that share of the picture.
WAVE_FRONT = 3.0 / 7.0


#: ENEMIES STAY VISIBLE (the coordinating session on the game's pictures, 2026-12-31): dust over an area wider than `WIDE_FROM` cm covers at most
#: `WIDE_COVERS` in its first 0.2 s, at most `WIDE_LATER` after 0.35 s, and is gone at `WIDE_GONE` s. Only at the contact, a metre round it, may it be denser.
WIDE_FROM, WIDE_COVERS, WIDE_LATER, WIDE_GONE = 300.0, 0.55, 0.3, 0.9


def thins(life: float, most: float = WIDE_COVERS, later: float = WIDE_LATER) -> str:
    """The alpha of dust over a wide area whose particle lives `life` seconds: `most` until 0.2 s, `later` from 0.35 s on, nothing at its end."""
    return f"{most} * lerp(1.0, {min(later / most, 1.0):.3f}, saturate(({{age}} * {life} - 0.2) / 0.15)) * (1.0 - {{age}} * {{age}} * {{age}})"


def wave(reach: float, colour: str, **more) -> dict:
    """The wave whose tongues come `reach` cm from the blow, at the effect's scale of one. ONE of them: two of the same picture within its reach are
    seen as the same. It is turned any way (`MI_FX_Wave`, either of two). A whole life shows the whole sequence: 0.85 s is as it was simulated, a
    shorter life a quicker wave. One that is wider than `WIDE_FROM` thins as `thins` says. ONLY WHERE IT WAS ACCEPTED: the three slams of the
    Demonic and the fist's `Pressed`. Round a wide blow of War it stood as "dense clouds in the shape of letters"; those have `thrown_dust`."""
    wide = round(reach / WAVE_FRONT)
    life = more.get("life", (0.85, 0.85))
    return {"material": "MI_FX_Wave", "burst": 1, "life": life, "wide": (wide, wide), "tall": (wide, wide),
            "at": on_the_floor("35.0"), "flat": True, "colour": colour, "alpha": thins(life[1]) if 2 * reach > WIDE_FROM else "1.0 - {age} * {age} * {age}",
            "grow": "1.0 + 0.05 * {age}", "behind": True, "tilt": 180} | more


#: THE RECIPE FOR DUST ROUND A BLOW ON THE GROUND (the coordinating session on the game's pictures, 2026-12-31, of `NS_War_Heave`: "one soft torn
#: body, enemies stay visible ... from now on THE recipe for every ground blow"). No picture of a wave: the simulated balls of dust that the wall has
#: (`MI_FX_Dust`), each so large that it lies over its neighbours, thrown outward from near the middle and braked at once. A veil of grains ("a paper
#: flower") and, round a wide blow, the simulated wave ("dense clouds in the shape of letters") were both sent back for it.
THROWN_DRAG = 6.0
#: How large they are for a blow that reaches 1.5 m and further, and for a smaller one; and how many at most. A larger blow has MORE of them, not
#: larger ones: one for every 25 cm it reaches.
THROWN_SIZES, THROWN_SMALL, THROWN_MOST = ((200.0, 240.0), (260.0, 320.0)), (140, 200), 26


def thrown_dust(reach: float, colour: str, covers: float = 0.3, **more) -> dict:
    """Balls of dust whose outer edge comes `reach` cm from the blow at the effect's scale of one. Each is 0.6 to 0.8 of the reach wide but 2.0 to
    3.2 m (1.4 to 2.0 m for a blow under 1.5 m) and eight tenths as high, `covers` to a tenth more opaque at first and half of that after 0.35 s,
    unequal in size, turn and speed. They stand a golden angle apart, so that no way round the blow is left open, and most of them come to rest
    near the front and few in the middle. Savage Leap's closing blow, 3.5 m: 14 of 2.1 to 2.8 m, as it was accepted. THEY ARE NOT UNDER THE COVER
    RULE (`is_thrown`): 26 pictures cannot lie over themselves one and a half times on the 16 m of Worldbreaker, and slowing them would leave their
    edge short of the blow's."""
    wide = reach >= 150.0
    small, large = (round(min(max(reach * 0.6, THROWN_SIZES[0][0]), THROWN_SIZES[0][1])), round(min(max(reach * 0.8, THROWN_SIZES[1][0]), THROWN_SIZES[1][1]))) if wide else THROWN_SMALL
    count = min(max(round(reach / 25.0), 6), THROWN_MOST)
    begins = 40.0 if wide else 20.0
    # THE FASTEST COMES TO REST where its grown half reaches the blow's edge; the slowest so near the middle that it still lies over it.
    run = max(reach - 0.5625 * large - begins, 10.0)
    slowest = min(0.55, 0.575 * small / run)
    share = f"frac({NUMBER} * 0.618034)" if slowest >= 0.55 else f"pow(frac({NUMBER} * 0.618034), 0.6)"
    life = more.get("life", (0.8, 0.9))
    return {"material": "MI_FX_Dust", "burst": count, "life": life, "wide": (small, large), "tall": (round(small * 0.8), round(large * 0.8)),
            "at": f"{OUT} * {begins} + " + on_the_floor(f"{min(round(reach * 0.1), 40)}.0"),
            "speed": f"{OUT} * ({round(run * THROWN_DRAG)}.0 * ({slowest:.2f} + {1.0 - slowest:.2f} * {share}))", "drag": THROWN_DRAG, "tilt": 35, "spin": 14,
            "colour": colour, "alpha": f"({covers} + 0.1 * frac({NUMBER} * 0.7548777)) * lerp(1.0, 0.5, saturate(({{age}} * {sum(life) / 2:.2f} - 0.2) / 0.15)) * (1.0 - {{age}} * {{age}})",
            "grow": f"0.55 + 0.6 * {EASE}", "behind": True} | more


def is_thrown(spec: dict) -> bool:
    """Whether an emitter is the recipe's (`thrown_dust`): known by its brake and by the golden share in its speed."""
    return spec.get("material") in CLOUDS and spec.get("drag") == THROWN_DRAG and "0.618034" in str(spec.get("speed", "")) and str(spec.get("speed", "")).startswith("float3(cos(")


#: THE BRIGHT MOMENT OF A BLOW, as Haymaker has it (`generate_war_close.py`; the coordinating session, 2026-12-31: "the white torn flash of the first
#: picture" is good, and a slam's "even white ellipse" is not): seven thin rays out of one point, five torn ones of 22 to 62 cm and two of 62 to 80,
#: and a small hot middle; 1.2 to 1.6 m across at the effect's scale of one, full for 0.05 s and gone at 0.12 s, drawn in front of the dust. Each ray
#: is one streak that stays rooted in the point (its speed only says which way it lies). NEVER ONE EVEN PICTURE OF LIGHT.
MOMENT = "saturate((1.0 - {age}) / 0.58)"
RAY_LONG, LANCE_LONG = f"(22.0 + 40.0 * frac({NUMBER} * 0.381966))", f"(62.0 + 18.0 * frac({NUMBER} * 0.618034))"


def bright_moment(at: str, colour: str, level: bool = True, late: float = 0.0, rays: str = "MI_FX_Ember", strong: float = 1.0, middle: bool = True) -> dict:
    """`colour` is the kind's own, with its brightest part at 1. `level`: the rays lie along the floor all round the blow, as a blow on the ground
    throws them; or they stand in every direction round a point in the air. `rays`, `strong` and `middle` are for a kind that has no light of its
    own: Death's is torn strokes of its cold edge, which cover and do not shine, and has no hot middle."""
    turn = f"({ROUND} + 1.3)"
    ray = f"float3(cos({ROUND}), sin({ROUND}), 0.14)" if level else f"float3(0.7 * cos({ROUND}), sin({ROUND}), 0.6 * cos({ROUND}))"
    lance = f"float3(cos({turn}), sin({turn}), 0.10)" if level else f"float3(0.8 * cos({turn}), sin({turn}), 0.5 * sin({turn} * 1.7))"
    when = {"after": late} if late else {}
    same = when | {"material": rays, "life": (0.12, 0.12), "tall": (1, 1), "follows": True, "along": True, "front": True, "alpha": MOMENT}
    hot = {"Glint": when | {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (54, 54), "tall": (54, 54), "at": at, "follows": True,
                            "front": True, "colour": f"{colour} * {8.0 * strong}", "alpha": MOMENT, "grow": "1.0 - 0.7 * {age}"}} if middle else {}
    return {
        "Flash": same | {"burst": 5, "wide": (5, 9), "size": f"float2({S}, {S} * {RAY_LONG})", "at": f"{at} + {ray} * (3.0 + 0.5 * {RAY_LONG})",
                         "speed": f"{ray} * 40.0", "colour": f"{colour} * ({12.0 * strong} + {8.0 * strong} * frac({NUMBER} * 0.7548777))", "grow": "1.0 - 0.3 * {age}"},
        "Lance": same | {"burst": 2, "wide": (7, 9), "size": f"float2({S}, {S} * {LANCE_LONG})", "at": f"{at} + {lance} * (3.0 + 0.5 * {LANCE_LONG})",
                         "speed": f"{lance} * 40.0", "colour": f"{colour} * {18.0 * strong}", "grow": "1.0 - 0.25 * {age}"},
    } | hot


def place_of(spec: dict) -> str:
    """Where a particle begins, from where the effect was started."""
    # A PARTICLE THAT FOLLOWS THE BODY IS PLACED IN THE BODY'S OWN SPACE, which the scale has already stretched.
    place = f"({spec['at']}) * {'1.0' if spec.get('follows') else S}"
    if spec.get("floor"):
        # ON THE GROUND, whatever the scale. A follower's own space is stretched, so it is divided by that.
        place += f" - float3(0.0, 0.0, User.Floor{' / ' + S if spec.get('follows') else ''})"
    return place


#: A LOW RING OF FIRE THAT LEAVES ITS MIDDLE FREE, where a body falls to ash or rises from it. As wide as LAYER, and nothing in it is
#: higher than the hips. FROM THE FLOOR since 2026-12-23: from the body's middle it sank as it grew, and Echo's stood 47 cm deep.
LOW = {
    "Scorch": LAYER["Scorch"] | {"colour": f"{FIRE} * 0.55"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (300, 300), "tall": (150, 150),
              "at": on_the_floor("30.0"), "colour": f"({FIRE} * 0.7 + 0.3) * 6.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Light": LAYER["Light"] | {"light": 380.0, "at": "float3(0, 0, -20)", "colour": f"{FIRE} * 14.0"},
    # NO RING OF LIGHT: seen from above, its broad side looked like a yellow crescent beside the body.
    # Thrown outward from beside the body, so that its flames lie flat and point away.
    "Skirt": {"material": "MI_FX_Flame", "burst": 20, "life": (0.35, 0.75), "wide": (60, 95), "tall": (80, 140),
              "at": f"{OUT} * 58.0 + " + on_the_floor("6.0"),
              "speed": f"{OUT} * (230.0 + rand(150.0)) + float3(0, 0, 8.0 + rand(26.0))", "drag": 4.2, "along": True,
              "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    # What goes on burning at the edge for a while, small.
    "Rim": {"material": "MI_FX_Flame", "burst": 22, "after": 0.1, "life": (0.6, 1.3), "wide": (26, 44), "tall": (44, 78),
            "at": f"{OUT} * (92.0 + rand(34.0)) + " + on_the_floor("6.0"), "speed": "float3(0.0, 0.0, 14.0 + rand(26.0))", "tilt": 14,
            "colour": f"{FIRE} * (0.7 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.12, "life": (0.6, 1.1), "wide": (80, 130), "tall": (80, 130),
              "at": f"{OUT} * (85.0 + rand(25.0)) + " + on_the_floor("15.0"), "speed": f"{OUT} * 70.0 + float3(0, 0, 25.0 + rand(25.0))",
              "drag": 0.8, "tilt": 180, "colour": f"{ASH} * 1.0", "alpha": "0.55 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}",
              "behind": True},
    "Sparks": LAYER["Sparks"] | {"burst": 26, "at": f"{OUT} * 50.0 + " + on_the_floor("12.0"),
                                 "speed": f"{OUT} * (160.0 + rand(380.0)) + float3(0, 0, 60.0 + rand(220.0))"},
    "Dust": LAYER["Dust"] | {"burst": 50, "at": f"{OUT} * (40.0 + rand(30.0)) + " + on_the_floor("12.0"),
                             "speed": f"{OUT} * (60.0 + rand(420.0)) + float3(0, 0, 20.0 + rand(140.0))"},
}
#: WHAT RUNS: the head goes from one end to the other in the first part of its life, and the tail leaves in the rest.
HEAD = "1.0 - ({age} < 0.35 ? {age} / 0.7 : 0.5 + ({age} - 0.35) / 1.3)"
WAY = {
    # THE STROKE ITSELF, a white one inside a wider burning one.
    "Blade": {"material": "MI_FX_Slash", "burst": 1, "life": (0.32, 0.32), "wide": (34, 34), "tall": (430, 430),
              "at": "float3(200, 0, 5)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
              "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 0.5 + 0.7", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Burn": {"material": "MI_FX_Slash", "burst": 2, "life": (0.42, 0.55), "wide": (70, 105), "tall": (430, 430),
             "at": "float3(200, 0, 0)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
             "size": f"float2({THICK}, {S})", "colour": FIRE, "alpha": HEAD, "grow": "1.0 - 0.3 * {age}", "behind": True},
    # THIN STREAKS beside it, each a little shorter and later, so that its edge is torn and not a drawn line.
    "Streaks": {"material": "MI_FX_Slash", "burst": 7, "life": (0.3, 0.6), "wide": (8, 20), "tall": (200, 330),
                "at": "float3(110.0 + rand(150.0), (rand(2.0) - 1.0) * 38.0 * " + BESIDE + ", (rand(2.0) - 1.0) * 24.0)",
                "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})",
                "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": HEAD, "grow": "1.0 - 0.2 * {age}"},
    # The air along it glows.
    "Halo": {"material": "MI_FX_Glow", "burst": 1, "life": (0.4, 0.4), "wide": (230, 230), "tall": (560, 560),
             "at": "float3(200, 0, 0)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
             "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.2", "alpha": "(1.0 - {age}) * (1.0 - {age})",
             "grow": "0.9 + 0.1 * {age}", "behind": True},
    # WHERE IT ARRIVES, the moment it does.
    "Tip": {"material": "MI_FX_Glow", "burst": 1, "after": 0.1, "life": (0.12, 0.12), "wide": (170, 170), "tall": (170, 170),
            "at": "float3(395, 0, 5)", "follows": True, "size": THICK, "colour": f"({FIRE} * 0.8 + 0.2) * 10.0",
            "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Rays": {"material": "MI_FX_Ember", "burst": 14, "after": 0.1, "life": (0.12, 0.28), "wide": (5, 10), "tall": (40, 90),
             "at": "float3(385, 0, 0)", "follows": True, "along": True, "size": THICK,
             "speed": f"({OUT} + float3(0.7, 0, rand(0.8))) * (160.0 + rand(260.0))", "drag": 4.0,
             "colour": f"({FIRE} * 0.7 + 0.3) * 9.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 420.0, "burst": 1, "after": 0.05, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1),
              "at": "float3(330, 0, 30)", "follows": True, "colour": f"{FIRE} * 26.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    # WHAT IT LEAVES BEHIND, once the head has passed: more and larger toward the end it runs to.
    "Flames": {"material": "MI_FX_Flame", "burst": 42, "life": (0.35, 0.9), "wide": (38, 74), "tall": (80, 150),
               "at": f"float3(sqrt({ALONG}) * 390.0, (rand(2.0) - 1.0) * 10.0, rand(20.0) - 15.0)",
               "speed": "float3(120.0 + rand(160.0), (rand(2.0) - 1.0) * 60.0, 20.0 + rand(60.0))", "drag": 3.0,
               "follows": True, "along": True, "size": f"{THICK} * (0.35 + 0.75 * {ALONG})",
               "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": f"{PASSED} * (1.0 - {{age}})",
               "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 40, "life": (0.35, 0.9), "wide": (5, 9), "tall": (22, 46),
               "at": f"float3(sqrt({ALONG}) * 390.0, 0.0, 0.0)",
               "speed": f"float3(80.0 + rand(200.0), (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * (60.0 + rand(260.0)), "
                        "60.0 + rand(200.0))", "drag": 1.5, "falls": -620,
               "follows": True, "along": True, "size": THICK, "colour": f"{FIRE} * (6.0 + rand(9.0))",
               "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 14, "life": (0.55, 1.0), "wide": (60, 105), "tall": (60, 105),
              "at": f"float3(sqrt({ALONG}) * 390.0, (rand(2.0) - 1.0) * 12.0, rand(20.0) - 10.0)",
              "speed": "float3(40.0, (rand(2.0) - 1.0) * 20.0, 45.0 + rand(40.0))", "follows": True, "size": THICK, "tilt": 180,
              "colour": f"{ASH} * 1.2", "alpha": f"{PASSED} * 0.6 * (1.0 - {{age}})", "grow": f"0.5 + 0.8 * {EASE}",
              "behind": True},
    # A red mist that stays a little longer than the fire.
    "Mist": {"material": "MI_FX_Smoke", "burst": 12, "life": (0.5, 1.0), "wide": (110, 170), "tall": (110, 170),
             "at": f"float3(sqrt({ALONG}) * 390.0, (rand(2.0) - 1.0) * 14.0 * {BESIDE}, rand(30.0) - 15.0)",
             "speed": "float3(50.0, 0.0, 15.0 + rand(25.0))", "follows": True, "size": THICK, "tilt": 180,
             "colour": f"{FIRE} * 0.66", "alpha": f"{PASSED} * 0.7 * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}",
             "behind": True},
    "Splinters": {"material": "MI_FX_Chunk", "burst": 16, "life": (0.5, 0.95), "wide": (6, 12), "tall": (10, 22),
                  "at": f"float3(sqrt({ALONG}) * 390.0, 0.0, -30.0)",
                  "speed": f"float3(60.0 + rand(140.0), (rand(2.0) - 1.0) * 170.0 * {BESIDE}, 160.0 + rand(220.0))",
                  "drag": 0.6, "falls": -700, "follows": True, "tilt": 180, "spin": 540, "size": THICK, "colour": BASALT,
                  "alpha": f"{PASSED} * (1.0 - 0.9 * {{age}} * {{age}})", "grow": "1.0 - 0.4 * {age}"},
    "Dust": {"material": "MI_FX_Ember", "burst": 80, "life": (0.4, 1.1), "wide": (3, 6), "tall": (6, 13),
             "at": f"float3(sqrt({ALONG}) * 400.0, (rand(2.0) - 1.0) * 30.0 * {BESIDE}, (rand(2.0) - 1.0) * 25.0)",
             "speed": f"float3(30.0 + rand(120.0), (rand(2.0) - 1.0) * 70.0 * {BESIDE}, 10.0 + rand(70.0))", "drag": 1.5,
             "follows": True, "along": True, "size": THICK, "colour": f"{FIRE} * (4.0 + rand(9.0))",
             "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    # WHAT STAYS ON THE GROUND until about 1.2 seconds, low and dim, so that no enemy's warning is hidden: embers, and a thin
    # dark trail that cools under them.
    "Embers": {"material": "MI_FX_Ember", "burst": 34, "life": (0.8, 1.2), "wide": (4, 8), "tall": (8, 18),
               "at": f"float3(sqrt({ALONG}) * 395.0, (rand(2.0) - 1.0) * 26.0 * {BESIDE}, 2.0)",
               "follows": True, "floor": True, "size": THICK, "colour": f"{FIRE} * (2.0 + rand(3.5))",
               "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.5 * {age}"},
    "Scorch": {"material": "MI_FX_Scorch", "burst": 2, "after": 0.06, "life": (1.1, 1.2), "wide": (30, 46), "tall": (460, 460),
               "at": "float3(200, 0, 1)", "follows": True, "floor": True, "size": f"float2({THICK}, {S})", "colour": FIRE,
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.1 * {age}", "behind": True},
}
#: A BASIC ATTACK'S CUT: fifteen thin strokes on an arc 130 degrees wide, each beside the last, that appear from right to left as
#: the blade passes, and rise as they go. LEVEL WITH THE MIDDLE OF ITS HEIGHT, because the game turns it half round for a cut from
#: the left (`FCataclysmSkillVisuals::FacingFor`). No light, no smoke and nothing on the ground, because it is seen several times a second.
STROKES = 15
SHARE = f"({NUMBER} / {STROKES - 1}.0)"
TURN = f"((0.5 - {SHARE}) * 2.27)"
CUT_AT = f"float3(cos({TURN}) * 105.0, sin({TURN}) * 105.0, {SHARE} * 70.0 - 35.0)"
CUT_ALONG = f"float3(sin({TURN}), -cos({TURN}), 0.29) * 5.0"
CUT_THICK = f"float2({S} * (0.15 + 0.85 * sin({SHARE} * 3.14159)), {S})"
CUT_SEEN = f"(Particles.Age < {SHARE} * 0.07 ? 0.0 : 1.0)"
CUT = {
    "Edge": {"material": "MI_FX_Slash", "burst": STROKES, "life": (0.2, 0.2), "wide": (15, 15), "tall": (56, 56), "at": CUT_AT,
             "speed": CUT_ALONG, "follows": True, "along": True, "size": CUT_THICK, "colour": f"{FIRE} * 2.2 + 0.9",
             "alpha": f"{CUT_SEEN} * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Heat": {"material": "MI_FX_Slash", "burst": STROKES, "life": (0.26, 0.26), "wide": (42, 42), "tall": (66, 66), "at": CUT_AT,
             "speed": CUT_ALONG, "follows": True, "along": True, "size": CUT_THICK, "colour": f"{FIRE} * 1.3",
             "alpha": f"{CUT_SEEN} * (1.0 - {{age}})", "grow": "1.0 - 0.2 * {age}", "behind": True},
}
#: WHERE IT STRUCK, AT THE CHEST: a white spot no larger than a fist, gone after a twentieth of a second, and sparks. Until 2026-12-24 it was a white
#: ball 80 cm above the body's middle, which is where a head is.
# SPARKS BEGIN ANYWHERE IN THE BLOW AND FLY AT VERY DIFFERENT SPEEDS, here and in the thump: from one distance they stood in a circle in
# their first pictures, which looked drawn (the film of 2026-12-23).
NICK = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.05, 0.05), "wide": (58, 58), "tall": (58, 58),
              "at": "float3(0, 0, 26)", "colour": f"({FIRE} * 0.8 + 0.2) * 5.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.6 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 22, "life": (0.2, 0.45), "wide": (5, 9), "tall": (24, 48),
               "at": f"{OUT} * rand(28.0) + float3(0, 0, 10.0 + rand(30.0))",
               "speed": f"{OUT} * (60.0 + rand(420.0)) + float3(0, 0, 40.0 + rand(260.0))", "drag": 1.8, "falls": -800,
               "along": True, "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
}
#: TWO BROAD STROKES THAT CROSS before the user, the second a moment later, with fire torn off their outer edge. Turned half round as
#: the cut is.
def strokes(slope: float, late: float, wide: float, colour: str, behind: bool = False) -> dict:
    turned = f"((0.5 - {SHARE}) * 1.75)"
    return {"material": "MI_FX_Slash", "burst": STROKES, "life": (0.3, 0.3), "wide": (wide, wide), "tall": (90, 90),
            "at": f"float3(cos({turned}) * 135.0, sin({turned}) * 135.0, {SHARE} * {2.0 * slope} - {slope} + 180.0)",
            "speed": f"float3(sin({turned}), -cos({turned}), {slope / 100.0}) * 5.0", "follows": True, "along": True,
            "size": f"float2({S} * (0.1 + 0.9 * sin({SHARE} * 3.14159)), {S})", "colour": colour,
            "alpha": f"(Particles.Age < {SHARE} * 0.06 ? 0.0 : 1.0) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}",
            "after": late, "behind": behind}


REND = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (110, 110), "tall": (110, 110),
              "at": "float3(125, 0, 0)", "follows": True, "colour": f"({FIRE} * 0.7 + 0.3) * 6.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.6 * {age}"},
    "First": strokes(48.0, 0.0, 48.0, f"{FIRE} * 2.6 + 0.12"),
    "FirstHeat": strokes(48.0, 0.0, 120.0, f"{FIRE} * 2.4", behind=True),
    "Second": strokes(-48.0, 0.07, 48.0, f"{FIRE} * 2.6 + 0.12"),
    "SecondHeat": strokes(-48.0, 0.07, 120.0, f"{FIRE} * 2.4", behind=True),
    "Torn": {"material": "MI_FX_Ember", "burst": 18, "life": (0.2, 0.45), "wide": (5, 9), "tall": (26, 54),
             "at": f"float3(cos({TURN}) * 122.0, sin({TURN}) * 122.0, rand(40.0) - 20.0)",
             "speed": f"float3(cos({TURN}), sin({TURN}), 0.1) * (140.0 + rand(240.0))", "follows": True, "drag": 2.5, "along": True,
             "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: FIRE DRIVEN OUT OF THE FAR SIDE of what was struck, in a cone along X, away from the one who struck it.
CONE = "float3(1.0, (rand(2.0) - 1.0) * 0.42, (rand(2.0) - 1.0) * 0.3)"
GASH = {
    "Flash": NICK["Flash"] | {"at": "float3(10, 0, 26)", "follows": True},
    "Light": LAYER["Light"] | {"light": 300.0, "at": "float3(60, 0, 30)", "follows": True, "colour": f"{FIRE} * 12.0"},
    "Spurt": {"material": "MI_FX_Flame", "burst": 16, "life": (0.25, 0.6), "wide": (44, 78), "tall": (90, 160),
              "at": "float3(20.0 + rand(20.0), (rand(2.0) - 1.0) * 14.0, 10.0 + rand(30.0))",
              "speed": f"{CONE} * (260.0 + rand(320.0))", "follows": True, "drag": 3.6, "along": True,
              "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 26, "life": (0.3, 0.8), "wide": (5, 9), "tall": (26, 56),
               "at": "float3(25, 0, 20)", "speed": f"{CONE} * (260.0 + rand(520.0)) + float3(0, 0, rand(160.0))",
               "follows": True, "drag": 1.6, "falls": -650, "along": True, "colour": f"{FIRE} * (6.0 + rand(9.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 6, "after": 0.1, "life": (0.5, 0.9), "wide": (70, 110), "tall": (70, 110),
              "at": "float3(80.0 + rand(60.0), (rand(2.0) - 1.0) * 25.0, 20.0)", "speed": "float3(70.0, 0.0, 40.0)", "follows": True,
              "tilt": 180, "colour": f"{ASH} * 1.0", "alpha": "0.55 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: ECHO'S IMAGE WHILE IT STANDS: embers rise off it, and small flames stand in a ring at its feet.
IMAGE = {
    "Flash": GLOW["Flash"] | {"wide": (260, 260), "tall": (320, 320), "colour": f"{FIRE} * 5.0"},
    "Aura": GLOW["Aura"] | {"colour": f"{FIRE} * 0.45"},
    "Feet": {"material": "MI_FX_Flame", "rate": 16, "life": (0.4, 0.75), "wide": (22, 38), "tall": (44, 80),
             "at": f"{OUT} * (30.0 + rand(16.0)) + float3(0, 0, -82.0 + rand(8.0))", "speed": "float3(0.0, 0.0, 40.0 + rand(60.0))",
             "tilt": 14, "colour": f"{FIRE} * (0.7 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 30, "life": (0.6, 1.4), "wide": (4, 8), "tall": (10, 22),
               "at": f"{OUT} * rand(34.0) + float3(0, 0, -60.0 + rand(140.0))",
               "speed": f"{OUT} * rand(24.0) + float3(0, 0, 40.0 + rand(110.0))", "drag": 0.5, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 3, "life": (0.8, 1.3), "wide": (50, 80), "tall": (50, 80),
              "at": f"{OUT} * 12.0 + float3(0, 0, 70.0)", "speed": "float3(0.0, 0.0, 60.0 + rand(40.0))", "tilt": 180,
              "colour": f"{ASH} * 1.2", "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: THE WOUND EMBERPIERCE LEAVES, on the side it came in from, along X: a small hot cut that swells and sinks, and drips.
WOUND = {
    "Cut": {"material": "MI_FX_Glow", "rate": 5, "life": (0.5, 0.7), "wide": (13, 17), "tall": (52, 66), "at": "float3(4, 0, 0)",
            "follows": True, "tilt": 25, "colour": f"({FIRE} * 0.8 + 0.2) * 4.0",
            "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})", "grow": "0.85 + 0.25 * {age}"},
    "Heat": {"material": "MI_FX_Glow", "rate": 4, "life": (0.6, 0.8), "wide": (75, 95), "tall": (90, 115), "at": "float3(4, 0, 0)",
             "follows": True, "colour": f"{FIRE} * 0.9", "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})",
             "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Lick": {"material": "MI_FX_Flame", "rate": 7, "life": (0.3, 0.55), "wide": (16, 26), "tall": (34, 60),
             "at": "float3(8, 0, rand(16.0) - 4.0)", "speed": "float3(0.0, 0.0, 60.0 + rand(60.0))", "tilt": 14,
             "colour": f"{FIRE} * (0.7 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Drops": {"material": "MI_FX_Ember", "rate": 8, "life": (0.35, 0.7), "wide": (4, 7), "tall": (10, 20), "at": "float3(10, 0, -6)",
              "speed": f"{OUT} * rand(45.0) + float3(0, 0, 20.0 + rand(50.0))", "falls": -520, "along": True,
              "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: GROUND THAT BURNS, for as long as it does, made for a radius of 2 m with its middle ON the floor: small flames everywhere but in the
#: middle, where the one who left it may stand, and glowing cracks under them.
IN_THE_CIRCLE = f"{OUT} * (50.0 + 140.0 * sqrt(rand(1.0)))"
GROUND = {
    "Cracks": {"material": "MI_FX_Scorch", "rate": 1.4, "life": (1.5, 1.5), "wide": (330, 330), "tall": (330, 330),
               "at": "float3(0, 0, 2)", "floor": True, "colour": f"{FIRE} * 0.5", "alpha": "sin({age} * 3.14159) * 0.8",
               "grow": "0.94 + 0.06 * {age}", "behind": True},
    "Flames": {"material": "MI_FX_Flame", "rate": 36, "life": (0.45, 0.95), "wide": (24, 44), "tall": (46, 92),
               "at": f"{IN_THE_CIRCLE} + float3(0, 0, 16.0)", "speed": "float3(0.0, 0.0, 18.0 + rand(34.0))", "tilt": 12,
               "colour": f"{FIRE} * (0.6 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 12, "life": (0.6, 1.3), "wide": (4, 7), "tall": (10, 22),
               "at": f"{IN_THE_CIRCLE} + float3(0, 0, 14.0)", "speed": f"{OUT} * rand(26.0) + float3(0, 0, 50.0 + rand(110.0))",
               "drag": 0.6, "along": True, "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 3, "life": (0.9, 1.4), "wide": (60, 100), "tall": (60, 100),
              "at": f"{IN_THE_CIRCLE} + float3(0, 0, 40.0)", "speed": "float3(0.0, 0.0, 45.0 + rand(35.0))", "tilt": 180,
              "colour": f"{ASH} * 1.0", "alpha": "0.35 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
# THE WARHAMMER'S, 2026-12-23. ITS WEIGHT IS IN THE GROUND, so what flies is dust and stone, and fire only glows through it.
# DARK PUFFS AND LIGHT ONES MIXED: dust of the floor's own colour could not be seen on a light floor (looked at, 2026-12-23).
DUST_COLOUR = "lerp(float3(0.045, 0.042, 0.04), float3(0.24, 0.215, 0.19), rand(1.0))"
#: DUST BESIDE A FIRE IS WARM GREY-BROWN: the grey above was pale blue beside a column of fire (the film of 2026-12-30).
WARM_DUST = "lerp(float3(0.05, 0.038, 0.028), float3(0.17, 0.125, 0.085), rand(1.0))"
#: THE STONE OF UNBROKEN, dark as the plates on the legs: `DARK_STONE` drawn as a sprite came out pale grey.
CRUST_STONE = "lerp(float3(0.028, 0.025, 0.023), float3(0.075, 0.068, 0.062), rand(1.0))"
#: NOT BLACK: on a pale floor the first chips looked like drawn dots (2026-12-23).
DARK_STONE = "lerp(float3(0.045, 0.041, 0.038), float3(0.19, 0.178, 0.165), rand(1.0))"


#: THE BASIC ATTACK, several times a second: a short thump of dust at the feet of what it struck, and a few glowing splinters. Made for a
#: body 180 cm high.
#: PAST THE BODY it struck: under it, from above, nothing would be seen.
THUMP = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.09, 0.09), "wide": (110, 110), "tall": (90, 90),
              "at": "float3(0, 0, 10)", "colour": f"({FIRE} * 0.7 + 0.3) * 4.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.6 * {age}"},
    "Puff": {"material": "MI_FX_Dust", "burst": 15, "life": (0.45, 0.85), "wide": (100, 165), "tall": (90, 145),
             "at": f"{OUT} * 55.0 + " + on_the_floor("22.0"), "speed": f"{OUT} * (310.0 + rand(150.0)) + float3(0, 0, 20.0 + rand(30.0))",
             "drag": 3.6, "tilt": 180, "colour": DUST_COLOUR, "alpha": "0.85 * (1.0 - {age})", "grow": f"0.45 + 0.75 * {EASE}"},
    # A LOW RING OF DARKER DUST: on a pale floor the pale puff was hardly seen.
    "Ring": {"material": "MI_FX_Dust", "burst": 14, "life": (0.6, 0.95), "wide": (80, 130), "tall": (45, 75),
             "at": f"{OUT} * 70.0 + " + on_the_floor("12.0"), "speed": f"{OUT} * (330.0 + rand(60.0)) + float3(0, 0, 8.0)",
             "drag": 3.4, "tilt": 25, "colour": f"{DUST_COLOUR} * 0.38", "alpha": "0.8 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}"},
    "Splinters": {"material": "MI_FX_Ember", "burst": 13, "life": (0.28, 0.55), "wide": (8, 14), "tall": (26, 52),
                  "at": f"{OUT} * rand(36.0)", "speed": f"{OUT} * (70.0 + rand(490.0)) + float3(0, 0, 60.0 + rand(270.0))", "drag": 1.4,
                  "falls": -900, "along": True, "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
                  "grow": "1.0 - 0.7 * {age}"},
    "Chips": {"material": "MI_FX_Chunk", "burst": 7, "life": (0.35, 0.6), "wide": (9, 17), "tall": (13, 25),
              "at": f"{OUT} * 25.0 + " + on_the_floor("15.0"), "speed": f"{OUT} * (170.0 + rand(190.0)) + float3(0, 0, 160.0 + rand(150.0))",
              "falls": -980, "tilt": 180, "spin": 500, "colour": DARK_STONE, "alpha": "1.0 - {age} * {age} * {age}",
              "grow": "1.0 - 0.3 * {age}"},
}
#: MOLTEN CRUSH, whose blow reaches 350 cm along X: a white blow, and molten drops that spray forward over the enemies in its 80 degrees.
# PLACED IN THE DIRECTION THE EFFECT FACES (`follows`): without it the drops started north of the user, whichever way it struck.
FAN = "((rand(2.0) - 1.0) * 0.66)"
MOLTEN = {
    # SMALL DROPS THAT LIE WHERE THEY FELL and go dark within half a second, the small ones first.
    "Lying": {"follows": True, "material": "MI_FX_Ember", "burst": 15, "after": 0.3, "life": (0.3, 0.75), "wide": (8, 17), "tall": (10, 24),
              "at": f"float3(1.0, {FAN}, 0.0) * (170.0 + rand(190.0)) + float3(0, 0, 1.5)", "floor": True, "colour": f"{FIRE} * (1.5 + rand(3.0))",
              "alpha": "(1.0 - {age}) * (1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.2 * {age}"},
    "Flash": {"follows": True, "material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (420, 420), "tall": (300, 300),
              "at": "float3(135, 0, -40)", "colour": f"({FIRE} * 0.4 + 0.6) * 11.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.7 * {age}"},
    "Light": {"follows": True, "light": 620.0, "burst": 1, "life": (0.5, 0.5), "wide": (1, 1), "tall": (1, 1), "at": "float3(150, 0, 30)",
              "colour": f"{FIRE} * 26.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Smoke": {"follows": True, "material": "MI_FX_Smoke", "burst": 7, "after": 0.2, "life": (0.9, 1.9), "wide": (50, 90), "tall": (100, 170),
              "at": f"float3(140.0, 0.0, 0.0) + {OUT} * rand(70.0) + " + on_the_floor("50.0"), "speed": "float3(16.0, 8.0, 80.0 + rand(60.0))",
              "drag": 0.3, "tilt": 16, "colour": f"{ASH} * 0.6", "alpha": "0.5 * min(1.0, {age} * 6.0) * (1.0 - {age})",
              "grow": f"0.45 + 0.8 * {EASE}", "behind": True},
    # THE METAL ITSELF: heavy drops that stretch as they fly and fall among the enemies.
    "Drops": {"follows": True, "material": "MI_FX_Ember", "burst": 30, "life": (0.45, 0.8), "wide": (16, 30), "tall": (42, 90),
              "at": f"float3(125.0, 0.0, 0.0) + float3(0, {FAN} * 60.0, 0) + " + on_the_floor("25.0"),
              "speed": "float3(400.0 + rand(680.0), (rand(2.0) - 1.0) * 400.0, 170.0 + rand(290.0))", "falls": -1050, "along": True,
              "colour": f"({FIRE} * 0.85 + 0.15) * (6.0 + rand(7.0))", "alpha": "1.0 - {age} * {age} * {age}",
              "grow": "1.0 - 0.45 * {age}"},
    "Spray": {"follows": True, "material": "MI_FX_Ember", "burst": 70, "life": (0.3, 0.75), "wide": (4, 9), "tall": (18, 44),
              "at": "float3(125.0, 0.0, 0.0) + " + on_the_floor("20.0"),
              "speed": "float3(200.0 + rand(900.0), (rand(2.0) - 1.0) * 480.0, 90.0 + rand(420.0))", "drag": 0.8, "falls": -950,
              "along": True, "colour": f"{FIRE} * (6.0 + rand(9.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    # A SHEET OF FIRE thrown low out of the blow, over the floor.
    "Splash": {"follows": True, "material": "MI_FX_Flame", "burst": 17, "life": (0.28, 0.5), "wide": (55, 90), "tall": (120, 210),
               "at": "float3(140.0, 0.0, 0.0) + " + on_the_floor("30.0"),
               "speed": "float3(560.0 + rand(620.0), (rand(2.0) - 1.0) * 560.0, 20.0 + rand(90.0))", "drag": 3.2, "along": True,
               "colour": f"{FIRE} * (0.8 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Dust": {"follows": True, "material": "MI_FX_Dust", "burst": 12, "after": 0.04, "life": (0.5, 1.0), "wide": (90, 150), "tall": (90, 150),
             "at": f"float3(140.0, 0.0, 0.0) + {OUT} * 45.0 + " + on_the_floor("25.0"),
             "speed": f"{OUT} * (150.0 + rand(130.0)) + float3(0, 0, 25.0 + rand(40.0))", "drag": 2.6, "tilt": 180,
             "colour": DUST_COLOUR, "alpha": "0.75 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}


#: WHAT GLOWS COOLS, the light it throws like the ground itself (`generate_ground_looks.py`): a half after 0.4 seconds, a third after one.
#: THE DUST OF A DEMONIC SLAM'S WAVE: one picture has one colour, so this is the lighter half of `DUST_COLOUR` and never its darkest, which is the floor's.
SLAM_DUST = "float3(0.170, 0.153, 0.135)"
COOLS = "exp(-0.35 * Particles.Age) / (1.0 + 2.0 * Particles.Age) * (1.0 - {age})"


def slam(dust: int, sparks: int, tongues: int, glows: int = 1) -> dict:
    """The ground bursts open in a circle of 500 cm: a wave of dust runs outward along the floor and is gone after a second, a thin cloud rises
    over the middle and drifts off, dark smoke stands over the hottest cracks, and small flames burn along them, fewer and fewer.

    ITS FIRST MOMENT IS TORN, orange-white, and no even white ellipse; ITS DUST IS ONE WAVE and no ring of single clouds (the coordinating session on
    the game's pictures, 2026-12-31: "a ring of separate lumps round the blow; the flash an even white ellipse"). `dust` is how thick its cloud is."""
    return bright_moment(on_the_floor("24.0"), f"({FIRE} * 0.5 + 0.5)") | {
        "Light": {"light": 1000.0, "burst": 1, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("120.0"),
                  "colour": f"{FIRE} * 24.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
        # LOW OVER THE MELT, so that the walls round it are lit and not the whole room.
        "Glows": {"light": 420.0, "burst": glows, "life": (3.0, 3.0), "wide": (1, 1), "tall": (1, 1),
                  "at": f"{OUT} * {150.0 if glows > 1 else 0.0} + " + on_the_floor("70.0"), "colour": f"{FIRE} * 11.0", "alpha": COOLS,
                  "grow": "1.0 - 0.1 * {age}"},
        "Wall": wave(500.0, f"{SLAM_DUST} * (0.9 + rand(0.2))", life=(0.9, 0.9)),
        # ONE THIN MASS OVER THE MIDDLE, each picture half over its neighbours: fifteen of them strewn over the whole circle stood alone.
        "Cloud": {"material": "MI_FX_Dust", "burst": 9 + dust // 8, "after": 0.12, "life": (2.0, 3.0), "wide": (400, 500), "tall": (320, 400),
                  "at": f"{OUT} * rand(170.0) + " + on_the_floor("90.0"), "speed": f"{OUT} * 40.0 + float3(46.0, 20.0, 50.0 + rand(50.0))",
                  "drag": 0.35, "tilt": 180, "colour": f"{DUST_COLOUR} * 0.7", "alpha": "0.2 * min(1.0, {age} * 7.0) * (1.0 - {age})",
                  "grow": f"0.55 + 0.75 * {EASE}", "behind": True},
        "Smoke": {"material": "MI_FX_Smoke", "burst": 6 + dust // 4, "after": 0.25, "life": (1.3, 2.8), "wide": (55, 100), "tall": (130, 220),
                  "at": f"{OUT} * (20.0 + rand(190.0)) + " + on_the_floor("70.0"), "speed": "float3(26.0, 12.0, 90.0 + rand(70.0))", "drag": 0.3,
                  "tilt": 16, "colour": f"{ASH} * 0.6", "alpha": "0.5 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}",
                  "behind": True},
        "Tongues": {"material": "MI_FX_Flame", "burst": tongues, "size": THICK, "life": (0.25, 0.5), "wide": (45, 80), "tall": (100, 190),
                    "at": f"{OUT} * (30.0 + rand(210.0)) + " + on_the_floor("30.0"),
                    "speed": f"{OUT} * (60.0 + rand(120.0)) + float3(0, 0, 200.0 + rand(260.0))", "drag": 2.0, "along": True,
                    "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.3 + 0.8 * {EASE}"},
        "Licks": {"material": "MI_FX_Flame", "burst": 6 + tongues // 2, "after": 0.1, "size": THICK, "life": (0.45, 2.0), "wide": (15, 30),
                  "tall": (30, 64), "at": f"{OUT} * (10.0 + rand(200.0)) + " + on_the_floor("16.0"), "speed": "float3(4.0, 2.0, 8.0 + rand(16.0))",
                  "tilt": 14, "colour": f"{FIRE} * (0.6 + rand(0.4))", "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age})",
                  "grow": "1.0 - 0.6 * {age}"},
        "Sparks": {"material": "MI_FX_Ember", "burst": sparks, "size": THICK, "life": (0.4, 1.1), "wide": (4, 9), "tall": (18, 42),
                   "at": f"{OUT} * rand(200.0) + " + on_the_floor("20.0"),
                   "speed": f"{OUT} * (120.0 + rand(520.0)) + float3(0, 0, 220.0 + rand(560.0))", "drag": 1.0, "falls": -900,
                   "along": True, "colour": f"{FIRE} * (4.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
        "Embers": {"material": "MI_FX_Ember", "burst": sparks // 2, "after": 0.35, "life": (1.0, 2.6), "wide": (3, 6), "tall": (5, 10),
                   "at": f"{OUT} * rand(240.0) + " + on_the_floor("5.0"), "speed": f"{OUT} * rand(20.0) + float3(18.0, 8.0, 25.0 + rand(75.0))",
                   "drag": 0.3, "along": True, "colour": f"{FIRE} * (3.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}",
                   "grow": "1.0 - 0.6 * {age}"},
        # DARK, as broken stone is: they were half orange, and looked drawn (the owner on the film, 2026-12-23).
        "Chips": {"material": "MI_FX_Chunk", "burst": 40, "size": THICK, "life": (0.4, 0.8), "wide": (6, 15), "tall": (8, 22),
                  "at": f"{OUT} * (60.0 + rand(240.0)) + " + on_the_floor("15.0"),
                  "speed": f"{OUT} * (120.0 + rand(330.0)) + float3(0, 0, 200.0 + rand(250.0))", "falls": -980, "tilt": 180, "spin": 540,
                  "colour": DARK_STONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    }


SLAM = slam(30, 40, 10)
#: BREAK THE WORLD covers six times the ground: the strongest first moment of all, three glows, and embers that go on rising out of the bowl.
COLLAPSE = slam(48, 90, 18, 3) | {
    "Flash": SLAM["Flash"] | {"colour": f"({FIRE} * 0.4 + 0.6) * (18.0 + 10.0 * frac({NUMBER} * 0.7548777))"},
    "Light": SLAM["Light"] | {"light": 1400.0, "colour": f"{FIRE} * 44.0"},
    # SOFT AND RISING AS ONE: narrow dark ones, each leaning its own way, looked like strokes of a brush.
    "Smoke": SLAM["Smoke"] | {"burst": 16, "life": (1.8, 3.0), "wide": (190, 300), "tall": (200, 310), "tilt": 180,
                              "speed": "float3(22.0, 10.0, 70.0 + rand(25.0))", "alpha": "0.26 * min(1.0, {age} * 4.0) * (1.0 - {age})"},
    "Embers": SLAM["Embers"] | {"burst": 80, "life": (1.2, 3.2), "at": f"{OUT} * rand(420.0) + " + on_the_floor("5.0")},
}
#: AS BROKEN GROUND SHUTS, made for a radius of 5 m: low dust and crumbs along it, the rim first (`ACataclysmGroundLook::Close`).
SETTLE = {
    "Dust": {"material": "MI_FX_Dust", "burst": 22, "life": (1.1, 1.9), "wide": (120, 210), "tall": (80, 130), "at": f"{OUT} * (120.0 + rand(330.0)) + " + on_the_floor("30.0"),
             "speed": f"{OUT} * -30.0 + float3(24.0, 10.0, 12.0 + rand(22.0))", "drag": 0.8, "tilt": 180, "colour": f"{DUST_COLOUR} * 0.8",
             "alpha": "0.5 * min(1.0, {age} * 5.0) * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Crumbs": {"material": "MI_FX_Chunk", "burst": 46, "after": 0.05, "size": THICK, "life": (0.35, 0.7), "wide": (5, 12), "tall": (6, 15),
               "at": f"{OUT} * (60.0 + rand(410.0)) + " + on_the_floor("12.0"), "speed": f"{OUT} * -60.0 + float3(0, 0, 60.0 + rand(120.0))",
               "falls": -700, "tilt": 180, "spin": 400, "colour": DARK_STONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
}
#: THE GRATE OVER THE DUNGEON'S STAIRS HAS FALLEN (`ACataclysmDungeonStairs`): dust comes up out of the opening, 90 cm from its middle, and rolls over the rim.
GRATE_DUST = {
    # SOFT AND DARK: it hangs in the shade of the opening, where light torn dust looked like white flames (2026-12-24).
    "Dust": {"material": "MI_FX_Billow", "burst": 10, "life": (0.95, 1.2), "wide": (90, 150), "tall": (90, 150), "at": f"{OUT} * rand(60.0) + float3(0.0, 0.0, -20.0 + rand(20.0))",
             "speed": f"{OUT} * (50.0 + rand(80.0)) + float3(0.0, 0.0, 70.0 + rand(50.0))", "drag": 2.4, "tilt": 180,
             "colour": "lerp(float3(0.050, 0.046, 0.041), float3(0.085, 0.078, 0.069), rand(1.0))",
             "alpha": "0.35 * min(1.0, {age} * 7.0) * (1.0 - {age})", "grow": f"0.4 + 0.65 * {EASE}"},
    "Crumbs": {"material": "MI_FX_Chunk", "burst": 26, "size": THICK, "life": (0.4, 0.75), "wide": (3, 7), "tall": (4, 9),
               "at": f"{OUT} * (30.0 + rand(55.0)) + float3(0.0, 0.0, -10.0)", "speed": f"{OUT} * (10.0 + rand(50.0)) + float3(0.0, 0.0, 110.0 + rand(120.0))",
               "falls": -700, "tilt": 180, "spin": 400, "colour": DARK_STONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
}
#: UPTHRUST'S RIDGE runs 1000 cm along X in 0.35 seconds, and the dust bursts out with each rock (`CataclysmGroundLook.cpp`).
RISEN = f"(Particles.Age < {ALONG} * 0.35 ? 0.0 : 1.0)"
RIDGE = {
    # WHERE THE HAMMER CAME DOWN, before the first rock stands.
    "Flash": {"follows": True, "material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (380, 380), "tall": (260, 260),
              "at": "float3(40.0, 0.0, 0.0) + " + on_the_floor("40.0"), "colour": f"({FIRE} * 0.6 + 0.4) * 8.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Dust": {"follows": True, "material": "MI_FX_Dust", "burst": 34, "life": (0.8, 1.4), "wide": (110, 180), "tall": (110, 170),
             "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 45.0, 0.0) + " + on_the_floor("35.0"),
             "speed": "float3((rand(2.0) - 1.0) * 60.0, (rand(2.0) - 1.0) * 260.0, 30.0 + rand(80.0))", "drag": 2.2, "tilt": 180,
             "colour": f"{DUST_COLOUR} * (0.8 + rand(0.4))", "alpha": f"0.85 * (1.0 - {{age}}) * {RISEN}",
             "grow": f"0.5 + 0.7 * {EASE}"},
    "Sparks": {"follows": True, "material": "MI_FX_Ember", "burst": 60, "life": (0.6, 1.2), "wide": (5, 10), "tall": (20, 44),
               "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 40.0, 0.0) + " + on_the_floor("30.0"),
               "speed": "float3((rand(2.0) - 1.0) * 130.0, (rand(2.0) - 1.0) * 260.0, 240.0 + rand(480.0))", "drag": 0.8, "falls": -850,
               "along": True, "colour": f"{FIRE} * (6.0 + rand(8.0))", "alpha": f"(1.0 - {{age}} * {{age}}) * {RISEN}",
               "grow": "1.0 - 0.7 * {age}"},
    "Crumbs": {"follows": True, "material": "MI_FX_Chunk", "burst": 80, "life": (0.5, 0.85), "wide": (5, 13), "tall": (6, 17),
               "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 55.0, 60.0 + rand(210.0)) + " + on_the_floor("0.0"),
               "speed": "float3((rand(2.0) - 1.0) * 40.0, (rand(2.0) - 1.0) * 130.0, rand(60.0))", "falls": -620, "tilt": 180, "spin": 420,
               "colour": DARK_STONE, "alpha": f"(1.0 - {{age}} * {{age}} * {{age}}) * {RISEN}", "grow": "1.0 - 0.2 * {age}"},
    "Cloud": {"follows": True, "material": "MI_FX_Dust", "burst": 16, "after": 0.2, "life": (1.8, 2.8), "wide": (170, 280), "tall": (150, 240),
              "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 90.0, 0.0) + " + on_the_floor("60.0"),
              "speed": "float3(20.0, (rand(2.0) - 1.0) * 60.0, 40.0 + rand(40.0))", "drag": 0.4, "tilt": 180, "colour": f"{DUST_COLOUR} * 0.7",
              "alpha": "0.3 * min(1.0, {age} * 7.0) * (1.0 - {age})", "grow": f"0.55 + 0.7 * {EASE}", "behind": True},
    "Tongues": {"follows": True, "material": "MI_FX_Flame", "burst": 14, "life": (0.4, 0.7), "wide": (40, 66), "tall": (80, 140),
                "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 50.0, 0.0) + " + on_the_floor("30.0"),
                "speed": "float3(0.0, (rand(2.0) - 1.0) * 60.0, 60.0 + rand(150.0))", "drag": 1.6, "along": True,
                "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": f"(1.0 - {{age}}) * {RISEN}", "grow": f"0.35 + 0.7 * {EASE}"},
}
#: GROUNDBREAKER'S CRACK as it opens, made for 200 cm: small, because every blow makes one under everything it strikes.
SPLIT = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (210, 210), "tall": (110, 110),
              "at": on_the_floor("20.0"), "colour": f"({FIRE} * 0.8 + 0.2) * 5.0", "alpha": "1.0 - 0.6 * {age}",
              "grow": "1.0 - 0.6 * {age}"},
    "Puff": {"material": "MI_FX_Dust", "burst": 8, "life": (0.35, 0.7), "wide": (55, 95), "tall": (55, 95),
             "at": f"{OUT} * (30.0 + rand(70.0)) + " + on_the_floor("18.0"), "speed": f"{OUT} * (110.0 + rand(90.0)) + float3(0, 0, 25.0)",
             "drag": 3.0, "tilt": 180, "colour": DUST_COLOUR, "alpha": "0.75 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}"},
    "Glow": {"light": 210.0, "burst": 1, "life": (2.0, 2.0), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("60.0"), "colour": f"{FIRE} * 7.0",
             "alpha": COOLS, "grow": "1.0 - 0.1 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 4, "after": 0.2, "life": (0.9, 1.9), "wide": (30, 55), "tall": (70, 120), "at": f"{OUT} * rand(60.0) + " + on_the_floor("40.0"),
              "speed": "float3(16.0, 8.0, 60.0 + rand(50.0))", "drag": 0.3, "tilt": 16, "colour": f"{ASH} * 0.6",
              "alpha": "0.45 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.45 + 0.8 * {EASE}", "behind": True},
    "Crumbs": {"material": "MI_FX_Chunk", "burst": 14, "life": (0.3, 0.6), "wide": (4, 10), "tall": (5, 14), "at": f"{OUT} * (30.0 + rand(110.0)) + " + on_the_floor("10.0"),
               "speed": f"{OUT} * (50.0 + rand(120.0)) + float3(0, 0, 130.0 + rand(150.0))", "falls": -980, "tilt": 180, "spin": 500, "colour": DARK_STONE,
               "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 10, "life": (0.35, 0.8), "wide": (4, 8), "tall": (14, 32),
               "at": f"{OUT} * rand(80.0) + " + on_the_floor("8.0"),
               "speed": f"{OUT} * rand(70.0) + float3(0, 0, 120.0 + rand(260.0))", "drag": 1.0, "falls": -500, "along": True,
               "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: THE GREATAXE'S, 2026-12-23: WIDE ARCS OF HEAVY FIRE. A sweep is `count` strokes side by side on an arc, `half` radians to each side of X at
#: `reach` cm, that appear one after the other from the right to the left within `run` seconds; each then fades within `fades`.
#: FIRE THAT IS NOT HOT IS DARK ORANGE AND BROWN, never red: the colour times itself was that until 2026-12-24, and it showed as the flat bright red
#: that warnings have. As bright as before.
DIM_FIRE = f"{FIRE} * 0.6"


def swept(count: int, half: float) -> tuple[str, str]:
    share = f"({NUMBER} / {count - 1}.0)"
    return share, f"((0.5 - {share}) * {2 * half:.4f})"


def sweep(reach: float, half: float, run: float, fades: float, wide: float, colour: str, count: int = 24, lift: float = 0.0,
          turned: float = 0.0, behind: bool = False, ends: bool = True) -> dict:
    share, turn = swept(count, half)
    turn = f"({turn} + {turned:.4f})"
    long = 2 * half * reach / count * 5.0
    thin = f"(0.2 + 0.8 * sqrt(sin({share} * 2.9 + 0.12)))" if ends else "1.0"
    return {"material": "MI_FX_Slash", "burst": count, "life": (run + fades, run + fades), "wide": (wide, wide), "tall": (long, long),
            "at": f"float3(cos({turn}) * {reach}, sin({turn}) * {reach}, {lift} - {share} * {2 * lift})",
            "speed": f"float3(sin({turn}), -cos({turn}), 0.0) * 5.0", "follows": True, "along": True,
            "size": f"float2({S} * {thin}, {S})", "colour": colour,
            "alpha": f"(Particles.Age < {share} * {run} ? 0.0 : 1.0) * saturate(1.0 - (Particles.Age - {share} * {run}) / {fades}) * (1.0 - 0.1 * {{age}})",
            "grow": "1.0 - 0.15 * {age}", "behind": behind}


def fire_sweep(reach: float, half: float, run: float, fades: float, wide: tuple, long: tuple, colour: str, count: int = 48, loose: float = 60.0,
               turned: float = 0.0, behind: bool = False, lift: float = 0.0) -> dict:
    """A sweep of torn flames that overlap, no two alike: strokes of one kind side by side looked like beads (seen 2026-12-23)."""
    share, turn = swept(count, half)
    turn = f"({turn} + {turned:.4f})"
    return {"material": "MI_FX_FlameDeep", "burst": count, "life": (run + fades * 0.7, run + fades), "wide": wide, "tall": long,
            "at": f"float3(cos({turn}), sin({turn}), 0.0) * ({reach} + (rand(1.0) - 0.5) * {loose}) + float3(0.0, 0.0, rand(24.0) - 12.0"
                  + (f" + {lift} - {share} * {2 * lift}" if lift else "") + ")",
            "speed": f"float3(sin({turn}), -cos({turn}), 0.0) * (60.0 + rand(120.0)) + float3(cos({turn}), sin({turn}), 0.0) * rand(60.0)",
            "follows": True, "along": True, "drag": 2.0, "colour": colour,
            "alpha": f"(Particles.Age < {share} * {run} ? 0.0 : 1.0) * saturate(1.15 - (Particles.Age - {share} * {run}) / {fades}) * "
                     "(1.0 - 0.1 * {age})",
            "grow": "1.0 - 0.3 * {age}", "behind": behind}


def torn(burst: int, reach: float, half: float, run: float, out: float, along: float, **more) -> dict:
    """What flies off the arc's outer edge as the axe passes: outward by `out` cm a second and on in the way of the swing by `along`."""
    share = f"frac({NUMBER} * 0.618034)"
    turn = f"((0.5 - {share}) * {2 * half:.4f})"
    return {"burst": burst, "follows": True, "along": True,
            "at": f"float3(cos({turn}), sin({turn}), 0.0) * ({reach} - 25.0 + rand(40.0)) + float3(0.0, 0.0, rand(30.0) - 15.0)",
            "speed": f"float3(cos({turn}), sin({turn}), 0.0) * ({out} * (0.4 + rand(0.9))) + float3(sin({turn}), -cos({turn}), 0.0) * "
                     f"({along} * (0.4 + rand(0.8))) + float3(0.0, 0.0, UPWARD)"} | more | {
                "alpha": f"(Particles.Age < {share} * {run} ? 0.0 : 1.0) * ({more['alpha']})"}


def rising(spec: dict, up: str) -> dict:
    return spec | {"speed": spec["speed"].replace("UPWARD", up)}


#: WHITE-HOT ONLY AT THE EDGE, THEN YELLOW, ORANGE AND DARK RED, AND NO PINK. The damage type's red made pale is pink, which is what a fire with white
#: added to its colour was (the film of 2026-12-30). The hot colour is that red made yellow, which pales to the white of a flame.
ARC_HOT = f"({FIRE} * 0.55 + float3(0.45, 0.42, 0.1))"


def cut(reach: float, material: str, seconds: float, colour: str, slant: float = 0.0, behind: bool = False) -> dict:
    """ONE CUT AS ONE SURFACE: a single sprite in the plane of the cut, `slant` radians off level, whose outer edge lies at `reach` cm.

    The material draws all of it (`tools/cut_fire.py`): the fire is swept from the cut's beginning on the right to its end on the left within
    `seconds`, with the blade, and then dies from its beginning. The sprite does not turn; its alpha is nothing but its age, which is what the
    material goes by. Until 2026-12-30 an arc was a row of strokes (`sweep`), each a comet with a head of its own: rows of white drops in the film
    of that day. Its second version was one picture of an arc, turned with the blade and eaten away by `M_FX_Sprite`: a smooth filled band, pale
    yellow, with a blunt head.
    """
    life = seconds / cut_fire.CUTS[material]["SWEEP"]
    size = 2.0 * reach / cut_fire.EDGE_AT
    return {"material": material, "burst": 1, "life": (life, life), "wide": (size, size), "tall": (size, size), "at": "float3(0, 0, 0)", "follows": True,
            # HIGH ON THE RIGHT, where the cut begins, and low on the left.
            "plane": (0.0, -math.sin(slant), math.cos(slant)), "colour": colour, "alpha": "1.0 - {age}", "grow": "1.0 + 0.0 * {age}", "behind": behind}


#: THE BASIC ATTACK, made for 240 cm: a dark red arc with a ragged edge, gone 0.15 seconds after it began, and a few sparks out to the side.
# A THIN ARC WITH GAPS: a third as broad as in the film of 2026-12-23, where it looked like a red cloth.
HEW = {
    "Body": fire_sweep(190.0, 1.05, 0.07, 0.08, (22, 44), (60, 130), f"{DIM_FIRE} * (0.2 + rand(0.35))", 26, 34.0, behind=True),
    "Edge": sweep(207.0, 1.05, 0.07, 0.08, 17.0, f"{DIM_FIRE} * 0.42 + {FIRE} * 0.08", 34),
    "Rags": rising(torn(18, 180.0, 1.0, 0.07, 90.0, 260.0, material="MI_FX_FlameDeep", life=(0.1, 0.15), wide=(18, 40), tall=(44, 104),
                        drag=3.5, colour=f"{DIM_FIRE} * 0.34", alpha="1.0 - {age}", grow=f"0.45 + 0.6 * {EASE}"), "rand(40.0)"),
    "Sparks": rising(torn(22, 210.0, 1.0, 0.08, 330.0, 420.0, material="MI_FX_Ember", life=(0.15, 0.32), wide=(5, 9), tall=(22, 46), drag=1.4,
                          falls=-600, colour=f"{FIRE} * (3.0 + rand(5.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"),
                     "40.0 + rand(150.0)"),
}
#: A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS, made for 250 cm, 2026-12-23: to half a circle before the user, and to a whole one. Any
#: weapon's strike may become one, so it shows how far and how wide it reaches and nothing of one skill. The whole one begins behind the user
#: and goes round by their right, as the body turns.
def widened(half: float, run: float, count: int, ends: bool) -> dict:
    most = min(half, 3.0)
    return {
        "Body": fire_sweep(182.0, half, run, 0.16, (44, 84), (90, 180), f"{DIM_FIRE} * 0.42", count, 96.0, behind=True),
        "Heat": fire_sweep(214.0, half, run, 0.12, (26, 48), (80, 150), f"{FIRE} * 0.55", count, 34.0),
        "Edge": sweep(236.0, half, run, 0.09, 14.0, f"{DIM_FIRE} * 0.4 + {FIRE} * 0.35", count + 8, ends=ends),
        "Rags": rising(torn(count, 205.0, most, run, 110.0, 280.0, material="MI_FX_FlameDeep", life=(0.16, 0.34), wide=(22, 46), tall=(56, 124),
                            drag=3.5, colour=f"{FIRE} * 0.4", alpha="1.0 - {age}", grow=f"0.45 + 0.6 * {EASE}"), "rand(50.0)"),
        "Sparks": rising(torn(count + 6, 238.0, most, run, 330.0, 420.0, material="MI_FX_Ember", life=(0.25, 0.6), wide=(5, 9), tall=(22, 46),
                              drag=1.4, falls=-650, colour=f"{FIRE} * (3.5 + rand(6.0))", alpha="1.0 - {age} * {age}",
                              grow="1.0 - 0.7 * {age}"), "40.0 + rand(170.0)"),
        "Smoke": rising(torn(count // 4, 200.0, most, run, 50.0, 90.0, material="MI_FX_Smoke", after=0.06, life=(0.45, 0.8), wide=(80, 130),
                             tall=(80, 130), colour=f"{ASH} * 0.7", alpha="0.35 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True),
                        "25.0 + rand(30.0)"),
    }


SWEEP_HALF = widened(1.5708, 0.1, 34, True)
SWEEP_ROUND = widened(3.1416, 0.18, 58, False)
#: MOLTEN CLEAVE, made for 400 cm: a white edge inside a broad sheet of fire, and molten drops thrown far over the ones it struck.
CLEAVE = {
    "Light": LAYER["Light"] | {"light": 620.0, "at": "float3(230, 0, 40)", "follows": True, "colour": f"{FIRE} * 26.0"},
    "Sheet": fire_sweep(265.0, 1.05, 0.11, 0.36, (90, 150), (170, 290), f"{FIRE} * 0.8", 40, 110.0, behind=True),
    "Heat": fire_sweep(322.0, 1.05, 0.11, 0.3, (60, 100), (130, 240), f"{FIRE} * 1.5", 44, 50.0),
    "Edge": sweep(352.0, 1.05, 0.11, 0.2, 30.0, f"{FIRE} * 1.6 + 0.35", 40),
    "Flames": rising(torn(30, 330.0, 1.0, 0.11, 230.0, 330.0, material="MI_FX_Flame", life=(0.3, 0.62), wide=(55, 95), tall=(120, 210),
                          drag=3.2, colour=f"{FIRE} * (0.7 + rand(0.6))", alpha="1.0 - {age}", grow=f"0.4 + 0.75 * {EASE}"),
                     "10.0 + rand(90.0)"),
    "Drops": rising(torn(34, 345.0, 1.0, 0.11, 420.0, 300.0, material="MI_FX_Ember", life=(0.5, 0.9), wide=(15, 28), tall=(34, 74), falls=-1050,
                         colour=f"({FIRE} * 0.85 + 0.15) * (6.0 + rand(7.0))", alpha="1.0 - {age} * {age} * {age}",
                         grow="1.0 - 0.45 * {age}"), "120.0 + rand(270.0)"),
    "Spray": rising(torn(70, 345.0, 1.0, 0.11, 520.0, 420.0, material="MI_FX_Ember", life=(0.3, 0.8), wide=(4, 9), tall=(18, 44), drag=0.9,
                         falls=-850, colour=f"{FIRE} * (6.0 + rand(9.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"),
                    "60.0 + rand(330.0)"),
    "Smoke": rising(torn(12, 300.0, 0.95, 0.11, 60.0, 90.0, material="MI_FX_Smoke", after=0.1, life=(0.6, 1.1), wide=(120, 190), tall=(120, 190),
                         colour=f"{ASH} * 1.0", alpha="0.6 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "40.0 + rand(40.0)"),
}
#: PYROCLASM'S WHEEL, made for 350 cm: two arms of fire that go round the user together, half a turn each, in the time to the next blow. The
#: middle stays free, so that the user is seen.
WHEEL_RUN = 0.4


def THIN(reach: float, fades: float, wide: tuple, long: tuple, colour: str, count: int, loose: float, turned: float) -> dict:
    """One arm of the wheel, narrow at both ends: enemies in it must stay to be seen (the coordinator's list, 2026-12-23)."""
    share, _ = swept(count, 1.75)
    return fire_sweep(reach, 1.75, WHEEL_RUN, fades, wide, long, colour, count, loose, turned=turned, behind=reach < 250.0) | {
        "size": f"float2({S} * (0.45 + 0.75 * sin({share} * 3.0 + 0.07)), {S})"}


WHEEL = {
    "Light": LAYER["Light"] | {"light": 560.0, "life": (0.6, 0.6), "at": "float3(0, 0, 60)", "colour": f"{FIRE} * 18.0",
                               "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age})"},
    "SheetA": THIN(212.0, 0.34, (52, 92), (150, 260), f"{FIRE} * 0.62", 32, 100.0, 0.0),
    "SheetB": THIN(212.0, 0.34, (52, 92), (150, 260), f"{FIRE} * 0.62", 32, 100.0, 3.14159),
    "HeatA": THIN(284.0, 0.26, (36, 62), (120, 220), f"{FIRE} * 1.3", 40, 40.0, 0.0),
    "HeatB": THIN(284.0, 0.26, (36, 62), (120, 220), f"{FIRE} * 1.3", 40, 40.0, 3.14159),
    "Smoke": rising(torn(16, 290.0, 3.14159, 0.35, 60.0, 130.0, material="MI_FX_Smoke", after=0.1, life=(0.7, 1.3), wide=(90, 150), tall=(100, 170),
                         colour=f"{ASH} * 0.8", alpha="0.4 * min(1.0, {age} * 6.0) * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True),
                    "50.0 + rand(40.0)"),
    "EdgeA": sweep(312.0, 1.75, WHEEL_RUN, 0.16, 26.0, f"{FIRE} * 1.5 + 0.3", 44),
    "EdgeB": sweep(312.0, 1.75, WHEEL_RUN, 0.16, 26.0, f"{FIRE} * 1.5 + 0.3", 44, turned=3.14159),
    "Flames": rising(torn(38, 290.0, 3.14159, 0.35, 90.0, 520.0, material="MI_FX_Flame", life=(0.45, 0.75), wide=(50, 90), tall=(120, 220),
                          drag=2.6, colour=f"{FIRE} * (0.7 + rand(0.5))", alpha="1.0 - {age}", grow=f"0.4 + 0.7 * {EASE}"),
                     "10.0 + rand(120.0)"),
    "Sparks": rising(torn(44, 305.0, 3.14159, 0.35, 260.0, 640.0, material="MI_FX_Ember", life=(0.45, 0.95), wide=(5, 9), tall=(24, 52), drag=1.2,
                          falls=-500, colour=f"{FIRE} * (5.0 + rand(8.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"),
                     "60.0 + rand(260.0)"),
}
#: ITS LAST BLOW: everything that turned flies outward.
BLAST = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (900, 900), "tall": (620, 620), "at": "float3(0, 0, 0)",
              "colour": f"({FIRE} * 0.7 + 0.3) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": LAYER["Light"] | {"light": 1000.0, "life": (0.7, 0.7), "at": "float3(0, 0, 80)", "colour": f"{FIRE} * 34.0"},
    "Wall": {"material": "MI_FX_Flame", "burst": 44, "life": (0.4, 0.75), "wide": (85, 140), "tall": (170, 290), "at": f"{OUT} * 110.0 + float3(0, 0, -30.0 + rand(40.0))",
             "speed": f"{OUT} * (780.0 + rand(420.0)) + float3(0, 0, 30.0 + rand(150.0))", "drag": 3.4, "along": True,
             "colour": f"{FIRE} * (0.8 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.8 * {EASE}"},
    "Rays": {"material": "MI_FX_Ember", "burst": 34, "life": (0.16, 0.36), "wide": (16, 30), "tall": (160, 320), "at": f"{OUT} * 90.0",
             "speed": f"({OUT} + float3(0, 0, rand(0.35))) * (1100.0 + rand(700.0))", "drag": 3.5, "along": True,
             "colour": f"({FIRE} * 0.7 + 0.3) * 9.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 90, "life": (0.5, 1.2), "wide": (5, 10), "tall": (24, 54), "at": f"{OUT} * 100.0",
               "speed": f"{OUT} * (300.0 + rand(800.0)) + float3(0, 0, 90.0 + rand(420.0))", "drag": 1.1, "falls": -800, "along": True,
               "colour": f"{FIRE} * (6.0 + rand(9.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 20, "after": 0.14, "life": (0.7, 1.4), "wide": (170, 270), "tall": (170, 270),
              "at": f"{OUT} * (190.0 + rand(120.0))", "speed": f"{OUT} * 130.0 + float3(0, 0, 40.0 + rand(60.0))", "drag": 1.0, "tilt": 180,
              "colour": f"{ASH} * 1.0", "alpha": "0.7 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: INFERNAL PLUNGE as it lands, made for 500 cm: the line it came down along, from high behind it, still burns, the top going out first;
#: and the ground bursts.
FELL = f"({ALONG})"
# THE TRAIL COMES DOWN THE WAY THE BODY DOES, from 260 cm: from 555 it began far above the body that leapt (the film of 2026-12-23).
PLUNGE = {
    "Trail": {"follows": True, "material": "MI_FX_Flame", "burst": 40, "life": (0.45, 0.95), "wide": (60, 115), "tall": (120, 230),
              "at": f"float3(-415.0, 0.0, 260.0) * (1.0 - {FELL}) + float3(rand(50.0) - 25.0, rand(50.0) - 25.0, rand(40.0) - 40.0)",
              # THEY LEAN BACK ALONG THE WAY OF THE FALL: upright they stood in a row like a fence.
              "speed": "float3(-0.848, 0.0, 0.53) * (70.0 + rand(210.0)) + float3(0.0, (rand(2.0) - 1.0) * 50.0, rand(50.0))", "drag": 1.8, "along": True,
              "colour": f"{FIRE} * (0.7 + rand(0.6))", "alpha": f"saturate((1.0 - {{age}}) * (0.5 + 1.0 * {FELL}))",
              "grow": f"(0.22 + 0.9 * {FELL}) * (0.6 + 0.5 * {EASE})"},
    "Cinders": {"follows": True, "material": "MI_FX_Ember", "burst": 50, "life": (0.5, 1.2), "wide": (5, 9), "tall": (16, 36),
                "at": f"float3(-415.0, 0.0, 260.0) * (1.0 - {FELL}) + float3(rand(60.0) - 30.0, rand(60.0) - 30.0, 0.0)",
                "speed": "float3(rand(80.0) - 40.0, (rand(2.0) - 1.0) * 90.0, rand(60.0) - 60.0)", "drag": 0.6, "falls": -160, "along": True,
                "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
} | slam(20, 70, 22)
del PLUNGE["Chips"]
#: THE THROWN AXE: a wheel of fire that lies flat and turns with it, and what it leaves behind in the air. Plays until the axe is back.
FLIGHT = {
    "Heat": {"material": "MI_FX_Glow", "rate": 10, "life": (0.2, 0.3), "wide": (330, 330), "tall": (200, 200), "at": "float3(0, 0, 0)",
             "follows": True, "colour": f"{FIRE} * 1.1", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Light": {"light": 420.0, "rate": 12, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)", "follows": True,
              "colour": f"{FIRE} * 9.0", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Wheel": {"material": "MI_FX_Flame", "rate": 130, "life": (0.12, 0.24), "wide": (34, 58), "tall": (90, 150), "at": f"{OUT} * (62.0 + rand(26.0))",
              "speed": f"float3(sin({ROUND}), -cos({ROUND}), 0.0) * (520.0 + rand(200.0))", "follows": True, "drag": 1.0, "along": True,
              "colour": f"{FIRE} * (1.0 + rand(0.7))", "alpha": "1.0 - {age}", "grow": "0.8 + 0.4 * {age}"},
    "Tail": {"material": "MI_FX_Flame", "rate": 110, "life": (0.3, 0.65), "wide": (44, 82), "tall": (80, 150), "at": f"{OUT} * rand(60.0)",
             "speed": f"{OUT} * (20.0 + rand(50.0)) + float3(0, 0, 30.0 + rand(80.0))", "drag": 1.5, "tilt": 25,
             "colour": f"{FIRE} * (0.6 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "rate": 90, "life": (0.3, 0.7), "wide": (4, 8), "tall": (22, 46), "at": f"{OUT} * 75.0",
               "speed": f"float3(sin({ROUND}), -cos({ROUND}), 0.0) * (260.0 + rand(330.0)) + float3(0, 0, 30.0 + rand(150.0))", "drag": 1.3,
               "falls": -600, "along": True, "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
}
#: FIRE THAT BREAKS OUT of the axe's head and of each shoulder: it stays behind as they move. The game sizes it.
BLAZE = {
    "Catch": {"material": "MI_FX_Flame", "burst": 6, "life": (0.25, 0.45), "wide": (24, 40), "tall": (52, 92), "at": f"{OUT} * 8.0",
              "speed": f"{OUT} * (40.0 + rand(50.0)) + float3(0, 0, 150.0 + rand(130.0))", "drag": 2.0, "tilt": 16,
              "colour": f"{FIRE} * (0.9 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Flames": {"material": "MI_FX_Flame", "rate": 28, "life": (0.25, 0.5), "wide": (13, 25), "tall": (28, 56),
               "at": f"{OUT} * rand(8.0) + float3(0, 0, 8.0)", "speed": f"{OUT} * rand(14.0) + float3(0, 0, 45.0 + rand(60.0))", "drag": 1.0,
               "tilt": 14, "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 12, "life": (0.5, 1.1), "wide": (3, 6), "tall": (9, 20), "at": f"{OUT} * rand(12.0)",
               "speed": f"{OUT} * rand(40.0) + float3(0, 0, 60.0 + rand(130.0))", "drag": 0.7, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: OVER LAVA AND SLAG, for as long as it lies there, made for a radius of 2 m like `GROUND`: bubbles that swell on it and burst, a few low
#: flames, and heat. THE BUBBLES ARE SOLID, bright in the middle: as rings they looked drawn (2026-12-23). The lava itself is the ground's material (`generate_ground_looks.py`).
IN_THE_POOL = f"{OUT} * (125.0 * sqrt(rand(1.0)))"
LAVA = {
    "Haze": {"material": "MI_FX_Glow", "rate": 2, "life": (1.0, 1.4), "wide": (380, 440), "tall": (190, 230), "at": "float3(0, 0, 20.0)",
             "colour": f"{FIRE} * 0.05", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Bubbles": {"material": "MI_FX_Ember", "rate": 9, "size": THICK, "life": (0.45, 0.9), "wide": (18, 40), "tall": (18, 40),
                "at": f"{IN_THE_POOL} + float3(0, 0, 4.0)", "floor": True, "colour": f"{FIRE} * 2.2",
                "alpha": "min(1.0, {age} * 5.0) * (1.0 - {age} * {age} * {age} * {age})", "grow": f"0.25 + 0.75 * {EASE}"},
    "Pops": {"material": "MI_FX_Ember", "rate": 15, "size": THICK, "life": (0.4, 0.8), "wide": (7, 14), "tall": (14, 32),
             "at": f"{IN_THE_POOL} + float3(0, 0, 5.0)", "speed": f"{OUT} * (15.0 + rand(45.0)) + float3(0, 0, 90.0 + rand(110.0))", "falls": -420,
             "along": True, "colour": f"({FIRE} * 0.9 + 0.1) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age} * {age}",
             "grow": "1.0 - 0.5 * {age}"},
    "Licks": {"material": "MI_FX_Flame", "rate": 10, "size": THICK, "life": (0.4, 0.8), "wide": (22, 40), "tall": (42, 78),
              "at": f"{OUT} * (90.0 + 80.0 * rand(1.0)) + float3(0, 0, 12.0)", "speed": "float3(0.0, 0.0, 20.0 + rand(34.0))", "tilt": 12,
              "colour": f"{FIRE} * (0.6 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Embers": GROUND["Embers"] | {"rate": 10},
    "Smoke": GROUND["Smoke"] | {"rate": 5, "life": (1.2, 2.2), "colour": f"{ASH} * 0.6"},
}


def burning(flames: int, embers: int) -> dict:
    """Ground that burns densely, made for a radius of 2 m like `GROUND`, whose few small flames are lost on a large circle."""
    everywhere = f"{OUT} * (190.0 * sqrt(rand(1.0)))"
    return {
        "Cracks": GROUND["Cracks"] | {"rate": 2.2, "wide": (380, 380), "tall": (380, 380), "colour": f"{FIRE} * 0.7",
                                      "at": f"{OUT} * rand(24.0) + float3(0, 0, 2)"},
        "Flames": GROUND["Flames"] | {"rate": flames, "size": THICK, "wide": (30, 58), "tall": (60, 125), "at": f"{everywhere} + float3(0, 0, 20.0)",
                                      "colour": f"{FIRE} * (0.7 + rand(0.5))"},
        "Embers": GROUND["Embers"] | {"rate": embers, "size": THICK, "at": f"{everywhere} + float3(0, 0, 14.0)"},
        "Smoke": GROUND["Smoke"] | {"rate": 7, "life": (1.2, 2.2), "at": f"{everywhere} + float3(0, 0, 40.0)"},
    }


def without_its_flames(emitters: dict) -> dict:
    """What flies over ground that the game sets on fire itself (`CataclysmBurningFloor.cpp`): its embers. Flames, soot and smoke are that floor's own."""
    return {"Embers": emitters["Embers"]}


#: UNDER PYROCLASM, one circle of 5 m, and along the way of the thrown axe, many of 1.5 m in a line.
BLAZING, TRAIL = burning(210, 40), burning(34, 8)
# PYROCLASM'S OWN are fewer, darker and of very different sizes, with more smoke: many alike looked cut out.
BLAZING["Flames"] |= {"rate": 120, "wide": (16, 62), "tall": (30, 135), "colour": f"{FIRE} * (0.3 + rand(0.6))"}
BLAZING["Smoke"] |= {"rate": 15}
#: THE SKILL ENCHANTMENTS' OWN, 2026-12-23.
#: ASHWALK AS A FLIGHT: the user is a cloud of ash with fire in it, 180 cm high, and leaves smoke and embers behind as it flies.
ASH_CLOUD = {
    "Core": {"follows": True, "material": "MI_FX_Smoke", "rate": 42, "life": (0.28, 0.45), "wide": (95, 150), "tall": (95, 150),
             "at": f"{OUT} * rand(26.0) + float3(0, 0, -55.0 + rand(110.0))", "speed": f"{OUT} * (20.0 + rand(40.0))", "drag": 1.0, "tilt": 180,
             "colour": f"{ASH} * (0.8 + rand(0.5))", "alpha": "0.95 * (1.0 - {age} * {age})", "grow": f"0.6 + 0.5 * {EASE}"},
    "Fire": {"follows": True, "material": "MI_FX_FlameDeep", "rate": 30, "life": (0.2, 0.38), "wide": (38, 66), "tall": (75, 130),
             "at": f"{OUT} * rand(32.0) + float3(0, 0, -60.0 + rand(95.0))", "speed": f"{OUT} * rand(40.0) + float3(0, 0, 70.0 + rand(110.0))",
             "drag": 1.5, "tilt": 25, "colour": f"{FIRE} * (0.8 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Glow": {"follows": True, "material": "MI_FX_Glow", "rate": 9, "life": (0.22, 0.32), "wide": (240, 300), "tall": (240, 300), "at": "float3(0, 0, -10.0)",
             "colour": f"{FIRE} * 0.75", "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})", "grow": "0.9 + 0.2 * {age}", "behind": True},
    # WHAT IT LEAVES BEHIND stays where it was made, so the way it flew is seen.
    "Wake": {"material": "MI_FX_Smoke", "rate": 60, "life": (0.45, 0.95), "wide": (60, 115), "tall": (60, 115),
             "at": f"{OUT} * rand(34.0) + float3(0, 0, -60.0 + rand(100.0))", "speed": f"{OUT} * rand(35.0) + float3(0, 0, 15.0 + rand(40.0))",
             "drag": 1.0, "tilt": 180, "colour": f"{ASH} * (0.9 + rand(0.6))", "alpha": "0.75 * (1.0 - {age})", "grow": f"0.6 + 0.7 * {EASE}",
             "behind": True},
    "Embers": {"material": "MI_FX_Ember", "rate": 130, "life": (0.4, 1.1), "wide": (4, 8), "tall": (10, 26),
               "at": f"{OUT} * rand(42.0) + float3(0, 0, -75.0 + rand(130.0))", "speed": f"{OUT} * (20.0 + rand(90.0)) + float3(0, 0, rand(90.0) - 20.0)",
               "drag": 1.2, "falls": -120, "along": True, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Flakes": {"material": "MI_FX_Chunk", "rate": 34, "life": (0.5, 1.0), "wide": (5, 11), "tall": (7, 15),
               "at": f"{OUT} * rand(40.0) + float3(0, 0, -50.0 + rand(110.0))", "speed": f"{OUT} * rand(70.0) + float3(0, 0, rand(60.0) - 20.0)",
               "drag": 1.5, "falls": -130, "tilt": 180, "spin": 260, "colour": BASALT, "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.4 * {age}"},
}
#: A THIN STREAK OF ASH from one place to another, 400 cm along X: a step the user takes in no time, or what flies to a place it throws at.
ASH_TRAIL = {
    "Streak": {"material": "MI_FX_Slash", "burst": 2, "life": (0.3, 0.42), "wide": (22, 40), "tall": (430, 430), "at": "float3(200, 0, 0)",
               "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.1",
               "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Ash": {"material": "MI_FX_Smoke", "burst": 30, "life": (0.4, 0.95), "wide": (42, 80), "tall": (42, 80),
            "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 12.0 * {BESIDE}, rand(40.0) - 20.0)",
            "speed": "float3(60.0 + rand(70.0), (rand(2.0) - 1.0) * 22.0, 10.0 + rand(35.0))", "drag": 1.2, "follows": True, "size": THICK,
            "tilt": 180, "colour": f"{ASH} * (0.9 + rand(0.6))", "alpha": f"{PASSED} * 0.85 * (1.0 - {{age}})", "grow": f"0.5 + 0.7 * {EASE}",
            "behind": True},
    "Embers": {"material": "MI_FX_Ember", "burst": 46, "life": (0.35, 0.95), "wide": (4, 8), "tall": (12, 30),
               "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 16.0 * {BESIDE}, rand(50.0) - 25.0)",
               "speed": "float3(70.0 + rand(150.0), (rand(2.0) - 1.0) * 60.0, 10.0 + rand(70.0))", "drag": 1.6, "falls": -150, "follows": True,
               "along": True, "size": THICK, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})",
               "grow": "1.0 - 0.6 * {age}"},
    "Tip": {"material": "MI_FX_Glow", "burst": 1, "after": 0.1, "life": (0.1, 0.1), "wide": (110, 110), "tall": (110, 110), "at": "float3(395, 0, 0)",
            "follows": True, "size": THICK, "colour": f"({FIRE} * 0.8 + 0.2) * 5.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
}


def swelling(after: float, smoke: int, flames: int, strong: float) -> dict:
    """One of three steps in which a wound that will burst grows: more smoke, more flame, and larger."""
    name = f"{after:.1f}".replace(".", "")
    return {
        f"Smoke{name}": {"material": "MI_FX_Smoke", "burst": smoke, "after": after, "life": (0.6, 1.0), "wide": (34 * strong, 60 * strong),
                         "tall": (34 * strong, 60 * strong), "at": f"{OUT} * rand(16.0) + float3(0, 0, 10.0 + rand(40.0))",
                         "speed": f"{OUT} * rand(26.0) + float3(0, 0, 60.0 + rand(90.0))", "drag": 0.5, "tilt": 180, "colour": f"{ASH} * 1.1",
                         "alpha": "0.8 * min(1.0, {age} * 5.0) * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        f"Licks{name}": {"material": "MI_FX_Flame", "burst": flames, "after": after, "life": (0.35, 0.75), "wide": (18 * strong, 30 * strong),
                         "tall": (38 * strong, 66 * strong), "at": f"{OUT} * (12.0 + rand(14.0)) + float3(0, 0, -10.0 + rand(50.0))",
                         "speed": f"{OUT} * rand(20.0) + float3(0, 0, 60.0 + rand(90.0))", "tilt": 16, "colour": f"{FIRE} * (0.8 + rand(0.5))",
                         "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.35 + 0.75 * {EASE}"},
    }


#: A WOUND THAT WILL BURST, 2 seconds long, on a body 180 cm high: it glows and smokes, stronger to the end, and beats faster and faster.
FESTER = {
    "Heart": {"follows": True, "material": "MI_FX_Glow", "burst": 1, "life": (2.0, 2.0), "wide": (85, 85), "tall": (100, 100), "at": "float3(0, 0, 18)",
              "colour": f"({FIRE} * 0.85 + 0.15) * 3.4", "alpha": "(0.35 + 0.65 * {age}) * (0.72 + 0.28 * sin(44.0 * {age} * {age}))",
              "grow": "0.45 + 0.75 * {age} * {age}"},
    "Heat": {"follows": True, "material": "MI_FX_Glow", "burst": 1, "life": (2.0, 2.0), "wide": (300, 300), "tall": (330, 330), "at": "float3(0, 0, 0)",
             "colour": f"{FIRE} * 1.0", "alpha": "0.2 + 0.8 * {age} * {age}", "grow": "0.5 + 0.5 * {age}", "behind": True},
} | swelling(0.0, 5, 4, 1.0) | swelling(0.7, 8, 7, 1.35) | swelling(1.3, 12, 12, 1.75)
#: AND THE BURST: fire torn out of the body to 250 cm on every side.
RUPTURE = {
    "Scorch": LAYER["Scorch"] | {"wide": (300, 300), "tall": (300, 300)},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (200, 200), "tall": (190, 190), "at": "float3(0, 0, 10)",
              "colour": f"({FIRE} * 0.65 + 0.35) * 9.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": LAYER["Light"] | {"light": 480.0, "life": (0.6, 0.6), "at": "float3(0, 0, 60)", "colour": f"{FIRE} * 16.0"},
    "Torn": {"material": "MI_FX_Flame", "burst": 34, "life": (0.35, 0.68), "wide": (60, 105), "tall": (130, 230), "at": f"{OUT} * 30.0 + float3(0, 0, rand(40.0) - 25.0)",
             "speed": f"{OUT} * (430.0 + rand(330.0)) + float3(0, 0, rand(130.0) - 20.0)", "drag": 3.2, "along": True,
             "colour": f"{FIRE} * (0.8 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.85 * {EASE}"},
    "Plume": {"material": "MI_FX_Flame", "burst": 9, "life": (0.4, 0.8), "wide": (70, 115), "tall": (130, 220), "at": f"{OUT} * rand(28.0)",
              "speed": f"{OUT} * (20.0 + rand(90.0)) + float3(0, 0, 200.0 + rand(220.0))", "drag": 2.2, "along": True,
              "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Rays": {"material": "MI_FX_Ember", "burst": 28, "life": (0.14, 0.3), "wide": (12, 22), "tall": (110, 220), "at": f"{OUT} * 35.0 + float3(0, 0, 10)",
             "speed": f"({OUT} + float3(0, 0, rand(0.6))) * (650.0 + rand(520.0))", "drag": 4.0, "along": True,
             "colour": f"({FIRE} * 0.7 + 0.3) * 9.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Sparks": LAYER["Sparks"] | {"burst": 64, "at": f"{OUT} * 25.0", "speed": f"{OUT} * (180.0 + rand(560.0)) + float3(0, 0, 100.0 + rand(420.0))"},
    "Splinters": LAYER["Splinters"] | {"burst": 20, "speed": f"{OUT} * (120.0 + rand(330.0)) + float3(0, 0, 180.0 + rand(260.0))"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 18, "after": 0.12, "life": (0.6, 1.25), "wide": (110, 180), "tall": (110, 180),
              "at": f"{OUT} * (70.0 + rand(110.0)) + float3(0, 0, rand(40.0) - 20.0)", "speed": f"{OUT} * 70.0 + float3(0, 0, 45.0 + rand(60.0))",
              "drag": 0.9, "tilt": 180, "colour": f"{ASH} * 1.0", "alpha": "0.75 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: ECHO'S RETURN, 300 cm, round the user who comes out in its middle: everything begins beside the body and low, so that it stays free. OUR
#: OWN since 2026-12-23, because a pack's burst stayed 3 m wide however far Echo struck.
RETURN = {
    "Scorch": LAYER["Scorch"] | {"wide": (520, 520), "tall": (520, 520)},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (620, 620), "tall": (300, 300), "at": on_the_floor("50.0"),
              "colour": f"({FIRE} * 0.7 + 0.3) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}", "behind": True},
    "Light": LAYER["Light"] | {"light": 900.0, "life": (0.6, 0.6), "at": "float3(0, 0, 10)", "colour": f"{FIRE} * 30.0"},
    "Torn": {"material": "MI_FX_Flame", "burst": 48, "life": (0.4, 0.75), "wide": (70, 115), "tall": (130, 230),
             "at": f"{OUT} * 62.0 + " + on_the_floor("22.0 + rand(40.0)"), "speed": f"{OUT} * (430.0 + rand(330.0)) + float3(0, 0, 10.0 + rand(90.0))",
             "drag": 3.2, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.85 * {EASE}"},
    "Tongues": {"material": "MI_FX_Flame", "burst": 26, "after": 0.08, "life": (0.5, 1.0), "wide": (50, 85), "tall": (90, 160),
                "at": f"{OUT} * (130.0 + rand(140.0)) + " + on_the_floor("34.0"), "speed": "float3(0.0, 0.0, 40.0 + rand(120.0))", "drag": 1.6,
                "along": True, "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Rays": RUPTURE["Rays"] | {"burst": 36, "at": f"{OUT} * 65.0 + " + on_the_floor("60.0"), "speed": f"({OUT} + float3(0, 0, rand(0.4))) * (640.0 + rand(480.0))"},
    "Sparks": LAYER["Sparks"] | {"burst": 70, "at": f"{OUT} * 60.0 + " + on_the_floor("45.0"),
                                 "speed": f"{OUT} * (200.0 + rand(560.0)) + float3(0, 0, 100.0 + rand(360.0))"},
    "Smoke": RUPTURE["Smoke"] | {"burst": 22, "at": f"{OUT} * (120.0 + rand(130.0)) + " + on_the_floor("40.0 + rand(30.0)")},
}
#: WHAT A TRAP OR A GADGET SHOWS ITSELF, 2026-12-23. The player makes no movement for its cast, so the device has to be seen doing it.
#: IT STRIKES, for a skill that draws nothing between the user and the enemy: a flash at its top and sparks that leave it that way (+X).
DEVICE_STRIKE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (170, 170), "tall": (170, 170), "at": "float3(10, 0, 0)",
              "follows": True, "colour": f"({FIRE} * 0.6 + 0.4) * 9.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Jet": {"material": "MI_FX_Flame", "burst": 9, "life": (0.16, 0.3), "wide": (26, 42), "tall": (70, 130), "at": "float3(15.0, 0.0, 0.0)",
            "speed": "float3(420.0 + rand(260.0), (rand(2.0) - 1.0) * 90.0, (rand(2.0) - 1.0) * 50.0)", "follows": True, "drag": 4.0, "along": True,
            "colour": f"{FIRE} * (0.9 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 22, "life": (0.2, 0.5), "wide": (5, 9), "tall": (30, 60), "at": "float3(15.0, 0.0, 0.0)",
               "speed": "float3(500.0 + rand(500.0), (rand(2.0) - 1.0) * 190.0, rand(190.0) - 40.0)", "follows": True, "drag": 1.6, "falls": -500,
               "along": True, "colour": f"{FIRE} * (6.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: AND FLARES for a shot of several times its damage, at the gadget and on what that struck: a column of fire and a ring on the floor.
DEVICE_FLARE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (420, 420), "tall": (420, 420), "at": "float3(0, 0, 10)",
              "colour": f"({FIRE} * 0.6 + 0.4) * 12.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": LAYER["Light"] | {"light": 620.0, "colour": f"{FIRE} * 34.0"},
    "Ring": LAYER["Ring"] | {"wide": (380, 380), "tall": (380, 380), "life": (0.36, 0.36), "at": "float3(0, 0, 2)"},
    "Column": {"material": "MI_FX_Flame", "burst": 16, "life": (0.3, 0.6), "wide": (60, 100), "tall": (150, 260), "at": f"{OUT} * rand(22.0)",
               "speed": f"{OUT} * rand(50.0) + float3(0, 0, 260.0 + rand(330.0))", "drag": 2.4, "along": True,
               "colour": f"{FIRE} * (1.0 + rand(0.7))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": LAYER["Sparks"] | {"burst": 46, "speed": f"{OUT} * (120.0 + rand(360.0)) + float3(0, 0, 260.0 + rand(560.0))"},
}
#: ENEMIES ARE DRAWN IN from 500 cm: streaks that run in along the floor, and a ring that closes. `drag` would stop them short.
DEVICE_PULL = {
    "Ring": LAYER["Ring"] | {"wide": (1000, 1000), "tall": (1000, 1000), "life": (0.3, 0.3), "at": "float3(0, 0, 1)", "alpha": "0.3 + 0.7 * {age}",
                             "grow": f"1.0 - 0.9 * {EASE}"},
    "Streaks": {"material": "MI_FX_Slash", "burst": 34, "life": (0.22, 0.34), "wide": (12, 24), "tall": (150, 280),
                "at": f"{OUT} * (300.0 + rand(200.0)) + " + on_the_floor("25.0 + rand(55.0)"), "speed": f"{OUT} * (-900.0 - rand(300.0))",
                "along": True, "colour": f"{FIRE} * 0.8 + 0.25", "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.5 * {age}"},
    "Dust": {"material": "MI_FX_Dust", "burst": 22, "life": (0.3, 0.45), "wide": (80, 130), "tall": (70, 110),
             "at": f"{OUT} * (260.0 + rand(200.0)) + " + on_the_floor("25.0"), "speed": f"{OUT} * (-620.0 - rand(250.0))", "tilt": 180,
             "colour": DUST_COLOUR, "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.22, "life": (0.1, 0.1), "wide": (190, 190), "tall": (190, 190), "at": "float3(0, 0, 0)",
              "colour": f"({FIRE} * 0.6 + 0.4) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "0.4 + 0.6 * {age}"},
    # WHERE THEY MEET embers are thrown up and fall back.
    "Embers": {"material": "MI_FX_Ember", "burst": 26, "after": 0.22, "life": (0.4, 0.8), "wide": (4, 8), "tall": (16, 34),
               "at": f"{OUT} * rand(40.0) + " + on_the_floor("25.0"), "speed": f"{OUT} * (40.0 + rand(120.0)) + float3(0, 0, 220.0 + rand(260.0))",
               "drag": 0.6, "falls": -700, "along": True, "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: A SHOCKWAVE OF 1500 cm along the floor. Thin, since it harms nobody.
DEVICE_WAVE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (420, 420), "tall": (260, 260), "at": on_the_floor("50.0"),
              "colour": f"({FIRE} * 0.6 + 0.4) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Ring": LAYER["Ring"] | {"wide": (3000, 3000), "tall": (3000, 3000), "life": (0.6, 0.6), "at": "float3(0, 0, 1)",
                             "alpha": "0.8 * (1.0 - {age} * {age})", "grow": f"0.05 + 0.95 * {EASE}"},
    "Runs": {"material": "MI_FX_Dust", "burst": 48, "life": (0.45, 0.7), "wide": (110, 180), "tall": (60, 100),
             "at": f"{OUT} * 120.0 + " + on_the_floor("22.0"), "speed": f"{OUT} * (4600.0 + rand(500.0))", "drag": 3.4, "tilt": 180,
             "colour": DUST_COLOUR, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.4 + 0.9 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 60, "life": (0.4, 0.7), "wide": (6, 11), "tall": (50, 100), "at": f"{OUT} * 120.0 + " + on_the_floor("18.0"),
               "speed": f"{OUT} * (3600.0 + rand(1500.0)) + float3(0, 0, 140.0 + rand(200.0))", "drag": 3.2, "falls": -520, "along": True,
               "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: A BUFF THAT A DEVICE GIVES ARRIVES on the user: sparks and small flames climb the body once, and it is over.
DEVICE_GIVEN = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (230, 230), "tall": (260, 260), "at": "float3(0, 0, 0)", "follows": True,
              "colour": f"({FIRE} * 0.7 + 0.3) * 3.0", "alpha": "1.0 - 0.6 * {age}", "grow": "0.7 + 0.3 * {age}", "behind": True},
    "Ring": LAYER["Ring"] | {"wide": (210, 210), "tall": (210, 210), "life": (0.4, 0.4), "follows": True, "at": "float3(0, 0, 2)"},
    "Climbs": {"material": "MI_FX_Flame", "burst": 16, "life": (0.35, 0.6), "wide": (22, 38), "tall": (60, 110), "follows": True,
               "at": f"{OUT} * (32.0 + rand(10.0)) + float3(0, 0, -80.0 + rand(40.0))", "speed": "float3(0.0, 0.0, 170.0 + rand(130.0))", "drag": 1.2,
               "along": True, "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": "sin({age} * 3.14159)", "grow": f"0.5 + 0.5 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "burst": 34, "life": (0.5, 1.0), "wide": (4, 7), "tall": (14, 30), "follows": True,
               "at": f"{OUT} * (28.0 + rand(18.0)) + float3(0, 0, -80.0 + rand(70.0))", "speed": f"{OUT} * rand(26.0) + float3(0, 0, 150.0 + rand(200.0))",
               "drag": 1.0, "falls": -40, "along": True, "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: A SKILL HELD ROUND A GADGET as an aura, 800 cm: a thin line of embers in the floor where it ends, which is what the player has to see, and a
#: faint ring that runs out to it from the gadget every two seconds. LOW AND DARK, because it may lie there for a whole fight.
DEVICE_HOLDS = {
    "Edge": {"material": "MI_FX_Ring", "floor": True, "rate": 1.4, "wide": (1600, 1600), "tall": (1600, 1600), "life": (1.6, 1.6), "at": "float3(0, 0, 1)", "follows": True,
                             "colour": f"{FIRE} * 0.4", "alpha": "sin({age} * 3.14159)", "grow": "0.99 + 0.01 * {age}"},
    "Beat": {"material": "MI_FX_Ring", "floor": True, "rate": 0.5, "wide": (1600, 1600), "tall": (1600, 1600), "life": (0.9, 0.9), "at": "float3(0, 0, 1)", "follows": True,
                             "colour": f"{FIRE} * 0.3", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.05 + 0.95 * {EASE}"},
    "Tongues": {"material": "MI_FX_FlameDeep", "rate": 56, "life": (0.4, 0.8), "wide": (14, 34), "tall": (20, 62), "size": THICK, "follows": True,
                "at": f"{OUT} * (776.0 + rand(22.0)) + " + on_the_floor("14.0"), "speed": "float3(0.0, 0.0, 25.0 + rand(45.0))", "drag": 0.8, "tilt": 14,
                "colour": f"{FIRE} * (0.35 + rand(0.5))", "alpha": "sin({age} * 3.14159)", "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 40, "life": (0.7, 1.6), "wide": (4, 8), "tall": (10, 24), "size": THICK, "follows": True,
               "at": f"{OUT} * (770.0 + rand(30.0)) + " + on_the_floor("6.0"), "speed": f"{OUT} * (-20.0 - rand(40.0)) + float3(0, 0, 30.0 + rand(90.0))",
               "drag": 0.8, "along": True, "colour": f"{FIRE} * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 9, "life": (1.2, 2.2), "wide": (50, 90), "tall": (50, 90), "size": THICK, "follows": True,
              "at": f"{OUT} * (775.0 + rand(25.0)) + " + on_the_floor("24.0"), "speed": "float3(8.0, 4.0, 22.0 + rand(20.0))", "drag": 0.5, "tilt": 180,
              "colour": f"{ASH} * 0.8", "alpha": "0.35 * sin({age} * 3.14159)", "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
}
#: UPTHRUST'S RING of 500 cm: what bursts out with each rock, all round, in the order in which they rise (`ACataclysmGroundLook::Raise`).
#: NOT TURNED WITH THE USER: the first rock of a whole ring always stands at the world's X, so the game starts this unturned.
AROUND = f"({ALONG} * 6.28319)"
FROM_THE_MIDDLE = f"float3(cos({AROUND}), sin({AROUND}), 0.0)"
RIDGE_RING = {
    "Flash": RIDGE["Flash"] | {"at": on_the_floor("40.0")},
    "Dust": {"follows": True, "material": "MI_FX_Dust", "burst": 74, "life": (0.8, 1.4), "wide": (110, 180), "tall": (110, 170),
             "at": f"{FROM_THE_MIDDLE} * (470.0 + rand(60.0)) + " + on_the_floor("35.0"),
             "speed": f"{FROM_THE_MIDDLE} * ((rand(2.0) - 1.0) * 260.0) + float3(0, 0, 30.0 + rand(80.0))", "drag": 2.2, "tilt": 180,
             "colour": f"{DUST_COLOUR} * (0.8 + rand(0.4))", "alpha": f"0.85 * (1.0 - {{age}}) * {RISEN}", "grow": f"0.5 + 0.7 * {EASE}"},
    "Sparks": {"follows": True, "material": "MI_FX_Ember", "burst": 120, "life": (0.6, 1.2), "wide": (5, 10), "tall": (20, 44),
               "at": f"{FROM_THE_MIDDLE} * (460.0 + rand(80.0)) + " + on_the_floor("30.0"),
               "speed": f"{FROM_THE_MIDDLE} * ((rand(2.0) - 1.0) * 260.0) + float3(0, 0, 240.0 + rand(480.0))", "drag": 0.8, "falls": -850,
               "along": True, "colour": f"{FIRE} * (6.0 + rand(8.0))", "alpha": f"(1.0 - {{age}} * {{age}}) * {RISEN}",
               "grow": "1.0 - 0.7 * {age}"},
    "Crumbs": RIDGE["Crumbs"] | {"burst": 150, "at": f"{FROM_THE_MIDDLE} * (445.0 + rand(110.0)) + " + on_the_floor("60.0 + rand(210.0)"),
                                 "speed": f"{FROM_THE_MIDDLE} * ((rand(2.0) - 1.0) * 130.0) + float3(0, 0, rand(60.0))"},
    "Cloud": RIDGE["Cloud"] | {"burst": 34, "at": f"{FROM_THE_MIDDLE} * (410.0 + rand(180.0)) + " + on_the_floor("60.0"),
                               "speed": f"{FROM_THE_MIDDLE} * ((rand(2.0) - 1.0) * 60.0) + float3(20.0, 8.0, 40.0 + rand(40.0))"},
    "Tongues": {"follows": True, "material": "MI_FX_Flame", "burst": 30, "life": (0.4, 0.7), "wide": (45, 75), "tall": (90, 160),
                "at": f"{FROM_THE_MIDDLE} * (450.0 + rand(100.0)) + " + on_the_floor("30.0"), "speed": "float3(0.0, 0.0, 60.0 + rand(150.0))",
                "drag": 1.6, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": f"(1.0 - {{age}}) * {RISEN}",
                "grow": f"0.35 + 0.7 * {EASE}"},
}
#: THE AXE'S AND THE FIST'S, 2026-12-23. `FULL` is how full what the effect shows is, 0 to 1 (`User.Strength`).
FULL = "User.Strength"
#: THE AXE'S BASIC ATTACK, made for 180 cm: a short, thick arc from high on the right to low on the left, and sparks that fall to the floor.
CHOP = {
    "Body": fire_sweep(124.0, 0.87, 0.06, 0.1, (34, 62), (60, 120), f"{DIM_FIRE} * (0.3 + rand(0.45))", 20, 34.0, behind=True, lift=34.0),
    "Edge": sweep(146.0, 0.87, 0.06, 0.09, 27.0, f"{DIM_FIRE} * 0.5 + {FIRE} * 0.22", 26, lift=34.0),
    "Sparks": rising(torn(20, 146.0, 0.8, 0.07, 170.0, 230.0, material="MI_FX_Ember", life=(0.35, 0.7), wide=(5, 9), tall=(16, 36), drag=1.0,
                          falls=-980, colour=f"{FIRE} * (3.5 + rand(5.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.6 * {age}"), "20.0 + rand(120.0)"),
}
#: BUTCHER'S HEAT, on the axe and on both arms: dark red heat, higher and brighter with every kill.
BUTCHER = {
    "Catch": {"material": "MI_FX_FlameDeep", "burst": 6, "life": (0.25, 0.5), "wide": (24, 42), "tall": (54, 96), "at": f"{OUT} * 8.0",
              "speed": f"{OUT} * (40.0 + rand(50.0)) + float3(0, 0, 140.0 + rand(120.0))", "drag": 2.0, "tilt": 16,
              "colour": f"{DIM_FIRE} * (0.9 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Heat": {"material": "MI_FX_FlameDeep", "rate": 26, "life": (0.35, 0.7), "wide": (15, 30), "tall": (34, 74),
             "at": f"{OUT} * rand(9.0) + float3(0, 0, 6.0)", "speed": f"{OUT} * rand(14.0) + float3(0, 0, 50.0 + rand(70.0))", "drag": 0.9, "tilt": 14,
             "colour": f"{DIM_FIRE} * (0.55 + rand(0.5)) + {FIRE} * 0.25 * {FULL}", "alpha": f"(0.55 + 0.45 * {FULL}) * (1.0 - {{age}})",
             "grow": f"(0.75 + 0.75 * {FULL}) * (0.4 + 0.7 * {EASE})"},
    "Embers": {"material": "MI_FX_Ember", "rate": 12, "life": (0.5, 1.1), "wide": (3, 6), "tall": (9, 20), "at": f"{OUT} * rand(12.0)",
               "speed": f"{OUT} * rand(36.0) + float3(0, 0, 70.0 + rand(150.0))", "drag": 0.7, "along": True, "colour": f"{FIRE} * (3.0 + rand(6.0))",
               "alpha": f"(0.35 + 0.65 * {FULL}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    "Haze": {"material": "MI_FX_Smoke", "rate": 5, "life": (0.7, 1.2), "wide": (30, 55), "tall": (40, 70), "at": f"{OUT} * 6.0 + float3(0, 0, 25.0)",
             "speed": "float3(6.0, 4.0, 60.0 + rand(40.0))", "drag": 0.4, "tilt": 180, "colour": f"{ASH} * 0.8", "alpha": "0.3 * (1.0 - {age})",
             "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: A THROWN AXE, on Carom's and Harrower's: half as wide as Emberhurl's wheel, and faster round. The fire lies along the blade's circle.
SPUN = f"float3(sin({ROUND}), -cos({ROUND}), 0.0)"
WHIRL = {
    "Heat": {"material": "MI_FX_Glow", "rate": 10, "life": (0.16, 0.24), "wide": (150, 150), "tall": (110, 110), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{FIRE} * 0.7", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Light": {"light": 260.0, "rate": 12, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 30)", "follows": True,
              "colour": f"{FIRE} * 7.0", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Wheel": {"material": "MI_FX_Flame", "rate": 95, "life": (0.07, 0.14), "wide": (13, 25), "tall": (46, 84), "at": f"{OUT} * (30.0 + rand(12.0))",
              "speed": f"{SPUN} * (420.0 + rand(160.0))", "follows": True, "along": True, "colour": f"{FIRE} * (0.9 + rand(0.7))",
              "alpha": "1.0 - {age}", "grow": "0.8 + 0.4 * {age}"},
    "Tail": {"material": "MI_FX_Flame", "rate": 75, "life": (0.16, 0.36), "wide": (20, 42), "tall": (40, 82), "at": f"{OUT} * rand(26.0)",
             "speed": f"{OUT} * (12.0 + rand(30.0)) + float3(0, 0, 14.0 + rand(40.0))", "drag": 1.5, "tilt": 25, "colour": f"{FIRE} * (0.5 + rand(0.5))",
             "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "rate": 70, "life": (0.25, 0.55), "wide": (4, 7), "tall": (16, 36), "at": f"{OUT} * 38.0",
               "speed": f"{SPUN} * (180.0 + rand(260.0)) + float3(0, 0, 10.0 + rand(110.0))", "drag": 1.3, "falls": -650, "along": True,
               "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: AND ONE OF THIRTY, Butcher's Bill's: no light and few particles, because so many fly at once. Its tail is longer and hotter the longer a
#: rack is held that an enchantment lets go on (`FULL`, 0 for every other).
RACK = {
    "Wheel": {"material": "MI_FX_Flame", "rate": 36, "life": (0.08, 0.15), "wide": (15, 27), "tall": (48, 84), "at": f"{OUT} * (28.0 + rand(12.0))",
              "speed": f"{SPUN} * (400.0 + rand(160.0))", "follows": True, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.5) + 1.2 * {FULL})",
              "alpha": "1.0 - {age}", "grow": "0.8 + 0.4 * {age}"},
    "Tail": {"material": "MI_FX_Flame", "rate": 44, "life": (0.14, 0.42), "wide": (18, 36), "tall": (36, 74), "at": f"{OUT} * rand(20.0)",
             "speed": f"{OUT} * rand(24.0) + float3(0, 0, 14.0 + rand(30.0))", "drag": 1.5, "tilt": 25, "colour": f"{FIRE} * (0.45 + rand(0.4) + 0.7 * {FULL})",
             "alpha": f"saturate(1.0 - {{age}} * (1.7 - 0.7 * {FULL}))", "grow": f"(1.0 + 0.7 * {FULL}) * (1.0 - 0.45 * {{age}})", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "rate": 16, "life": (0.2, 0.5), "wide": (4, 7), "tall": (16, 34), "at": f"{OUT} * 34.0",
               "speed": f"{SPUN} * (180.0 + rand(240.0)) + float3(0, 0, 10.0 + rand(90.0))", "drag": 1.3, "falls": -650, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: WHERE A THROWN AXE STRIKES, away from the side it came from. Brighter with every enemy it has glanced from.
CHEST_AT = "float3(-16.0, 0.0, 26.0)"
BITE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.05, 0.05), "wide": (62, 62), "tall": (62, 62), "at": CHEST_AT, "follows": True,
              "colour": f"({FIRE} * 0.75 + 0.25) * (3.0 + 5.0 * {FULL})", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": LAYER["Light"] | {"light": 240.0, "life": (0.3, 0.3), "at": CHEST_AT, "follows": True, "colour": f"{FIRE} * (4.0 + 14.0 * {FULL})"},
    "Spurt": {"material": "MI_FX_Flame", "burst": 9, "life": (0.2, 0.45), "wide": (26, 48), "tall": (56, 104), "at": CHEST_AT,
              "speed": f"{CONE} * (150.0 + rand(230.0))", "follows": True, "drag": 3.4, "along": True, "colour": f"{FIRE} * (0.6 + rand(0.4) + 0.7 * {FULL})",
              "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 26, "life": (0.25, 0.6), "wide": (5, 9), "tall": (22, 48), "at": CHEST_AT,
               "speed": f"{CONE} * (120.0 + rand(420.0)) + {OUT} * rand(120.0) + float3(0, 0, rand(170.0))", "follows": True, "drag": 1.6, "falls": -800,
               "along": True, "colour": f"{FIRE} * (4.0 + rand(5.0) + 6.0 * {FULL})", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: EMBERHAUL'S CORD, made for 1000 cm along X: it runs out after the axe, stands taut, and is eaten up from the user's end as the body is
#: dragged along it, which takes 0.3 seconds.
HAULED = 0.3
CORD_SEEN = (f"(Particles.Age < {ALONG} * 0.05 ? 0.0 : 1.0) * (Particles.Age > {ALONG} * {HAULED} + 0.02 ? 0.0 : 1.0)")
CORD_COOLS = f"{CORD_SEEN} * (1.0 - 0.3 * {{age}})"
CORD = {
    "Cord": {"material": "MI_FX_Slash", "burst": 46, "life": (0.34, 0.34), "wide": (12, 12), "tall": (64, 64), "at": f"float3({ALONG} * 1000.0, 0.0, 12.0)",
             "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2(1.0, {S})", "colour": f"{FIRE} * 2.4 + 0.25",
             "alpha": CORD_COOLS, "grow": "1.0 - 0.1 * {age}"},
    "Heat": {"material": "MI_FX_Slash", "burst": 40, "life": (0.34, 0.34), "wide": (34, 46), "tall": (80, 80), "at": f"float3({ALONG} * 1000.0, 0.0, 12.0)",
             "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2(1.0, {S})", "colour": f"{DIM_FIRE} * 0.9",
             "alpha": CORD_COOLS, "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Licks": {"material": "MI_FX_Flame", "burst": 44, "life": (0.34, 0.34), "wide": (12, 22), "tall": (26, 50), "at": f"float3({ALONG} * 1000.0, 0.0, 20.0)",
              "speed": "float3(60.0, (rand(2.0) - 1.0) * 14.0, 50.0 + rand(50.0))", "follows": True, "tilt": 14, "size": "1.0",
              "colour": f"{FIRE} * (0.7 + rand(0.5))", "alpha": CORD_COOLS, "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "burst": 60, "life": (0.4, 0.9), "wide": (3, 6), "tall": (10, 22), "at": f"float3({ALONG} * 1000.0, 0.0, 10.0)",
               "speed": "float3(rand(60.0), (rand(2.0) - 1.0) * 70.0, 10.0 + rand(60.0))", "drag": 1.0, "falls": -420, "follows": True, "along": True,
               "size": "1.0", "colour": f"{FIRE} * (4.0 + rand(6.0))",
               "alpha": f"(Particles.Age < {ALONG} * 0.05 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
}
#: UNDER FEET THAT ARE DRAGGED OVER THE FLOOR: sparks, small flames and dust, left behind where they passed.
SKID = {
    "Sparks": {"material": "MI_FX_Ember", "rate": 130, "life": (0.25, 0.6), "wide": (4, 8), "tall": (16, 38), "at": f"{OUT} * rand(24.0) + " + on_the_floor("6.0"),
               "speed": f"{OUT} * (50.0 + rand(170.0)) + float3(0, 0, 60.0 + rand(200.0))", "drag": 1.2, "falls": -800, "along": True,
               "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Flames": {"material": "MI_FX_Flame", "rate": 80, "life": (0.3, 0.6), "wide": (22, 42), "tall": (36, 76), "at": f"{OUT} * rand(26.0) + " + on_the_floor("14.0"),
               "speed": f"{OUT} * rand(26.0) + float3(0, 0, 20.0 + rand(50.0))", "drag": 1.4, "tilt": 16, "colour": f"{FIRE} * (0.55 + rand(0.5))",
               "alpha": "1.0 - {age}", "grow": f"0.45 + 0.6 * {EASE}"},
    "Dust": {"material": "MI_FX_Dust", "rate": 46, "life": (0.45, 0.9), "wide": (50, 90), "tall": (40, 70), "at": f"{OUT} * 20.0 + " + on_the_floor("14.0"),
             "speed": f"{OUT} * (40.0 + rand(60.0)) + float3(0, 0, 10.0 + rand(24.0))", "drag": 2.0, "tilt": 180, "colour": f"{DUST_COLOUR} * 0.8",
             "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: ON AN AXE THAT STAYS IN AN ENEMY: small, because the axe itself is what is seen.
LODGED = {
    "Heart": {"material": "MI_FX_Glow", "rate": 6, "life": (0.35, 0.55), "wide": (44, 60), "tall": (44, 60), "at": "float3(0, 0, 0)", "follows": True,
              "colour": f"({FIRE} * 0.9 + 0.1) * 1.6", "alpha": "sin({age} * 3.14159)", "grow": "0.85 + 0.25 * {age}"},
    "Licks": {"material": "MI_FX_Flame", "rate": 18, "life": (0.25, 0.5), "wide": (12, 24), "tall": (30, 60), "at": f"{OUT} * rand(12.0) + float3(0, 0, 6.0)",
              "speed": f"{OUT} * rand(12.0) + float3(0, 0, 50.0 + rand(60.0))", "drag": 1.0, "tilt": 14, "colour": f"{FIRE} * (0.7 + rand(0.5))",
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Drops": {"material": "MI_FX_Ember", "rate": 12, "life": (0.4, 0.8), "wide": (4, 7), "tall": (10, 20), "at": f"{OUT} * rand(14.0)",
              "speed": f"{OUT} * rand(50.0) + float3(0, 0, 20.0 + rand(80.0))", "falls": -520, "along": True, "colour": f"{FIRE} * (4.0 + rand(6.0))",
              "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 4, "life": (0.6, 1.1), "wide": (28, 48), "tall": (34, 60), "at": f"{OUT} * 6.0 + float3(0, 0, 26.0)",
              "speed": "float3(6.0, 4.0, 60.0 + rand(30.0))", "tilt": 180, "colour": f"{ASH} * 0.9", "alpha": "0.4 * (1.0 - {age})",
              "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: THE BURNING CUT A KILL DROPS for the user to walk over, made for a radius of 100 cm: a gash in the floor that glows and flickers.
KILL_CUT = {
    "Char": {"material": "MI_FX_Scorch", "rate": 1.5, "life": (1.4, 1.4), "wide": (62, 70), "tall": (190, 200), "at": "float3(0, 0, 1)", "floor": True,
             "colour": f"{FIRE} * 0.7", "alpha": "sin({age} * 3.14159)", "grow": "0.96 + 0.04 * {age}", "behind": True},
    "Gash": {"material": "MI_FX_Slash", "rate": 6, "life": (0.5, 0.7), "wide": (13, 21), "tall": (150, 180), "at": "float3(0, 0, 2)", "floor": True,
             "colour": f"{FIRE} * 1.8 + 0.1", "alpha": "sin({age} * 3.14159)", "grow": "0.94 + 0.08 * {age}"},
    "Licks": {"material": "MI_FX_Flame", "rate": 22, "life": (0.3, 0.65), "wide": (13, 26), "tall": (28, 62), "at": f"float3(({ALONG} - 0.5) * 130.0, 0.0, 0.0) + "
              + on_the_floor("12.0"), "speed": "float3(0.0, 0.0, 26.0 + rand(46.0))", "tilt": 12, "colour": f"{FIRE} * (0.6 + rand(0.5))",
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 14, "life": (0.6, 1.2), "wide": (4, 7), "tall": (10, 22), "at": f"float3(({ALONG} - 0.5) * 140.0, 0.0, 0.0) + "
               + on_the_floor("6.0"), "speed": f"{OUT} * rand(20.0) + float3(0, 0, 60.0 + rand(130.0))", "drag": 0.6, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: THE FIST'S BASIC ATTACK: no arc, and nothing that stays. A small, hard flash at the knuckles, on the side the blow came from.
KNUCKLES = "float3(-24.0, 0.0, 34.0)"
KNUCKLE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.05, 0.05), "wide": (56, 56), "tall": (56, 56), "at": KNUCKLES, "follows": True,
              "colour": f"({FIRE} * 0.7 + 0.3) * 6.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Rays": {"material": "MI_FX_Ember", "burst": 11, "life": (0.07, 0.15), "wide": (7, 13), "tall": (34, 78), "at": KNUCKLES, "follows": True, "along": True,
             "speed": f"float3(0.12, cos({ROUND}), sin({ROUND})) * (240.0 + rand(260.0))", "drag": 4.0, "colour": f"({FIRE} * 0.75 + 0.25) * 8.0",
             "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 9, "life": (0.2, 0.42), "wide": (4, 7), "tall": (16, 34), "at": KNUCKLES, "follows": True, "along": True,
               "speed": f"{CONE} * (90.0 + rand(260.0)) + float3(0, 0, 30.0 + rand(120.0))", "drag": 1.6, "falls": -800,
               "colour": f"{FIRE} * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: MARTYR'S EMBER: a coal in the chest, dull while the store is empty, and hot with fire licking out round the ribs when it is full.
COAL = {
    "Coal": {"material": "MI_FX_Glow", "rate": 9, "life": (0.3, 0.45), "wide": (24, 32), "tall": (26, 36), "at": "float3(21, 0, 34)", "follows": True,
             "colour": f"({FIRE} * 0.9 + 0.1 * {FULL}) * (0.9 + 5.0 * {FULL})", "alpha": "sin({age} * 3.14159)", "grow": f"0.85 + 0.35 * {FULL} + 0.1 * {{age}}"},
    "Heat": {"material": "MI_FX_Glow", "rate": 5, "life": (0.5, 0.8), "wide": (120, 150), "tall": (130, 160), "at": "float3(4, 0, 34)", "follows": True,
             "colour": f"{DIM_FIRE} * (0.15 + 1.1 * {FULL})", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.15 * {age}", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 22, "life": (0.3, 0.6), "wide": (14, 26), "tall": (32, 66), "at": f"{OUT} * 21.0 + float3(0, 0, 22.0 + rand(22.0))",
              "speed": f"{OUT} * (12.0 + rand(22.0)) + float3(0, 0, 60.0 + rand(60.0))", "drag": 1.0, "tilt": 14, "colour": f"{FIRE} * (0.5 + rand(0.5))",
              "alpha": f"{FULL} * (1.0 - {{age}})", "grow": f"(0.5 + 0.7 * {FULL}) * (0.4 + 0.7 * {EASE})"},
    "Embers": {"material": "MI_FX_Ember", "rate": 14, "life": (0.5, 1.1), "wide": (3, 6), "tall": (9, 20), "at": f"{OUT} * 20.0 + float3(0, 0, 34.0)",
               "speed": f"{OUT} * (20.0 + rand(40.0)) + float3(0, 0, 50.0 + rand(120.0))", "drag": 0.8, "along": True, "colour": f"{FIRE} * (3.0 + rand(6.0))",
               "alpha": f"(0.3 + 0.7 * {FULL}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
}
#: SEARING HOOK, made for 250 cm: the fist draws half a circle of fire from the right to the left, thicker and hotter the more health is missing.
HOOK = {
    "Light": LAYER["Light"] | {"light": 380.0, "life": (0.4, 0.4), "at": "float3(150, 0, 30)", "follows": True, "colour": f"{FIRE} * (12.0 + 10.0 * {FULL})"},
    "Body": fire_sweep(172.0, 1.4, 0.1, 0.24, (44, 84), (90, 170), f"{DIM_FIRE} * (0.5 + 0.4 * {FULL})", 34, 60.0, behind=True)
    | {"grow": f"(0.8 + 0.6 * {FULL}) * (1.0 - 0.3 * {{age}})"},
    "Heat": fire_sweep(196.0, 1.4, 0.1, 0.18, (30, 54), (80, 150), f"{FIRE} * (0.8 + 0.5 * {FULL})", 36, 26.0)
    | {"grow": f"(0.8 + 0.6 * {FULL}) * (1.0 - 0.3 * {{age}})"},
    "Edge": sweep(206.0, 1.4, 0.1, 0.12, 20.0, f"{FIRE} * 1.3 + 0.2", 38),
    "Drops": rising(torn(26, 204.0, 1.35, 0.1, 260.0, 300.0, material="MI_FX_Ember", life=(0.3, 0.7), wide=(6, 12), tall=(22, 50), drag=1.0, falls=-850,
                         colour=f"{FIRE} * (5.0 + rand(7.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.6 * {age}"), "40.0 + rand(200.0)"),
    "Smoke": rising(torn(8, 180.0, 1.3, 0.1, 40.0, 70.0, material="MI_FX_Smoke", after=0.08, life=(0.45, 0.9), wide=(80, 130), tall=(80, 130),
                         colour=f"{ASH} * 0.9", alpha="0.45 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "30.0 + rand(30.0)"),
}
#: THE BURNT STRIP ROUND A CIRCLE OF 400 cm IS NO EFFECT but one flat model (`tools/generate_burnt_ring.py`, `CataclysmBurntRing.cpp`), and its own material
#: lets it glow in places: a stretch of the cracks lights up, and after about four seconds it dies there and another begins. HERE is what stands on those
#: places: two to four flames, and a smoke that is lit from below where it leaves them. Darker than the stone it could not be seen (2026-12-25).
UNDER_GLOW = f"({FIRE} * 0.05 + float3(0.035, 0.02, 0.014))"
THIN_GREY = "float3(0.078, 0.073, 0.068)"


def on_a_glow(rate: float, glows: float, burning: int, apart: float, beside: float) -> str:
    """Where a particle of an emitter of so many a second stands: on one of the youngest `burning` glows by turns, and on each on one of three spots."""
    glow = f"floor(({NUMBER} + 1.0) * {glows / rate:.6f}) - 1.0 - fmod({NUMBER}, {float(burning)})"
    spot = f"(fmod(floor({NUMBER} / {float(burning)}), 3.0) - 1.0) * {apart} + rand({beside}) - {beside / 2.0}"
    return burnt_places.at_in_hlsl(glow, spot) + " + "


def low_smoke(rate: float, glows: float, burning: int, larger: float) -> dict:
    """The lowest 20 to 30 cm of it, in the dull red-brown of the light under it."""
    return {"material": "MI_FX_Dust", "rate": rate, "life": (0.6, 0.9), "wide": (30 * larger, 44 * larger), "tall": (26 * larger, 36 * larger),
            "at": on_a_glow(rate, glows, burning, 14.0, 10.0) + on_the_floor("15.0"), "speed": "float3(2.0, 1.0, 9.0 + rand(8.0))", "tilt": 180, "size": THICK, "follows": True,
            "colour": UNDER_GLOW, "alpha": "0.55 * sin({age} * 3.14159)", "grow": f"0.6 + 0.6 * {EASE}", "behind": True}


def thin_smoke(rate: float, glows: float, burning: int, larger: float) -> dict:
    """Above that thin and grey, a little lighter than the floor, and gone at the height of a hip."""
    return {"material": "MI_FX_Dust", "rate": rate, "life": (0.9, 1.3), "wide": (40 * larger, 62 * larger), "tall": (50 * larger, 80 * larger),
            "at": on_a_glow(rate, glows, burning, 12.0, 8.0) + on_the_floor("34.0"), "speed": "float3(5.0, 3.0, 34.0 + rand(16.0))", "tilt": 180, "drag": 0.5, "size": THICK, "follows": True,
            "colour": THIN_GREY, "alpha": "0.42 * sin(pow({age}, 0.7) * 3.14159)", "grow": f"0.5 + 0.8 * {EASE}", "behind": True}


#: LIVING PYRE, made for a radius of 400 cm: flames out of the whole body, tongues that run from it to the edge of the circle, and there a ring
#: of burnt ground with dark flames up to the knee. All of it rises with every hit taken. THE FLOOR BETWEEN STAYS SEEN, so that enemies and their warnings are.
HIGHER = f"(0.75 + 0.95 * {FULL})"
#: HOW A SMALL FLAME GOES: whole for half its time, because only about half the height of its picture shows and less of a fading one.
BURNS_AWAY = "1.0 - pow({age}, 2.5)"
#: SEVEN PLACES GLOW AT A TIME where Conflagration has five, with flames up to the knee on the six youngest.
PYRE_GLOWS, PYRE_BURNING = burnt_places.LIVING_PYRE
PYRE_FLAMES, PYRE_SMOKES = 32, 12
PYRE = {
    "Catch": {"material": "MI_FX_Flame", "burst": 26, "life": (0.35, 0.7), "wide": (50, 90), "tall": (100, 190), "at": f"{OUT} * 24.0 + " + on_the_floor("26.0 + rand(90.0)"),
              "speed": f"{OUT} * (120.0 + rand(320.0)) + float3(0, 0, 120.0 + rand(160.0))", "drag": 3.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.5))",
              "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Body": {"material": "MI_FX_Flame", "rate": 60, "life": (0.3, 0.6), "wide": (26, 50), "tall": (56, 110), "size": THICK, "follows": True,
             "at": f"{OUT} * (16.0 + rand(14.0)) + " + on_the_floor("18.0 + rand(135.0)"), "speed": f"{OUT} * rand(26.0) + float3(0, 0, 70.0 + rand(90.0))",
             "drag": 1.0, "tilt": 14, "colour": f"{FIRE} * (0.55 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"{HIGHER} * (0.4 + 0.7 * {EASE})"},
    "Tongues": {"material": "MI_FX_FlameDeep", "rate": 46, "life": (0.45, 0.8), "wide": (30, 58), "tall": (80, 150), "size": THICK, "follows": True, "along": True,
                "at": f"{OUT} * 60.0 + " + on_the_floor("24.0"), "speed": f"{OUT} * (520.0 + rand(260.0)) + float3(0, 0, 10.0 + rand(30.0))", "drag": 1.9,
                "colour": f"{FIRE} * (0.35 + rand(0.45))", "alpha": "sin({age} * 3.14159)", "grow": f"{HIGHER} * (0.5 + 0.6 * {EASE})"},
    "RimFlames": {"material": "MI_FX_FlameLow", "rate": PYRE_FLAMES, "life": (0.5, 0.75), "wide": (30, 50), "tall": (44, 100), "at": on_a_glow(PYRE_FLAMES, PYRE_GLOWS, PYRE_BURNING, 24.0, 14.0) + on_the_floor("24.0"),
                  "speed": "float3(0.0, 0.0, 8.0 + rand(14.0))", "tilt": 14, "size": THICK, "follows": True, "colour": f"{DIM_FIRE} * (0.7 + rand(0.4)) + {FIRE} * 0.25", "alpha": BURNS_AWAY,
                  "grow": f"(0.75 + 0.35 * {FULL}) * (0.7 + 0.4 * {EASE})"},
    "RimUnder": low_smoke(PYRE_SMOKES, PYRE_GLOWS, PYRE_BURNING, 1.3),
    "RimSmoke": thin_smoke(PYRE_SMOKES, PYRE_GLOWS, PYRE_BURNING, 1.3),
    "Embers": {"material": "MI_FX_Ember", "rate": 60, "life": (0.6, 1.4), "wide": (4, 8), "tall": (12, 28), "size": THICK, "follows": True, "along": True,
               "at": f"{OUT} * (30.0 + 350.0 * rand(1.0)) + " + on_the_floor("20.0"), "speed": f"{OUT} * rand(40.0) + float3(0, 0, 80.0 + rand(190.0))",
               "drag": 0.7, "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 7, "life": (0.9, 1.6), "wide": (60, 110), "tall": (60, 110), "size": THICK, "at": f"{OUT} * 20.0 + float3(0, 0, 100.0)",
              "speed": "float3(10.0, 6.0, 90.0 + rand(50.0))", "drag": 0.4, "tilt": 180, "colour": f"{ASH} * 0.9", "alpha": "0.4 * (1.0 - {age})",
              "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    "Light": {"light": 440.0, "rate": 7, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 30)", "follows": True,
              "colour": f"{FIRE} * (5.0 + 6.0 * {FULL})", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: CINDER RUSH: a wedge of fire before the shoulder, made for a body and for a half width of 90 cm. Its point is ahead, along X.
SIDE = f"(1.0 - 4.0 * frac({NUMBER} * 0.5))"
WEDGE_AT = f"float3(112.0 - {ALONG} * 130.0, {SIDE} * (6.0 + {ALONG} * 78.0), 0.0) + "
WEDGE = {
    "Nose": {"material": "MI_FX_Glow", "rate": 12, "life": (0.12, 0.2), "wide": (110, 140), "tall": (100, 130), "at": "float3(98, 0, -14)", "follows": True,
             "colour": f"({FIRE} * 0.9 + 0.1) * 1.8", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}"},
    "Blade": {"material": "MI_FX_Slash", "rate": 60, "life": (0.1, 0.18), "wide": (16, 26), "tall": (70, 110), "at": WEDGE_AT + on_the_floor("52.0 + rand(46.0)"),
              "speed": f"float3(-420.0, {SIDE} * 250.0, 0.0)", "follows": True, "along": True, "colour": f"{FIRE} * 1.6 + 0.15", "alpha": "1.0 - {age}",
              "grow": "1.0 - 0.3 * {age}"},
    "Flames": {"material": "MI_FX_Flame", "rate": 170, "life": (0.16, 0.36), "wide": (34, 66), "tall": (80, 150), "at": WEDGE_AT + on_the_floor("22.0 + rand(70.0)"),
               "speed": f"float3(-280.0 - rand(200.0), {SIDE} * (150.0 + rand(130.0)), 20.0 + rand(60.0))", "follows": True, "along": True, "drag": 1.5,
               "colour": f"{FIRE} * (0.7 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.45 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 110, "life": (0.25, 0.6), "wide": (5, 9), "tall": (22, 48), "at": WEDGE_AT + on_the_floor("16.0 + rand(50.0)"),
               "speed": f"float3(-120.0 - rand(260.0), {SIDE} * (160.0 + rand(340.0)), 40.0 + rand(200.0))", "follows": True, "along": True, "drag": 1.2,
               "falls": -700, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Dust": {"material": "MI_FX_Dust", "rate": 40, "life": (0.5, 1.0), "wide": (70, 120), "tall": (60, 100), "at": f"{OUT} * 44.0 + " + on_the_floor("22.0"),
             "speed": f"{OUT} * (60.0 + rand(70.0)) + float3(0, 0, 14.0 + rand(30.0))", "drag": 1.8, "tilt": 180, "colour": f"{DUST_COLOUR} * 0.8",
             "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    "Light": {"light": 360.0, "rate": 10, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(70, 0, 0)", "follows": True, "colour": f"{FIRE} * 8.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: BLOOD PYRE. A gout of dark blood that burns at its edges, as it flies; what splashes where it lands, made for 300 cm; and the tall fire that
#: stands there, made for 200 cm as every burning ground is.
BLOOD_DARK = f"{FIRE} * {FIRE} * float3(0.16, 0.012, 0.01)"
BLOOD = {
    "Gout": {"material": "MI_FX_Smoke", "rate": 90, "life": (0.12, 0.26), "wide": (34, 60), "tall": (34, 60), "at": f"{OUT} * rand(12.0)", "tilt": 180,
             "speed": f"{OUT} * rand(24.0)", "colour": f"{BLOOD_DARK} * (0.6 + rand(1.2))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.55 * {age}"},
    # A DROP IS NO STONE: `MI_FX_Chunk` shows one of sixteen broken stones since 2026-12-30, so drops wear War's dull wet drop. It shows 0.6 of the colour
    # it is told where the chip's dark picture showed about half, so the colour is told a little darker and is seen as it was.
    "Drops": {"material": "MI_War_Drop", "rate": 60, "life": (0.3, 0.7), "wide": (6, 14), "tall": (10, 24), "at": f"{OUT} * rand(16.0)", "tilt": 180, "spin": 300,
              "speed": f"{OUT} * (30.0 + rand(90.0)) + float3(0, 0, rand(80.0))", "drag": 0.6, "falls": -800, "colour": f"{BLOOD_DARK} * 1.2",
              "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Fire": {"material": "MI_FX_FlameDeep", "rate": 60, "life": (0.16, 0.36), "wide": (22, 42), "tall": (46, 92), "at": f"{OUT} * (8.0 + rand(14.0))",
             "speed": f"{OUT} * rand(30.0) + float3(0, 0, 30.0 + rand(60.0))", "drag": 1.4, "tilt": 25, "colour": f"{FIRE} * (0.6 + rand(0.5))",
             "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    "Embers": {"material": "MI_FX_Ember", "rate": 40, "life": (0.3, 0.7), "wide": (4, 7), "tall": (12, 28), "at": f"{OUT} * 14.0",
               "speed": f"{OUT} * (30.0 + rand(100.0)) + float3(0, 0, rand(90.0))", "drag": 1.0, "falls": -500, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 240.0, "rate": 12, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 20)", "follows": True, "colour": f"{FIRE} * 6.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
SPLASH = {
    "Scorch": LAYER["Scorch"] | {"wide": (560, 560), "tall": (560, 560), "colour": f"{FIRE} * 0.6"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.09, 0.09), "wide": (130, 130), "tall": (90, 90), "at": on_the_floor("40.0"),
              "colour": f"({FIRE} * 0.8 + 0.2) * 4.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": LAYER["Light"] | {"light": 440.0, "life": (0.6, 0.6), "at": "float3(0, 0, 20)", "colour": f"{FIRE} * 12.0"},
    "Sheet": {"material": "MI_FX_Smoke", "burst": 26, "life": (0.25, 0.5), "wide": (70, 120), "tall": (70, 130), "at": f"{OUT} * 30.0 + " + on_the_floor("22.0"),
              "speed": f"{OUT} * (420.0 + rand(340.0)) + float3(0, 0, 60.0 + rand(150.0))", "drag": 3.0, "falls": -500, "along": True,
              "colour": f"{BLOOD_DARK} * (0.7 + rand(1.2))", "alpha": "1.0 - {age} * {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Drops": {"material": "MI_War_Drop", "burst": 60, "life": (0.4, 0.85), "wide": (7, 18), "tall": (14, 38), "at": f"{OUT} * 30.0 + " + on_the_floor("20.0"),
              "speed": f"{OUT} * (120.0 + rand(460.0)) + float3(0, 0, 180.0 + rand(360.0))", "drag": 0.5, "falls": -1000, "tilt": 180, "spin": 400,
              "colour": f"{BLOOD_DARK} * 1.2", "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 40, "after": 0.05, "life": (0.4, 0.85), "wide": (54, 96), "tall": (100, 190), "at": f"{OUT} * (40.0 + rand(190.0)) + "
             + on_the_floor("26.0"), "speed": f"{OUT} * (50.0 + rand(120.0)) + float3(0, 0, 60.0 + rand(150.0))", "drag": 2.0, "along": True,
             "colour": f"{FIRE} * (0.6 + rand(0.6))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": LAYER["Sparks"] | {"burst": 50, "at": f"{OUT} * 40.0 + " + on_the_floor("24.0"),
                                 "speed": f"{OUT} * (140.0 + rand(460.0)) + float3(0, 0, 120.0 + rand(380.0))"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 14, "after": 0.12, "life": (0.7, 1.4), "wide": (110, 180), "tall": (110, 180), "at": f"{OUT} * (60.0 + rand(130.0)) + "
              + on_the_floor("50.0"), "speed": f"{OUT} * 50.0 + float3(0, 0, 60.0 + rand(60.0))", "drag": 0.8, "tilt": 180, "colour": f"{ASH} * 0.9",
              "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
TALL_FIRE = {
    "Column": {"material": "MI_FX_Flame", "rate": 46, "life": (0.55, 1.05), "wide": (60, 110), "tall": (130, 250), "at": f"{OUT} * (55.0 * sqrt(rand(1.0))) + float3(0, 0, 40.0)",
               "speed": f"{OUT} * rand(16.0) + float3(0, 0, 150.0 + rand(170.0))", "drag": 0.8, "along": True, "colour": f"{FIRE} * (0.45 + rand(0.5))",
               "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": "1.05 - 0.6 * {age}"},
    "Skirt": {"material": "MI_FX_Flame", "rate": 80, "life": (0.4, 0.85), "wide": (26, 54), "tall": (50, 112), "size": THICK,
              "at": f"{OUT} * (60.0 + 128.0 * sqrt(rand(1.0))) + float3(0, 0, 18.0)", "speed": f"{OUT} * (-12.0 - rand(24.0)) + float3(0, 0, 26.0 + rand(50.0))",
              "tilt": 12, "colour": f"{FIRE} * (0.45 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Blood": {"material": "MI_FX_Smoke", "rate": 14, "life": (0.5, 0.9), "wide": (50, 90), "tall": (40, 70), "size": THICK, "at": f"{OUT} * (120.0 * sqrt(rand(1.0))) + float3(0, 0, 12.0)",
              "speed": "float3(0.0, 0.0, 20.0 + rand(40.0))", "tilt": 180, "colour": f"{BLOOD_DARK} * (0.6 + rand(1.0))", "alpha": "sin({age} * 3.14159)",
              "grow": "0.7 + 0.4 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 46, "life": (0.8, 1.7), "wide": (4, 8), "tall": (12, 28), "size": THICK, "at": f"{OUT} * (110.0 * sqrt(rand(1.0))) + float3(0, 0, 50.0)",
               "speed": f"{OUT} * rand(50.0) + float3(0, 0, 160.0 + rand(260.0))", "drag": 0.5, "along": True, "colour": f"{FIRE} * (4.0 + rand(7.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 7, "life": (1.1, 2.0), "wide": (90, 150), "tall": (90, 150), "at": f"{OUT} * rand(40.0) + float3(0, 0, 210.0)",
              "speed": "float3(14.0, 8.0, 110.0 + rand(60.0))", "drag": 0.3, "tilt": 180, "colour": f"{ASH} * 0.8", "alpha": "0.4 * min(1.0, {age} * 5.0) * (1.0 - {age})",
              "grow": f"0.6 + 0.8 * {EASE}", "behind": True},
    "Light": {"light": 420.0, "rate": 7, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 120)", "colour": f"{FIRE} * 7.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: FOUR FOR ENCHANTMENTS. A body that leaps much further than its skill does trails fire through the air. A burning line on the floor where a skill carries its user a step, made for 400 cm along X; a low fire round the feet of
#: one who holds a buff as an aura; and flames that stream off a body for the one second in which each of its hits counts for more.
COMET = {
    "Heart": {"follows": True, "material": "MI_FX_Glow", "rate": 9, "life": (0.22, 0.32), "wide": (230, 280), "tall": (230, 280), "at": "float3(0, 0, 0)",
              "colour": f"{FIRE} * 0.8", "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Coat": {"follows": True, "material": "MI_FX_Flame", "rate": 40, "life": (0.18, 0.34), "wide": (30, 56), "tall": (70, 130),
             "at": f"{OUT} * (14.0 + rand(18.0)) + float3(0, 0, -70.0 + rand(120.0))", "speed": f"{OUT} * rand(50.0) + float3(0, 0, 60.0 + rand(100.0))", "drag": 1.4,
             "tilt": 20, "colour": f"{FIRE} * (0.6 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.45 + 0.6 * {EASE}"},
    # WHAT STAYS WHERE IT WAS MADE draws the way through the air, and so the first of it is still seen as the hammer comes down.
    "Wake": {"material": "MI_FX_FlameDeep", "rate": 130, "life": (0.4, 0.85), "wide": (40, 80), "tall": (80, 150), "at": f"{OUT} * rand(26.0) + float3(0, 0, -55.0 + rand(90.0))",
             "speed": f"{OUT} * rand(40.0) + float3(0, 0, 10.0 + rand(40.0))", "drag": 1.0, "tilt": 30, "colour": f"{FIRE} * (0.5 + rand(0.5))",
             "alpha": "1.0 - {age}", "grow": f"1.0 - 0.5 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 120, "life": (0.5, 1.2), "wide": (5, 9), "tall": (14, 34), "at": f"{OUT} * rand(34.0) + float3(0, 0, -60.0 + rand(100.0))",
               "speed": f"{OUT} * (20.0 + rand(110.0)) + float3(0, 0, rand(60.0) - 20.0)", "drag": 1.0, "falls": -420, "along": True,
               "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 34, "life": (0.6, 1.2), "wide": (60, 110), "tall": (60, 110), "at": f"{OUT} * rand(26.0) + float3(0, 0, -30.0 + rand(60.0))",
              "speed": f"{OUT} * rand(30.0) + float3(0, 0, 20.0 + rand(30.0))", "drag": 0.8, "tilt": 180, "colour": f"{ASH} * 0.9", "alpha": "0.5 * (1.0 - {age})",
              "grow": f"0.6 + 0.8 * {EASE}", "behind": True},
}
STREAK = {
    "Scorch": {"material": "MI_FX_Scorch", "burst": 2, "life": (1.0, 1.3), "wide": (44, 60), "tall": (450, 460), "at": "float3(200, 0, 1)", "follows": True, "floor": True,
               "size": f"float2({THICK}, {S})", "colour": FIRE, "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Head": {"material": "MI_FX_Slash", "burst": 2, "life": (0.26, 0.34), "wide": (26, 44), "tall": (430, 430), "at": "float3(200, 0, 0) + " + on_the_floor("26.0"),
             "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.3", "alpha": HEAD,
             "grow": "1.0 - 0.3 * {age}"},
    "Flames": {"material": "MI_FX_Flame", "burst": 40, "life": (0.35, 0.8), "wide": (24, 50), "tall": (46, 104), "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 16.0 * {BESIDE}, 0.0) + "
               + on_the_floor("18.0"), "speed": "float3(60.0 + rand(60.0), (rand(2.0) - 1.0) * 24.0, 20.0 + rand(60.0))", "drag": 1.8, "follows": True, "tilt": 14,
               "size": THICK, "colour": f"{FIRE} * (0.6 + rand(0.5))", "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 46, "life": (0.3, 0.75), "wide": (4, 8), "tall": (18, 40), "at": f"float3({ALONG} * 400.0, 0.0, 0.0) + " + on_the_floor("10.0"),
               "speed": f"float3(120.0 + rand(200.0), {SIDE} * (40.0 + rand(200.0)), 60.0 + rand(200.0))", "drag": 1.4, "falls": -650, "follows": True, "along": True,
               "size": THICK, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
HELD_FIRE = {
    "Ring": {"material": "MI_FX_FlameDeep", "rate": 44, "life": (0.45, 0.85), "wide": (18, 36), "tall": (30, 70), "follows": True, "at": f"{OUT} * (66.0 + rand(12.0)) + "
             + on_the_floor("14.0"), "speed": f"{SPUN} * 60.0 + float3(0, 0, 22.0 + rand(40.0))", "drag": 0.6, "tilt": 12, "colour": f"{FIRE} * (0.4 + rand(0.45))",
             "alpha": "sin({age} * 3.14159)", "grow": f"0.45 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 16, "life": (0.7, 1.4), "wide": (4, 7), "tall": (10, 22), "follows": True, "along": True, "at": f"{OUT} * 68.0 + "
               + on_the_floor("10.0"), "speed": f"{SPUN} * 70.0 + float3(0, 0, 50.0 + rand(100.0))", "drag": 0.6, "colour": f"{FIRE} * (3.0 + rand(6.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Char": {"material": "MI_FX_Scorch", "rate": 1.4, "life": (1.5, 1.5), "wide": (190, 190), "tall": (190, 190), "at": "float3(0, 0, 1)", "floor": True, "follows": True,
             "colour": f"{FIRE} * 0.35", "alpha": "0.7 * sin({age} * 3.14159)", "grow": "0.97 + 0.03 * {age}", "behind": True},
}


def streaming(after: float, name: str, strong: float) -> dict:
    """One quarter second of the flames that stream off a body."""
    return {f"Stream{name}": {"material": "MI_FX_Flame", "burst": 9, "after": after, "life": (0.25, 0.45), "wide": (26, 46), "tall": (60, 116), "follows": True,
                              "at": f"{OUT} * 22.0 + float3(0, 0, -80.0 + rand(120.0))", "speed": f"{OUT} * (30.0 + rand(50.0)) + float3(0, 0, 150.0 + rand(130.0))",
                              "drag": 1.6, "tilt": 14, "colour": f"{FIRE} * ({0.7 * strong} + rand(0.4))", "alpha": "1.0 - {age}",
                              "grow": f"0.4 + 0.7 * {EASE}"}}


PRIMED = {
    "Flash": GLOW["Flash"] | {"wide": (220, 220), "tall": (280, 280), "colour": f"{FIRE} * 4.0"},
    "Sparks": FLARE["Sparks"],
} | streaming(0.0, "A", 1.2) | streaming(0.25, "B", 1.0) | streaming(0.5, "C", 0.9) | streaming(0.75, "D", 0.7)
#: THE GREATSWORD'S, MADE ANEW 2026-12-30. Its film of 2026-12-26 was the weakest of the ten Demonic weapons: fire that stood away from the sword as
#: thick orange bands, and soft red stains on the floor. WHAT HOLDS NOW: every fire begins at the sword, a line is thin and bright in a dark body,
#: nothing runs as a closed band, and no soft mark is laid on the floor. STONE FIRST, A THIN DEEP GLOW (the owner on the film of 2026-12-23).
#: THE BASIC ATTACK: ONE long, clean, thin arc from high to low, the largest of the ten, and four sparks: pointed at both ends, a thin hot line on its
#: outer edge, and behind that deep orange in fine streaks along the sweep with dark between them (`M_FX_CutThin`). Its second version was a smooth
#: filled band with a blunt beginning (the film of 2026-12-30). Its outer edge lies AT THE ATTACK'S REACH and
#: it spans the attack's angle: made for a reach of 270 cm (`ESize::Radius`) and 140 degrees. Until 2026-12-30 it was sized by the way to the enemy
#: struck, drawn at 198 of 230 cm over 120 degrees, so against an enemy at arm's length it was half as large as the attack.
SLANT = {
    # 0.2 RADIANS OFF LEVEL: its low end is 51 cm under the hands, and still over the floor when the attack reaches half as far again.
    "Fire": cut(270.0, "M_FX_CutThin", 0.09, f"{FIRE} * 1.1", slant=0.2),
    "Sparks": rising(torn(4, 262.0, 0.3, 0.09, 180.0, 260.0, material="MI_FX_Ember", life=(0.15, 0.3), wide=(4, 6), tall=(16, 30), drag=1.6,
                          colour=f"{FIRE} * (3.0 + rand(4.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "rand(40.0) - 20.0"),
}
#: BACKSWING, ON THE BLADE WHILE IT IS HELD BACK. THE IRON ITSELF GOES FROM RED TO WHITE (`M_FX_WeaponHeat`, its `Whole`); here is only what comes off
#: it: a small glow round its end that pales as the iron does, thin flames, and pale drops once it is more than half full. The light is weak: in the
#: film of 2026-12-26 a patch of light on the floor was all that was seen of the hold. ALL OF IT GOES WITH THE BLADE (`follows`): what was left in the
#: air stood there as a small flame and a white star after the blade had swung off (the film of 2026-12-30).
HEFT = {
    "Glow": {"material": "MI_FX_Glow", "rate": 12, "life": (0.2, 0.2), "wide": (44, 44), "tall": (44, 44), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{DIM_FIRE} * (0.6 + 1.2 * {FULL}) + {FIRE} * 1.6 * {FULL} * {FULL} + float3(0.9, 0.7, 0.3) * saturate({FULL} * 2.0 - 1.0)",
             "alpha": f"(0.2 + 0.8 * {FULL}) * sin({{age}} * 3.14159)", "grow": f"(0.7 + 0.5 * {FULL}) * (1.0 - 0.2 * {{age}})", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 30, "life": (0.2, 0.36), "wide": (8, 18), "tall": (26, 64), "at": f"{OUT} * rand(9.0) + float3(0, 0, rand(16.0) - 8.0)",
              "speed": f"{OUT} * rand(14.0) + float3(0, 0, 50.0 + rand(70.0))", "drag": 0.9, "tilt": 14, "follows": True,
              "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.6 * {FULL}", "alpha": f"(0.15 + 0.85 * {FULL}) * (1.0 - {{age}})",
              "grow": f"(0.5 + 0.7 * {FULL}) * (0.4 + 0.7 * {EASE})"},
    "Drops": {"material": "MI_FX_Ember", "rate": 24, "life": (0.18, 0.34), "wide": (3, 6), "tall": (10, 22), "at": f"{OUT} * rand(10.0)",
              "speed": f"{OUT} * (10.0 + rand(40.0)) + float3(0, 0, rand(40.0))", "drag": 0.8, "falls": -520, "along": True, "follows": True,
              "colour": f"{ARC_HOT} * (5.0 + rand(6.0))", "alpha": f"saturate({FULL} * 2.0 - 0.6) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 190.0, "rate": 10, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "follows": True, "colour": f"{FIRE} * (1.5 + 5.0 * {FULL})",
              "alpha": f"{FULL} * sin({{age}} * 3.14159)", "grow": "1.0"},
}
#: AND LET GO: ONE WIDE, CLEAN ARC OF FIRE, as one surface (`cut`, `M_FX_CutWide`): a clean outer edge at the swing's reach, white-hot only as a thin
#: line there, then yellow-orange to a quarter of its width, deep orange-red to half, then dark red streaks into black smoke as far as the sword's
#: tip, and a point at both ends. Every streak runs along the arc, and its beginning is older than the place where the blade is. It is swept with
#: the blade in a tenth of a second and dies from its beginning into smoke and a few embers. The fuller the hold, the brighter.
#: Made for the swing's 450 cm and 140 degrees. Until 2026-12-30 it was three rows of even strokes, which were rows of white drops, white to pale
#: pink; its second version was "a smooth pale yellow banana with a cut-off end and brown spots, 3 m away from the sword" and its third "a torn
#: orange flag: one flat bright orange, holes with hard edges, and flaps that point INWARD" (the films of that day).
REAP = {
    "Light": LAYER["Light"] | {"light": 560.0, "life": (0.4, 0.4), "at": "float3(260, 0, 40)", "follows": True, "colour": f"{FIRE} * (6.0 + 16.0 * {FULL})"},
    # AT A FULL HOLD ONE AND A HALF TIMES THE COLOUR. The material shows less than half of it as orange-red, so the white line carries the cut.
    "Fire": cut(450.0, "M_FX_CutWide", 0.1, f"{FIRE} * (0.9 + 0.6 * {FULL})"),
    "Drops": rising(torn(18, 440.0, 1.18, 0.11, 300.0, 340.0, material="MI_FX_Ember", life=(0.3, 0.7), wide=(5, 10), tall=(22, 48), drag=1.0, falls=-850,
                         colour=f"{FIRE} * (4.0 + rand(6.0) + 4.0 * {FULL})", alpha=f"(0.3 + 0.7 * {FULL}) * (1.0 - {{age}} * {{age}})",
                         grow="1.0 - 0.6 * {age}"), "40.0 + rand(190.0)"),
    "Smoke": rising(torn(6, 370.0, 1.15, 0.11, 40.0, 70.0, material="MI_FX_Smoke", after=0.1, life=(0.5, 0.9), wide=(80, 130), tall=(70, 120),
                         colour=f"{ASH} * 0.8", alpha="0.3 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "30.0 + rand(30.0)"),
}
#: WHOEVER STRIKES YOU WHILE YOU HOLD IT IS CUT, its skill enchantment: a short narrow arc from the blade, as hot as that is. Made for 200 cm. Its
#: strokes are wider than they stand apart and gone within a twelfth of a second, so they are one line; a few torn flames hang behind it.
ANSWER = {
    "Edge": sweep(170.0, 0.36, 0.05, 0.08, 14.0, f"{ARC_HOT} * (0.5 + 0.7 * {FULL})", 18),
    "Heat": fire_sweep(160.0, 0.36, 0.05, 0.2, (16, 28), (40, 70), f"{DIM_FIRE} * (0.3 + 0.4 * {FULL})", 10, 14.0, behind=True),
    "Sparks": rising(torn(8, 168.0, 0.34, 0.05, 240.0, 240.0, material="MI_FX_Ember", life=(0.2, 0.45), wide=(4, 7), tall=(16, 36), drag=1.4, falls=-700,
                          colour=f"{FIRE} * (4.0 + rand(6.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "20.0 + rand(110.0)"),
}
#: THE WHOLE WEIGHT, ON THE RAISED SWORD. FIRE STANDS OVER IT AS A NARROW COLUMN, this high with no blow taken and so much higher with all of them:
#: its height is what a blow taken changes, so it is what is read. Until 2026-12-30 it was a flame no longer than the blade (the film of 2026-12-26).
#: ALL OF IT GOES WITH THE BLADE (`follows`), as Backswing's does: held still it is the same fire, and when the sword falls the fire falls with it.
CLIMBS_FROM, CLIMBS_MORE = 90.0, 330.0
RISE = f"({CLIMBS_FROM} + {CLIMBS_MORE} * {FULL})"
BURDEN = {
    # FLAMES ONE ABOVE THE OTHER, each rising, dark at its edge.
    "Climbs": {"material": "MI_FX_FlameDeep", "rate": 70, "life": (0.3, 0.55), "wide": (26, 46), "tall": (70, 130), "tilt": 8, "drag": 0.8, "follows": True,
               "at": f"{OUT} * rand(9.0) + float3(0, 0, rand(1.0) * {RISE} - 40.0)", "speed": f"{OUT} * rand(14.0) + float3(0, 0, 120.0 + rand(120.0) + 260.0 * {FULL})",
               "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * (0.15 + 0.5 * {FULL})", "alpha": "1.0 - {age}", "grow": f"(0.6 + 0.5 * {FULL}) * (0.45 + 0.65 * {EASE})"},
    # ITS HOT MIDDLE: thin pale strokes that run up it.
    "Core": {"material": "MI_FX_Slash", "rate": 22, "life": (0.16, 0.26), "wide": (9, 15), "tall": (120, 200), "along": True, "follows": True,
             "at": f"{OUT} * rand(4.0) + float3(0, 0, rand(0.7) * {RISE})", "speed": "float3(0, 0, 60.0)", "colour": f"{FIRE} * (1.2 + 1.0 * {FULL}) + 0.3 + 0.6 * {FULL}",
             "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 60, "life": (0.3, 0.55), "wide": (3, 7), "tall": (10, 24), "at": f"{OUT} * rand(14.0) + float3(0, 0, rand(1.0) * {RISE})",
               "speed": f"{OUT} * rand(60.0) + float3(0, 0, 110.0 + rand(220.0))", "drag": 0.6, "along": True, "follows": True, "colour": f"{FIRE} * (3.0 + rand(7.0))",
               "alpha": f"(0.35 + 0.65 * {FULL}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    # SMOKE WHERE IT ENDS, so that its top is seen against a dark hall.
    "Smoke": {"material": "MI_FX_Smoke", "rate": 15, "life": (0.4, 0.7), "wide": (40, 70), "tall": (50, 90), "at": f"{OUT} * 8.0 + float3(0, 0, {RISE})",
              "speed": "float3(8.0, 5.0, 90.0 + rand(60.0))", "drag": 0.4, "tilt": 180, "follows": True, "colour": f"{ASH} * 0.8", "alpha": "0.35 * (1.0 - {age})",
              "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
    "Light": {"light": 380.0, "rate": 10, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)", "follows": True, "colour": f"{FIRE} * (4.0 + 12.0 * {FULL})",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}


#: THE WALL OF THE WHOLE WEIGHT is thrown this hard and slowed this much: it has run four fifths of its way after 0.23 seconds and stands at 9 m.
WALL_SLOWS = 7.0


def topple(half: float, many: float) -> dict:
    """THE FIRE FALLS WITH THE SWORD AND RUNS OUT AS A WALL, `half` radians to each side of the user and out to the blow's 900 cm.

    Its way down hangs in the air before the user as one smooth bright line with torn fire behind it. Where the blade lands a wall of fire begins,
    higher than a body, and runs out round the user to 900 cm: thrown hard and slowed, so it is fast at first and stands at the edge of what is
    struck. No two flames are as high or as wide, they do not stand evenly, and they go out one by one, so gaps open toward the end; lower flames are
    left on the floor it crossed. NOTHING IS MADE LATER THAN THE REST: the wall of 2026-12-24 was gone before its breaking edge was made, one picture
    without any fire. The fan of 2026-12-30 began at the sword's tip and broke into thin dark shreds at 5 m (the film of that day): weaker than the
    wall, and it never showed what is struck.
    """
    # WHERE THE SWORD MEETS THE FLOOR: before the user for a half circle, under them for a whole one.
    lands = 150.0 if half < 3.0 else 0.0
    count = round(46 * many)
    # SIDE BY SIDE, each at its own place on the front and up to four fifths of a place aside, so that they do not stand evenly.
    share = f"(({NUMBER} + 0.5) / {count}.0)"
    aside = f"((frac({NUMBER} * 0.7548777 + 0.31) - 0.5) * {1.6 * 2 * half / count:.4f})"
    turn = f"((0.5 - {share}) * {2 * half:.4f} + {aside})"
    there = f"float3(cos({turn}), sin({turn}), 0.0)"
    # NOT EVERY ONE REACHES AS FAR, so its edge is not a line.
    far = f"(900.0 * (0.9 + 0.1 * frac({NUMBER} * 0.5698403)))"
    thrown = f"({there} * ({far} - 45.0) - float3({lands}, 0.0, 0.0)) * {WALL_SLOWS}"
    loose = f"((0.5 - {ALONG}) * {2 * half:.4f})"
    out, lot = f"float3(cos({loose}), sin({loose}), 0.0)", f"sqrt(frac({NUMBER} * 0.3819660 + 0.17))"
    front = {"burst": count, "follows": True, "drag": WALL_SLOWS, "speed": thrown, "alpha": "min(1.0, 0.7 + {age} * 5.0) * (1.0 - pow({age}, 3.0))",
             "grow": f"(0.42 + 0.68 * {EASE}) * (0.85 + 0.3 * {FULL})"}
    # THE WAY DOWN, a quarter of a circle from over the head to the floor, drawn within a twentieth of a second.
    share = f"({NUMBER} / 13.0)"
    down = f"((1.0 - {share}) * 1.75)"
    fall = {"burst": 14, "follows": True, "along": True, "at": f"float3(cos({down}) * 200.0 - 50.0, 0.0, 0.0) + " + on_the_floor(f"20.0 + sin({down}) * 250.0")}
    return {
        # ONE SMOOTH LINE: soft lights about three times as long as they stand apart, which add up. Strokes with heads of their own were a row of drops.
        # IT GOES OUT AS A LINE AND UNEVENLY: each light fades as a whole (`MI_FX_GlowEven`), and no two are as long or last as long. Lights that
        # shrank to their middles, all alike and all at once, were equal dashes "like a painted road line" (the film of 2026-12-30).
        "Fall": fall | {"material": "MI_FX_GlowEven", "life": (0.16, 0.36), "wide": (20, 20), "tall": (80, 150),
                        "speed": f"float3(sin({down}), 0.0, -cos({down})) * 5.0", "colour": f"{ARC_HOT} * (1.6 + 1.6 * {FULL})",
                        "alpha": f"(Particles.Age < {share} * 0.05 ? 0.0 : 1.0) * (1.0 - {{age}})", "grow": "1.0 - 0.15 * {age}"},
        "Sheet": fall | {"material": "MI_FX_FlameDeep", "life": (0.3, 0.45), "wide": (44, 80), "tall": (100, 170), "drag": 2.0,
                         "speed": f"float3(sin({down}), 0.0, -cos({down})) * (60.0 + rand(120.0))", "colour": f"{DIM_FIRE} * (0.45 + rand(0.3)) + {FIRE} * (0.15 + 0.4 * {FULL})",
                         "alpha": f"(Particles.Age < {share} * 0.05 ? 0.0 : 1.0) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}", "behind": True},
        "Front": front | {"material": "MI_FX_FlameDeep", "life": (0.5, 0.85), "wide": (170, 250), "tall": (230, 420), "tilt": 11,
                          "at": f"float3({lands}, 0.0, 0.0) + {there} * 45.0 + " + on_the_floor("105.0"), "colour": f"{DIM_FIRE} * 0.5 + {FIRE} * (0.45 + 0.4 * {FULL})",
                          "behind": True},
        "Heat": front | {"material": "MI_FX_Flame", "life": (0.4, 0.7), "wide": (130, 190), "tall": (120, 210), "tilt": 9,
                         "at": f"float3({lands}, 0.0, 0.0) + {there} * 45.0 + " + on_the_floor("52.0"), "colour": f"{FIRE} * (0.8 + 0.5 * {FULL})"},
        # WHAT THE WALL LEAVES ON THE FLOOR IT CROSSED: lower flames over all that is struck, each thrown from the same place to its own.
        "Left": {"material": "MI_FX_FlameDeep", "burst": round(34 * many), "life": (0.55, 1.0), "wide": (70, 130), "tall": (110, 220), "follows": True, "tilt": 12,
                 "drag": WALL_SLOWS, "at": f"float3({lands}, 0.0, 0.0) + {out} * 30.0 + " + on_the_floor("60.0"),
                 "speed": f"({out} * (120.0 + 700.0 * {lot}) - float3({lands}, 0.0, 0.0)) * {WALL_SLOWS}", "colour": f"{DIM_FIRE} * (0.45 + rand(0.4)) + {FIRE} * (0.15 + 0.3 * {FULL})",
                 "alpha": "1.0 - {age}", "grow": f"0.45 + 0.7 * {EASE}", "behind": True},
        # NO STONE IS THROWN: rocks are the Warhammer's alone (`docs/DECISIONS.md`, 2026-12-23). The floor cracks and burns.
        "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.03, "life": (0.07, 0.07), "wide": (130, 130), "tall": (100, 100), "follows": True,
                  "at": f"float3({lands}, 0.0, 0.0) + " + on_the_floor("36.0"), "colour": f"{ARC_HOT} * (2.5 + 3.5 * {FULL})", "alpha": "1.0 - 0.6 * {age}",
                  "grow": "1.0 - 0.6 * {age}"},
        "Light": {"light": 1200.0, "burst": 1, "life": (0.55, 0.55), "wide": (1, 1), "tall": (1, 1), "follows": True,
                  "at": f"float3({420.0 if half < 3.0 else 0.0}, 0.0, 0.0) + " + on_the_floor("120.0"),
                  "colour": f"{FIRE} * (9.0 + 14.0 * {FULL})", "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age}) * (1.0 - {age}) * 1.6", "grow": "1.0"},
        "Dust": {"material": "MI_FX_Dust", "burst": round(22 * many), "after": 0.05, "life": (0.6, 1.2), "wide": (120, 200), "tall": (80, 130), "follows": True, "tilt": 180,
                 "drag": 2.6, "at": f"float3({lands}, 0.0, 0.0) + {out} * (80.0 + rand(120.0)) + " + on_the_floor("34.0"),
                 "speed": f"{out} * (300.0 + 900.0 * {lot}) + float3(0, 0, 20.0 + rand(50.0))", "colour": f"{WARM_DUST} * (0.5 + rand(0.4))", "alpha": "0.6 * (1.0 - {age})",
                 "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
        "Sparks": {"material": "MI_FX_Ember", "burst": round(70 * many), "after": 0.03, "life": (0.45, 1.1), "wide": (4, 9), "tall": (18, 44), "follows": True, "along": True,
                   "drag": 1.0, "falls": -900, "at": f"float3({lands}, 0.0, 0.0) + {out} * rand(120.0) + " + on_the_floor("40.0"),
                   "speed": f"{out} * (300.0 + 1100.0 * {lot}) + float3(0, 0, 160.0 + rand(380.0))", "colour": f"{FIRE} * (4.0 + rand(8.0))",
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
        "Smoke": {"material": "MI_FX_Smoke", "burst": round(10 * many), "after": 0.3, "life": (1.0, 1.8), "wide": (90, 150), "tall": (110, 190), "follows": True, "tilt": 30,
                  "drag": 0.4, "at": f"float3({lands}, 0.0, 0.0) + {out} * (120.0 + 560.0 * {lot}) + " + on_the_floor("60.0"), "speed": "float3(24.0, 10.0, 70.0 + rand(50.0))",
                  "colour": f"{ASH} * 0.7", "alpha": "0.35 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    }


#: THE WHOLE WEIGHT COMES DOWN, and as a full circle for its skill enchantment.
TOPPLE, TOPPLE_ROUND = topple(1.57, 1.0), topple(3.1416, 1.7)
#: INEXORABLE: A WALL OF FIRE curved round the front of the one who runs, 2 m high and solid from the first step. It is dark fire at first and bright at
#: the end of the row's own way (`FAR`); on the way an enchantment adds it grows on and its edges turn white (`PAST`). Made for a body of 180 cm and
#: 250 cm to each side. Until 2026-12-30 it was thin and nearly unseen for the first half of its strength, which is all a run without the enchantment
#: reaches: scraps of dark smoke and a faint glow in the film of 2026-12-26.
FAR, PAST = f"saturate({FULL} * 2.0)", f"saturate({FULL} * 2.0 - 1.0)"
WALL_TURN = f"((1.0 - 2.0 * {ALONG}) * 1.25)"
WALL_AT = f"float3(cos({WALL_TURN}) * 205.0 - 95.0, sin({WALL_TURN}) * 205.0, 0.0)"
WALL_BACK = f"float3(-260.0 - rand(160.0), sin({WALL_TURN}) * 170.0, 0.0)"
WALL_ALONG = f"float3(-sin({WALL_TURN}), cos({WALL_TURN}), 0.0) * (5.0 + rand(5.0))"
BULWARK = {
    "Wall": {"material": "MI_FX_FlameDeep", "rate": 190, "life": (0.14, 0.26), "wide": (60, 100), "tall": (170, 260), "follows": True, "tilt": 10, "drag": 1.4,
             "at": f"{WALL_AT} + " + on_the_floor("70.0 + rand(60.0)"), "speed": f"{WALL_BACK} * 0.3 + float3(0, 0, 60.0 + rand(100.0))",
             "colour": f"{DIM_FIRE} * (0.55 + rand(0.3)) + {FIRE} * (0.05 + 1.0 * {FAR})", "alpha": f"(0.75 + 0.25 * {FAR}) * (1.0 - {{age}})",
             "grow": f"(0.85 + 0.15 * {FAR} + 0.5 * {PAST}) * (0.5 + 0.6 * {EASE})"},
    # ITS TWO EDGES, at its foot and along its top: thin lines that are what brightens, and white on the added way.
    "Foot": {"material": "MI_FX_Slash", "rate": 90, "life": (0.08, 0.14), "wide": (10, 16), "tall": (110, 150), "follows": True, "along": True,
             "at": f"{WALL_AT} + float3(12.0, 0, 0) + " + on_the_floor("16.0"), "speed": WALL_ALONG,
             "colour": f"{FIRE} * (0.4 + 1.5 * {FAR}) + 1.6 * {PAST}", "alpha": f"(0.35 + 0.65 * {FAR}) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Crest": {"material": "MI_FX_Slash", "rate": 70, "life": (0.08, 0.14), "wide": (9, 14), "tall": (100, 140), "follows": True, "along": True,
              "at": f"{WALL_AT} + float3(6.0, 0, 0) + " + on_the_floor(f"200.0 + rand(30.0) + 90.0 * {PAST}"), "speed": WALL_ALONG,
              "colour": f"{FIRE} * (0.3 + 1.3 * {FAR}) + 1.6 * {PAST}", "alpha": f"(0.2 + 0.8 * {FAR}) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    # WHAT THE RUN TEARS OFF IT, back along both sides.
    "Torn": {"material": "MI_FX_FlameDeep", "rate": 60, "life": (0.25, 0.5), "wide": (20, 40), "tall": (80, 160), "follows": True, "along": True, "drag": 2.0,
             "at": f"{WALL_AT} + " + on_the_floor("40.0 + rand(150.0)"), "speed": f"{WALL_BACK} + float3(0, 0, 30.0 + rand(80.0))",
             "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.5 * {FAR}", "alpha": f"(0.5 + 0.5 * {FAR}) * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 90, "life": (0.3, 0.7), "wide": (4, 9), "tall": (20, 46), "follows": True, "along": True, "drag": 1.0, "falls": -700,
               "at": f"{WALL_AT} + " + on_the_floor("14.0 + rand(40.0)"), "speed": f"{WALL_BACK} + float3(0, 0, 70.0 + rand(230.0))", "colour": f"{FIRE} * (4.0 + rand(8.0))",
               "alpha": f"(0.4 + 0.6 * {FAR}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Dust": {"material": "MI_FX_Dust", "rate": 34, "life": (0.5, 1.0), "wide": (80, 140), "tall": (60, 100), "tilt": 180, "drag": 1.8,
             "at": f"{OUT} * 60.0 + " + on_the_floor("24.0"), "speed": f"{OUT} * (50.0 + rand(70.0)) + float3(0, 0, 14.0 + rand(30.0))", "colour": f"{DUST_COLOUR} * 0.8",
             "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    "Light": {"light": 460.0, "rate": 10, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(90, 0, 0)", "follows": True,
              "colour": f"{FIRE} * (4.0 + 12.0 * {FAR} + 8.0 * {PAST})", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: THE FIRE SKEWER'S SPEAR STANDS IN, made for a radius of 150 cm: the floor scorched under it, low flames out to the edge, and embers. The spear
#: is a model of its own (`ACataclysmSkillModel`), so the fire is seen without it as well.
SKEWERED = {
    "Char": {"material": "MI_FX_Scorch", "rate": 1.4, "life": (1.5, 1.5), "wide": (290, 290), "tall": (290, 290), "at": "float3(0, 0, 1)", "floor": True,
             "colour": f"{FIRE} * 0.6", "alpha": "0.85 * sin({age} * 3.14159)", "grow": "0.97 + 0.03 * {age}", "behind": True},
    "Rim": {"material": "MI_FX_FlameDeep", "rate": 46, "life": (0.35, 0.7), "wide": (13, 24), "tall": (24, 48), "tilt": 12, "drag": 0.8,
            "at": f"{OUT} * (118.0 + rand(26.0)) + " + on_the_floor("9.0"), "speed": "float3(0.0, 0.0, 18.0 + rand(30.0))",
            "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.3", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Licks": {"material": "MI_FX_Flame", "rate": 26, "life": (0.35, 0.75), "wide": (14, 28), "tall": (36, 84), "tilt": 12, "drag": 0.8,
              "at": f"{OUT} * (8.0 + 90.0 * rand(1.0)) + " + on_the_floor("12.0"), "speed": "float3(0.0, 0.0, 26.0 + rand(50.0))",
              "colour": f"{FIRE} * (0.5 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 16, "life": (0.6, 1.3), "wide": (3, 7), "tall": (9, 22), "along": True, "drag": 0.6,
               "at": f"{OUT} * (130.0 * sqrt(rand(1.0))) + " + on_the_floor("8.0"), "speed": f"{OUT} * rand(20.0) + float3(0, 0, 50.0 + rand(130.0))",
               "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: BURIED FIRE, round the standing sword over 400 cm. THE CRACKS ARE THE FLOOR'S OWN (`ACataclysmGroundLook::GlowAs` makes them brighter every second);
#: here is the heat that comes out of them: thin flames, short pale lines that run along the floor, fire up the blade, and embers. All of it hardly there
#: at first and strong at the end. NO MARK IS LAID ON THE FLOOR: the scorch that lay here until 2026-12-30 was the soft red stain of the film of 2026-12-26.
SMOULDER = {
    # NOTHING OF THEM IN THE FIRST SECONDS: faint brown flames over cracks that were still dark were a red-brown smear (the film of 2026-12-30).
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 46, "life": (0.4, 0.8), "wide": (10, 22), "tall": (40, 110), "tilt": 12, "drag": 0.8,
              "at": f"{OUT} * (30.0 + 340.0 * sqrt(rand(1.0))) + " + on_the_floor("12.0"), "speed": "float3(0.0, 0.0, 30.0 + rand(60.0))",
              "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.5 * {FULL}", "alpha": f"saturate({FULL} * 1.4 - 0.25) * (1.0 - {{age}})",
              "grow": f"(0.45 + 0.95 * {FULL}) * (0.4 + 0.7 * {EASE})"},
    "Glints": {"material": "MI_FX_Slash", "rate": 14, "life": (0.18, 0.3), "wide": (5, 9), "tall": (60, 130), "along": True,
               "at": f"{OUT} * (40.0 + 320.0 * sqrt(rand(1.0))) + " + on_the_floor("5.0"), "speed": f"float3(cos({ROUND} + rand(1.2) - 0.6), sin({ROUND} + rand(1.2) - 0.6), 0.0) * 5.0",
               "colour": f"{ARC_HOT} * (0.6 + 1.0 * {FULL})", "alpha": f"saturate({FULL} * 1.4 - 0.25) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Blade": {"material": "MI_FX_FlameDeep", "rate": 20, "life": (0.3, 0.6), "wide": (14, 28), "tall": (50, 120), "tilt": 8, "drag": 0.8,
              "at": f"{OUT} * rand(7.0) + " + on_the_floor("30.0 + rand(100.0)"), "speed": f"float3(0.0, 0.0, 60.0 + rand(60.0) + 140.0 * {FULL})",
              "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * (0.1 + 0.7 * {FULL})", "alpha": f"(0.2 + 0.8 * {FULL}) * (1.0 - {{age}})",
              "grow": f"(0.5 + 0.8 * {FULL}) * (0.4 + 0.7 * {EASE})"},
    "Embers": {"material": "MI_FX_Ember", "rate": 40, "life": (0.7, 1.5), "wide": (3, 7), "tall": (8, 22), "along": True, "drag": 0.6,
               "at": f"{OUT} * (20.0 + 350.0 * sqrt(rand(1.0))) + " + on_the_floor("8.0"), "speed": f"{OUT} * rand(20.0) + float3(0, 0, 50.0 + rand(150.0))",
               "colour": f"{FIRE} * (3.0 + rand(7.0))", "alpha": f"(0.15 + 0.85 * {FULL}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 420.0, "rate": 8, "life": (0.25, 0.25), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("50.0"), "colour": f"{FIRE} * (2.0 + 12.0 * {FULL})",
              "alpha": f"(0.1 + 0.9 * {FULL}) * sin({{age}} * 3.14159)", "grow": "1.0"},
}
#: AND WHAT THE BURNING GROUND THERE IS DRAWN WITH in place of the usual flames, so that the cracks are what is seen: embers alone. The haze that hung
#: over them until 2026-12-30 is the damage type's dark colour, a red-brown, and it lay on the cracks as a smear.
SIMMER = {
    "Embers": {"material": "MI_FX_Ember", "rate": 10, "life": (0.6, 1.3), "wide": (3, 6), "tall": (8, 20), "along": True, "drag": 0.6,
               "at": f"{OUT} * rand(120.0) + float3(0, 0, 8.0)", "speed": f"{OUT} * rand(20.0) + float3(0, 0, 40.0 + rand(100.0))", "colour": f"{FIRE} * (3.0 + rand(6.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: THE SWORD TORN FREE: A COLUMN OF FIRE where it stood. It is built of flames one above the other, from the floor up within an eighth of a second, so
#: it is a column from its first picture; it is this high after no time in the ground and so much higher after all ten seconds. A thin pale shaft runs
#: up its middle, stone is thrown from its foot, and a low wave goes out to 400 cm. Until 2026-12-30 its flames were thrown up from the floor and slowed
#: at once: a ball of light and a slanted spray in the film of 2026-12-26.
COLUMN_FROM, COLUMN_MORE = 320.0, 420.0
#: The tongues at its foot point where the golden angle says and up to a quarter of a radian aside, so that they do not stand evenly round it.
WAVE_OUT = f"float3(cos({ROUND} + frac({NUMBER} * 0.4142136) * 0.5), sin({ROUND} + frac({NUMBER} * 0.4142136) * 0.5), 0.0)"
COLUMN = f"({COLUMN_FROM} + {COLUMN_MORE} * {FULL})"
PILLAR = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (120, 120), "tall": (90, 90), "at": on_the_floor("40.0"),
              "colour": f"({FIRE} * 0.65 + 0.35) * (3.0 + 4.0 * {FULL})", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 950.0, "burst": 1, "life": (0.7, 0.7), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("160.0"), "colour": f"{FIRE} * (9.0 + 20.0 * {FULL})",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Shaft": {"material": "MI_FX_FlameDeep", "burst": 56, "life": (0.5, 0.9), "wide": (70, 120), "tall": (170, 300), "along": True, "drag": 1.5,
              "at": f"{OUT} * rand(26.0) + " + on_the_floor(f"30.0 + {ALONG} * {COLUMN}"), "speed": f"{OUT} * rand(30.0) + float3(0, 0, 200.0 + rand(300.0))",
              "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * (0.3 + 0.6 * {FULL})", "alpha": f"{PASSED} * (1.0 - {{age}})",
              "grow": f"(0.7 + 0.4 * {FULL}) * (0.45 + 0.7 * {EASE})"},
    "Core": {"material": "MI_FX_Slash", "burst": 9, "life": (0.22, 0.4), "wide": (16, 30), "tall": (300, 460), "along": True,
             "at": f"{OUT} * rand(10.0) + " + on_the_floor(f"120.0 + {ALONG} * {COLUMN} * 0.8"), "speed": "float3(0, 0, 40.0)",
             "colour": f"{FIRE} * 1.6 + 0.6 + 0.6 * {FULL}", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.4 * {age}"},
    # NO STONE IS THROWN, as above: the cracks it stood among are what is left.
    # UNEVEN TONGUES: thirteen, no two as long, as fast or as far from the foot, a few of them late. Twenty-two alike that began on one circle were
    # a closed thin bright ring in their first picture (the film of 2026-12-30).
    "Wave": {"material": "MI_FX_Flame", "burst": 13, "life": (0.3, 0.6), "wide": (30, 90), "tall": (60, 200), "along": True, "drag": 2.6,
             "at": f"{WAVE_OUT} * (10.0 + 90.0 * frac({NUMBER} * 0.7548777)) + " + on_the_floor("24.0"),
             "speed": f"{WAVE_OUT} * (260.0 + 900.0 * frac({NUMBER} * 0.5698403)) + float3(0, 0, 10.0 + rand(60.0))", "colour": f"{FIRE} * (0.4 + rand(0.3) + 0.4 * {FULL})",
             "alpha": f"(Particles.Age < frac({NUMBER} * 0.3819660) * 0.09 ? 0.0 : 1.0) * (1.0 - {{age}})", "grow": f"(0.6 + 0.4 * {FULL}) * (0.4 + 0.8 * {EASE})"},
    "Dust": {"material": "MI_FX_Dust", "burst": 20, "life": (0.6, 1.2), "wide": (120, 200), "tall": (80, 130), "tilt": 180, "drag": 2.6, "at": f"{OUT} * 90.0 + " + on_the_floor("34.0"),
             "speed": f"{OUT} * (520.0 + rand(340.0)) + float3(0, 0, 20.0 + rand(50.0))", "colour": f"{WARM_DUST} * 0.8", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.4 + 0.8 * {EASE}",
             "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 80, "life": (0.5, 1.3), "wide": (4, 9), "tall": (20, 48), "along": True, "drag": 0.9, "falls": -800,
               "at": f"{OUT} * rand(30.0) + " + on_the_floor(f"30.0 + rand(1.0) * {COLUMN}"), "speed": f"{OUT} * (60.0 + rand(340.0)) + float3(0, 0, 200.0 + rand(600.0))",
               "colour": f"{FIRE} * (4.0 + rand(9.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 12, "after": 0.2, "life": (0.9, 1.8), "wide": (90, 150), "tall": (120, 210), "tilt": 30, "drag": 0.4,
              "at": f"{OUT} * rand(50.0) + " + on_the_floor(f"120.0 + rand(1.0) * {COLUMN}"), "speed": "float3(20.0, 10.0, 90.0 + rand(70.0))", "colour": f"{ASH} * 0.7",
              "alpha": "0.45 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: PULLED FREE, IT FLIES BACK TO THE HAND THROUGH EVERYONE BETWEEN, Buried Fire's skill enchantment: one thin pale streak at the height of the chest from
#: the column to the hand, and fire that hangs along it. Made for 400 cm. In the air: the streak the Axe and the Fist leave lies on the floor.
CALLED_BACK = {
    "Blade": {"material": "MI_FX_Slash", "burst": 2, "life": (0.24, 0.3), "wide": (12, 18), "tall": (430, 430), "at": "float3(200, 0, 0) + " + on_the_floor("112.0"),
              "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.8 + 0.6", "alpha": HEAD,
              "grow": "1.0 - 0.3 * {age}"},
    "Fire": {"material": "MI_FX_FlameDeep", "burst": 30, "life": (0.3, 0.6), "wide": (22, 44), "tall": (50, 110), "follows": True, "tilt": 14, "drag": 1.8,
             "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 10.0 * {BESIDE}, 0.0) + " + on_the_floor("100.0 + rand(24.0)"),
             "speed": "float3(60.0 + rand(60.0), (rand(2.0) - 1.0) * 20.0, 20.0 + rand(50.0))", "size": THICK, "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.3",
             "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 30, "life": (0.3, 0.7), "wide": (4, 8), "tall": (18, 38), "follows": True, "along": True, "drag": 1.4, "falls": -650,
               "at": f"float3({ALONG} * 400.0, 0.0, 0.0) + " + on_the_floor("104.0"), "speed": f"float3(120.0 + rand(200.0), {SIDE} * (30.0 + rand(120.0)), rand(120.0) - 30.0)",
               "size": THICK, "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: UNBROKEN, WHILE THE STONE IS ON THE LEGS (`ACataclysmSkillModel`, which makes the stone): the little that comes off it, more the higher it stands.
#: Embers out of its cracks, grit that crumbles from it, and a weak light at the knees so that dark stone is seen on a dark floor (half as strong since
#: 2026-12-30: it lay on the floor as a red patch). NOTHING OF IT LIES ON THE
#: FLOOR, so nothing turns with the one who wears it.
ROOTED = {
    "Embers": {"material": "MI_FX_Ember", "rate": 18, "life": (0.6, 1.2), "wide": (3, 6), "tall": (9, 20), "along": True, "drag": 0.6,
               "at": f"{OUT} * (16.0 + rand(14.0)) + float3(0, 0, -88.0 + rand(1.0) * (20.0 + 70.0 * {FULL}))", "speed": f"{OUT} * rand(24.0) + float3(0, 0, 40.0 + rand(90.0))",
               "colour": f"{FIRE} * (3.0 + rand(6.0))", "alpha": f"(0.15 + 0.85 * {FULL}) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    "Grit": {"material": "MI_FX_Chunk", "rate": 7, "life": (0.4, 0.7), "wide": (3, 8), "tall": (4, 10), "tilt": 180, "spin": 360, "falls": -900,
             "at": f"{OUT} * (18.0 + rand(10.0)) + float3(0, 0, -80.0 + rand(1.0) * 70.0 * {FULL})", "speed": f"{OUT} * (10.0 + rand(40.0))", "colour": CRUST_STONE,
             "alpha": f"saturate({FULL} * 4.0) * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Light": {"light": 150.0, "rate": 10, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -50.0)", "follows": True, "colour": f"{FIRE} * (0.5 + 1.5 * {FULL})",
              "alpha": f"{FULL} * sin({{age}} * 3.14159)", "grow": "1.0"},
}
#: UNBROKEN ENDS: what stone is left on the legs bursts. THE PLATES THEMSELVES ARE WHAT FLIES (`ACataclysmSkillModel` throws them): thick, dark on
#: both faces, their broken edge glowing for 0.4 seconds. Here is what goes with them: the light of the cracks leaves as thin lines, and small dark
#: pieces, chips, sparks and dust. Until 2026-12-30 each piece here wore a glowing sprite, which was "whole yellow on one side" and read "as scraps
#: of paper" (the film of that day): a sprite has no thickness and no edge.
PIECE = {"material": "MI_FX_Chunk", "burst": 22, "life": (0.8, 0.8), "spin": 420, "falls": -980,
         "at": f"{OUT} * 20.0 + " + on_the_floor(f"14.0 + 80.0 * {ALONG}"),
         "speed": f"{OUT} * (140.0 + 300.0 * frac({NUMBER} * 0.7548777 + 0.31)) * (0.4 + 0.8 * {FULL}) + float3(0, 0, 120.0 + 240.0 * frac({NUMBER} * 0.5698403 + 0.11))"}
SHATTER = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.09, 0.09), "wide": (170, 170), "tall": (140, 140), "at": "float3(0, 0, -50.0)",
              "colour": f"({FIRE} * 0.8 + 0.2) * 4.0 * {FULL}", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Lines": {"material": "MI_FX_Slash", "burst": 12, "life": (0.12, 0.2), "wide": (6, 10), "tall": (70, 130), "along": True, "drag": 5.0,
              "at": f"{OUT} * 16.0 + " + on_the_floor("20.0 + rand(70.0)"), "speed": f"{OUT} * (500.0 + rand(400.0)) + float3(0, 0, rand(160.0) - 40.0)",
              "colour": f"{ARC_HOT} * 1.3", "alpha": f"{FULL} * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    # THE SAME DARK STONE AS THE PLATES, in pieces half their size, thrown as they are. None of them glows.
    "Pieces": PIECE | {"wide": (11, 11), "tall": (14, 14), "size": f"{S} * (0.65 + 0.7 * frac({NUMBER} * 0.2360680))", "colour": CRUST_STONE,
                       "alpha": f"{FULL} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.0 - 0.3 * {age}", "behind": True},
    "Chips": {"material": "MI_FX_Chunk", "burst": 36, "life": (0.4, 0.8), "wide": (5, 12), "tall": (7, 18), "tilt": 180, "spin": 540, "falls": -980,
              "at": f"{OUT} * 20.0 + " + on_the_floor("14.0 + rand(70.0)"), "speed": f"{OUT} * (110.0 + rand(380.0)) * (0.4 + 0.8 * {FULL}) + float3(0, 0, 100.0 + rand(260.0))",
              "colour": CRUST_STONE, "alpha": f"{FULL} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 28, "life": (0.3, 0.7), "wide": (4, 8), "tall": (16, 34), "along": True, "drag": 1.2, "falls": -800,
               "at": f"{OUT} * 18.0 + " + on_the_floor("20.0 + rand(60.0)"), "speed": f"{OUT} * (90.0 + rand(300.0)) + float3(0, 0, 80.0 + rand(200.0))",
               "colour": f"{FIRE} * (3.0 + rand(6.0))", "alpha": f"{FULL} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Puff": {"material": "MI_FX_Dust", "burst": 14, "life": (0.5, 0.95), "wide": (70, 120), "tall": (60, 100), "tilt": 180, "drag": 3.0, "at": f"{OUT} * 30.0 + " + on_the_floor("30.0"),
             "speed": f"{OUT} * (160.0 + rand(140.0)) + float3(0, 0, 20.0 + rand(40.0))", "colour": f"{WARM_DUST} * 0.7", "alpha": f"0.7 * (0.3 + 0.7 * {FULL}) * (1.0 - {{age}})",
             "grow": f"0.45 + 0.75 * {EASE}"},
}
#: UNBROKEN LEAPS, its skill enchantment: A BURNING TRAIL THROUGH THE AIR from where the leap began to where it comes down, over a low bow. One thin
#: pale line and the fire that hangs on it, and sparks that fall from it. Made for 400 cm. The cracks under the feet are the floor's own
#: (`CataclysmGroundLooksDemonic.cpp`). Until 2026-12-30 the leap left the streak of the Axe and the Fist, which lies on the floor.
BOW = f"(sin({ALONG} * 3.14159) * 90.0 * {BESIDE})"
LEAP_TRAIL = {
    "Line": {"material": "MI_FX_Slash", "burst": 10, "life": (0.34, 0.34), "wide": (11, 16), "tall": (150, 150), "follows": True, "along": True,
             "at": f"float3({ALONG} * 400.0, 0.0, {BOW})", "speed": f"float3(1.0, 0.0, cos({ALONG} * 3.14159) * 0.6) * 5.0", "size": f"float2({THICK}, {S})",
             "colour": f"{FIRE} * 1.6 + 0.5", "alpha": f"{PASSED} * saturate(1.0 - (Particles.Age - {ALONG} * {RUN}) / 0.2) * (1.0 - 0.1 * {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Fire": {"material": "MI_FX_FlameDeep", "burst": 34, "life": (0.35, 0.7), "wide": (30, 60), "tall": (60, 130), "follows": True, "tilt": 14, "drag": 1.5,
             "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 14.0 * {BESIDE}, {BOW} + rand(30.0) - 15.0)",
             "speed": "float3(-60.0 - rand(80.0), (rand(2.0) - 1.0) * 20.0, 30.0 + rand(50.0))", "size": THICK, "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.35",
             "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 36, "life": (0.35, 0.8), "wide": (4, 8), "tall": (16, 36), "follows": True, "along": True, "drag": 1.2, "falls": -700,
               "at": f"float3({ALONG} * 400.0, 0.0, {BOW})", "speed": f"float3(-40.0 - rand(120.0), {SIDE} * (20.0 + rand(100.0)), rand(100.0) - 20.0)", "size": THICK,
               "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: THE SPEAR'S BASIC ATTACK, made for 330 cm: one thin straight streak, and one spark at its end.
THRUST = {
    "Streak": {"material": "MI_FX_Slash", "burst": 1, "life": (0.24, 0.24), "wide": (26, 26), "tall": (300, 300), "at": "float3(170, 0, 0)", "speed": "float3(5, 0, 0)",
               "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.4 + {FIRE} * 0.5", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Beside": {"material": "MI_FX_Slash", "burst": 3, "life": (0.16, 0.26), "wide": (8, 14), "tall": (110, 200), "at": "float3(120.0 + rand(130.0), (rand(2.0) - 1.0) * 12.0, (rand(2.0) - 1.0) * 9.0)",
               "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.6", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Spark": {"material": "MI_FX_Ember", "burst": 1, "after": 0.05, "life": (0.12, 0.12), "wide": (26, 26), "tall": (60, 60), "at": "float3(318, 0, 0)", "speed": "float3(60, 0, 0)",
              "drag": 3.0, "follows": True, "along": True, "size": THICK, "colour": f"{FIRE} * 7.0 + 1.0", "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: THE LONG LUNGE of Impale and the end of Nail Down, made for 400 cm: the same line, heavier, and what it drives out of the far side.
PIERCE = {
    "Streak": {"material": "MI_FX_Slash", "burst": 2, "life": (0.22, 0.28), "wide": (20, 40), "tall": (400, 410), "at": "float3(205, 0, 0)", "speed": "float3(5, 0, 0)",
               "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.5 + {FIRE} * 0.75", "alpha": HEAD, "grow": "1.0 - 0.4 * {age}"},
    "Flames": {"material": "MI_FX_FlameDeep", "burst": 20, "life": (0.2, 0.5), "wide": (16, 34), "tall": (60, 120), "at": f"float3(60.0 + {ALONG} * 330.0, (rand(2.0) - 1.0) * 10.0 * {BESIDE}, 0.0)",
               "speed": "float3(180.0 + rand(200.0), (rand(2.0) - 1.0) * 24.0, rand(40.0))", "drag": 2.6, "follows": True, "along": True, "size": THICK,
               "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.25", "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 26, "after": 0.07, "life": (0.25, 0.6), "wide": (4, 8), "tall": (20, 46), "at": "float3(370, 0, 0)",
               "speed": f"float3(280.0 + rand(420.0), {SIDE} * rand(120.0), 20.0 + rand(150.0))", "drag": 1.4, "falls": -700, "follows": True, "along": True, "size": THICK,
               "colour": f"{FIRE} * (4.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 200.0, "burst": 1, "after": 0.05, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(330, 0, 20)", "follows": True, "colour": f"{FIRE} * 8.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
}
#: NAIL DOWN, while it runs: the head of the level spear burns ahead of the user. Made for a body of 180 cm.
LANCE = {
    "Head": {"material": "MI_FX_Glow", "rate": 12, "life": (0.14, 0.22), "wide": (46, 60), "tall": (46, 60), "at": "float3(165, 12, 8)", "follows": True,
             "colour": f"({FIRE} * 0.9 + 0.1) * 2.0", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}"},
    "Tail": {"material": "MI_FX_FlameDeep", "rate": 90, "life": (0.16, 0.36), "wide": (14, 30), "tall": (50, 110), "at": f"float3(160.0 - {ALONG} * 70.0, 12.0 + rand(10.0) - 5.0, 8.0 + rand(10.0) - 5.0)",
             "speed": f"float3(-380.0 - rand(220.0), {SIDE} * (20.0 + rand(60.0)), 20.0 + rand(50.0))", "drag": 1.4, "follows": True, "along": True,
             "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.35", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 60, "life": (0.3, 0.7), "wide": (4, 7), "tall": (18, 40), "at": "float3(160, 12, 8)",
               "speed": f"float3(-160.0 - rand(260.0), {SIDE} * (40.0 + rand(200.0)), 30.0 + rand(140.0))", "drag": 1.1, "falls": -650, "follows": True, "along": True,
               "colour": f"{FIRE} * (4.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Dust": {"material": "MI_FX_Dust", "rate": 24, "life": (0.4, 0.8), "wide": (50, 90), "tall": (40, 70), "at": f"{OUT} * 26.0 + " + on_the_floor("16.0"), "tilt": 180, "drag": 1.8,
             "speed": f"{OUT} * (30.0 + rand(50.0)) + float3(0, 0, 14.0 + rand(24.0))", "colour": f"{DUST_COLOUR} * 0.7", "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}",
             "behind": True},
}
#: SKEWER FLIES with a straight tail of fire, and with each enemy it has run through that is longer and brighter, for its skill enchantment.
SKEWER = {
    "Head": {"material": "MI_FX_Glow", "rate": 14, "life": (0.12, 0.2), "wide": (30, 38), "tall": (30, 38), "at": "float3(60, 0, 0)", "follows": True,
             "colour": f"({FIRE} * 0.9 + 0.1) * (1.6 + 2.4 * {FULL})", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}"},
    "Tail": {"material": "MI_FX_FlameDeep", "rate": 200, "life": (0.2, 0.42), "wide": (26, 44), "tall": (140, 220), "at": "float3(10.0 - rand(150.0), 0, 0)",
             "speed": "float3(60.0, 0.0, rand(12.0))", "along": True, "drag": 1.0,
             "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * (0.25 + 0.6 * {FULL})", "alpha": f"saturate(1.0 - {{age}} * (2.0 - 1.0 * {FULL}))",
             "grow": f"(0.8 + 0.7 * {FULL}) * (1.0 - 0.5 * {{age}})"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 70, "life": (0.25, 0.65), "wide": (4, 8), "tall": (16, 38), "at": f"float3(30.0 - rand(80.0), 0, 0) + {OUT} * 6.0", "along": True,
               "speed": f"{OUT} * (30.0 + rand(120.0)) + float3(80.0, 0, 10.0 + rand(80.0))", "drag": 1.2, "falls": -600, "colour": f"{FIRE} * (4.0 + rand(7.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 200.0, "rate": 12, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(20, 0, 20)", "follows": True, "colour": f"{FIRE} * (6.0 + 8.0 * {FULL})",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: THE LINE IT HOLDS TOGETHER: one thin burning bar from the first to the last, for as long as it holds them. Made for 400 cm, and as thick at any length.
BAR = {
    "Bar": {"material": "MI_FX_Slash", "rate": 9, "life": (0.3, 0.42), "wide": (11, 18), "tall": (430, 440), "at": "float3(200, 0, 10)", "speed": "float3(3, 0, 0)", "follows": True,
            "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.6 + {FIRE} * 0.7", "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 44, "life": (0.25, 0.55), "wide": (10, 20), "tall": (26, 56), "at": f"float3(rand(400.0), (rand(2.0) - 1.0) * 5.0 * {BESIDE}, 12.0)",
              "speed": "float3(0.0, 0.0, 34.0 + rand(50.0))", "drag": 0.8, "tilt": 14, "follows": True, "size": THICK, "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.25",
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Drops": {"material": "MI_FX_Ember", "rate": 26, "life": (0.35, 0.75), "wide": (4, 7), "tall": (12, 26), "at": "float3(rand(400.0), 0, 6.0)", "speed": f"{OUT} * rand(40.0) + float3(0, 0, rand(50.0))",
              "falls": -560, "follows": True, "along": True, "size": THICK, "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: HELD FAST, over an enemy that is pinned: a small burning spearhead strikes down into it, and the next one gathers above. Begun again every second.
SPEARHEAD = {
    "Strikes": {"material": "MI_FX_Slash", "burst": 2, "life": (0.2, 0.24), "wide": (30, 46), "tall": (240, 270), "at": "float3(0, 0, 135)", "speed": "float3(0, 0, -420.0)", "follows": True,
                "along": True, "colour": f"{DIM_FIRE} * 0.4 + {FIRE} * 1.1", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.1, "life": (0.09, 0.09), "wide": (60, 60), "tall": (60, 60), "at": "float3(0, 0, 14)", "follows": True,
              "colour": f"({FIRE} * 0.85 + 0.15) * 3.5", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 20, "after": 0.1, "life": (0.25, 0.5), "wide": (4, 7), "tall": (14, 32), "at": "float3(0, 0, 16)", "along": True, "drag": 1.4,
               "speed": f"{OUT} * (70.0 + rand(180.0)) + float3(0, 0, 60.0 + rand(150.0))", "falls": -700, "colour": f"{FIRE} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
    "Gathers": {"material": "MI_FX_Slash", "burst": 2, "after": 0.35, "life": (0.7, 0.72), "wide": (30, 40), "tall": (110, 125), "at": "float3(0, 0, 165)", "speed": "float3(0, 0, -6.0)",
                "follows": True, "along": True, "colour": f"{DIM_FIRE} * 0.5 + {FIRE} * 0.9", "alpha": "min(1.0, {age} * 2.2)", "grow": "0.5 + 0.5 * min(1.0, {age} * 2.0)"},
    "Embers": {"material": "MI_FX_Ember", "burst": 7, "after": 0.45, "life": (0.4, 0.7), "wide": (3, 5), "tall": (8, 18), "at": f"{OUT} * rand(9.0) + float3(0, 0, 135.0 + rand(50.0))",
               "speed": f"{OUT} * rand(16.0) + float3(0, 0, -10.0 - rand(40.0))", "drag": 0.8, "along": True, "colour": f"{FIRE} * (3.0 + rand(5.0))",
               "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.6 * {age}"},
}
#: THICKET BREAKS OUT over 1200 cm, from the middle outward as its spears do (`ACataclysmSkillModel`): dust, broken floor and sparks at the foot of each.
WOOD_AT = f"sqrt(frac({NUMBER} * 0.7548777 + 0.31))"
WOOD_OUT = f"(Particles.Age < {WOOD_AT} * 0.45 ? 0.0 : 1.0)"
WOOD_PLACE = f"{OUT} * (160.0 + {WOOD_AT} * 1000.0)"
THICKET = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (200, 200), "tall": (100, 100), "at": on_the_floor("40.0"), "colour": f"({FIRE} * 0.7 + 0.3) * 4.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 700.0, "burst": 1, "life": (0.8, 0.8), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("160.0"), "colour": f"{FIRE} * 7.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Dust": {"material": "MI_FX_Dust", "burst": 44, "life": (0.9, 1.5), "wide": (90, 160), "tall": (80, 140), "tilt": 180, "drag": 2.0, "at": f"{OUT} * (160.0 + {WOOD_AT} * 1000.0) + " + on_the_floor("30.0"),
             "speed": f"{OUT} * (30.0 + rand(70.0)) + float3(0, 0, 60.0 + rand(90.0))", "colour": f"{DUST_COLOUR} * (0.5 + rand(0.4))", "alpha": f"{WOOD_OUT} * 0.65 * (1.0 - {{age}})",
             "grow": f"0.4 + 0.8 * {EASE}"},
    "Spurts": {"material": "MI_FX_FlameDeep", "burst": 80, "life": (0.6, 1.1), "wide": (26, 50), "tall": (110, 220), "drag": 1.2, "along": True,
               "at": f"{OUT} * (160.0 + {WOOD_AT} * 1000.0) + " + on_the_floor("30.0"), "speed": f"{OUT} * 30.0 + float3(0, 0, 120.0 + rand(200.0))",
               "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.3", "alpha": f"{WOOD_OUT} * (1.0 - {{age}})", "grow": f"0.4 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 110, "life": (0.7, 1.4), "wide": (4, 9), "tall": (18, 44), "along": True, "drag": 0.8, "falls": -500,
               "at": f"{OUT} * (160.0 + {WOOD_AT} * 1000.0) + " + on_the_floor("16.0"), "speed": f"{OUT} * rand(120.0) + float3(0, 0, 180.0 + rand(380.0))",
               "colour": f"{FIRE} * (4.0 + rand(8.0))", "alpha": f"{WOOD_OUT} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Chips": {"material": "MI_FX_Chunk", "burst": 40, "life": (0.7, 1.1), "wide": (7, 16), "tall": (9, 24), "tilt": 180, "spin": 480, "falls": -600,
              "at": f"{OUT} * (160.0 + {WOOD_AT} * 1000.0) + " + on_the_floor("14.0"), "speed": f"{OUT} * (40.0 + rand(120.0)) + float3(0, 0, 160.0 + rand(220.0))", "colour": DARK_STONE,
              "alpha": f"{WOOD_OUT} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.0 - 0.3 * {age}"},
}
WOOD_ALONG = f"frac({NUMBER} * 0.7548777 + 0.31)"
#: AS A WALL, its skill enchantment: the same along a line, one after another away from the user. Made for 1000 cm, and each as large at any length.
THICKET_LINE = {
    name: {key: said.replace(WOOD_PLACE, f"float3({WOOD_AT} * 1000.0, (rand(2.0) - 1.0) * 90.0 * {BESIDE}, 0.0)").replace(WOOD_AT, WOOD_ALONG)
           if isinstance(said, str) else said for key, said in spec.items()} | {"follows": True} | ({"size": THICK} if "material" in spec else {})
    for name, spec in THICKET.items()}
#: MADNESS THAT A DEMONIC SKILL LAID, one look whatever skill it was: red smoke out of the enemy's two eyes. It begins at the head and faces as that does.
EYES = f"float3(11.0, {SIDE} * 4.0, 4.0)"
MADNESS = {
    "Eyes": {"material": "MI_FX_Glow", "rate": 16, "life": (0.3, 0.45), "wide": (15, 19), "tall": (11, 14), "at": EYES, "follows": True, "colour": f"{DIM_FIRE} * 2.6 + {FIRE} * 0.6",
             "alpha": "sin({age} * 3.14159)", "grow": "0.85 + 0.25 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 26, "life": (0.7, 1.4), "wide": (14, 24), "tall": (18, 32), "at": EYES, "tilt": 180, "drag": 0.7,
              "speed": f"float3(14.0 + rand(16.0), {SIDE} * (4.0 + rand(10.0)), 46.0 + rand(34.0))", "colour": f"{DIM_FIRE} * (0.7 + rand(0.5))",
              "alpha": "0.85 * min(1.0, {age} * 8.0) * (1.0 - {age})", "grow": f"0.35 + 1.4 * {EASE}"},
    "Wisps": {"material": "MI_FX_Smoke", "rate": 8, "life": (1.0, 1.7), "wide": (30, 48), "tall": (36, 60), "at": "float3(4, 0, 16)", "tilt": 180, "drag": 0.5,
              "speed": f"{OUT} * rand(12.0) + float3(0, 0, 44.0 + rand(26.0))", "colour": f"{DIM_FIRE} * 0.45", "alpha": "0.5 * sin({age} * 3.14159)", "grow": f"0.6 + 0.9 * {EASE}",
              "behind": True},
}
#: THE SWORD'S AND WHAT ANY SKILL SHOWS THAT TAKES A FIRE, 2026-12-23.
#: THE SWORD'S BASIC ATTACK, made for 180 cm: a narrow bright line, level, and a few sparks. It is turned half round for the cut back.
FENCE = {
    "Edge": sweep(166.0, 0.82, 0.06, 0.09, 8.0, f"{FIRE} * 1.5 + 0.35", 30),
    "Heat": sweep(163.0, 0.8, 0.06, 0.11, 22.0, f"{DIM_FIRE} * 0.7", 26, behind=True),
    "Sparks": rising(torn(6, 166.0, 0.75, 0.06, 160.0, 320.0, material="MI_FX_Ember", life=(0.14, 0.3), wide=(4, 7), tall=(18, 36), drag=1.6,
                          colour=f"{FIRE} * (4.0 + rand(4.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "rand(40.0) - 20.0"),
}
#: ASHEN EDGE, at the blade's end while it lasts: grey flakes come off it and a few embers. The blade itself is ash (`M_FX_WeaponHeat`, `Ash`).
FLAKE = "lerp(float3(0.16, 0.155, 0.15), float3(0.42, 0.41, 0.4), rand(1.0))"
ASHES = {
    "Flakes": {"material": "MI_FX_Dust", "rate": 30, "life": (0.6, 1.3), "wide": (3, 7), "tall": (4, 9), "at": f"{OUT} * rand(9.0) + float3(0, 0, 8.0 - rand(36.0))", "tilt": 180,
               "speed": f"{OUT} * (8.0 + rand(26.0)) + float3(0, 0, 14.0 + rand(24.0))", "drag": 1.6, "falls": -70, "spin": 160, "colour": FLAKE,
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 9, "life": (0.5, 1.1), "wide": (3, 5), "tall": (8, 16), "at": f"{OUT} * rand(7.0) - float3(0, 0, rand(30.0))", "along": True,
               "speed": f"{OUT} * rand(20.0) + float3(0, 0, 26.0 + rand(60.0))", "drag": 0.8, "colour": f"{FIRE} * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Haze": {"material": "MI_FX_Smoke", "rate": 5, "life": (0.6, 1.1), "wide": (22, 40), "tall": (26, 48), "at": f"{OUT} * 5.0 - float3(0, 0, 10.0)", "tilt": 180, "drag": 0.5,
             "speed": "float3(5.0, 3.0, 30.0 + rand(22.0))", "colour": "float3(0.16, 0.155, 0.15)", "alpha": "0.3 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AN ENEMY'S FIRE IS TAKEN, made for a body of 180 cm: its flames bend over toward X, where the one stands who takes them, and only steam is left.
STEAM = "float3(0.4, 0.39, 0.38)"
TAKEN = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (120, 120), "tall": (150, 150), "at": "float3(8, 0, 10)", "follows": True,
              "colour": f"({FIRE} * 0.85 + 0.15) * 3.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Drawn": {"material": "MI_FX_FlameDeep", "burst": 20, "life": (0.18, 0.42), "wide": (18, 36), "tall": (60, 130), "follows": True, "along": True, "drag": 0.6,
              "at": f"{OUT} * (10.0 + rand(16.0)) + float3(0, 0, -60.0 + rand(120.0))", "speed": f"float3(380.0 + rand(420.0), 0.0, 20.0 + rand(60.0)) - {OUT} * (20.0 + rand(40.0))",
              "colour": f"{DIM_FIRE} * (0.4 + rand(0.3)) + {FIRE} * (0.45 + rand(0.35))", "alpha": "1.0 - {age}", "grow": "1.1 - 0.8 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 22, "life": (0.25, 0.55), "wide": (4, 7), "tall": (18, 42), "follows": True, "along": True, "drag": 0.7,
               "at": f"{OUT} * rand(24.0) + float3(0, 0, -50.0 + rand(110.0))", "speed": "float3(260.0 + rand(620.0), (rand(2.0) - 1.0) * 40.0, 20.0 + rand(90.0))",
               "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Steam": {"material": "MI_FX_Smoke", "burst": 7, "after": 0.07, "life": (0.5, 1.0), "wide": (50, 84), "tall": (60, 100), "tilt": 180, "drag": 0.7,
              "at": f"{OUT} * rand(20.0) + float3(0, 0, -40.0 + rand(90.0))", "speed": f"{OUT} * rand(20.0) + float3(0, 0, 50.0 + rand(60.0))", "colour": STEAM,
              "alpha": "0.45 * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}
#: QUENCH, made for 300 cm and a quarter circle: the cut, steam where it put the fires out, and a tenth of a second later the whole arc burns anew.
QUENCH = {
    "Cut": sweep(262.0, 0.785, 0.07, 0.1, 11.0, f"{DIM_FIRE} * 0.7 + {FIRE} * 0.35", 34),
    "Steam": rising(torn(16, 235.0, 0.75, 0.07, 50.0, 60.0, material="MI_FX_Smoke", life=(0.5, 0.95), wide=(70, 120), tall=(60, 105), tilt=180, drag=0.9, colour=STEAM,
                         alpha="0.5 * (1.0 - {age})", grow=f"0.45 + 0.8 * {EASE}", behind=True) | {"along": False}, "50.0 + rand(60.0)"),
    "Anew": fire_sweep(232.0, 0.785, 0.1, 0.3, (30, 58), (80, 150), f"{DIM_FIRE} * (0.45 + rand(0.35)) + {FIRE} * 0.3", 38, 90.0) | {"after": 0.1},
    "Edge": sweep(272.0, 0.785, 0.1, 0.15, 14.0, f"{FIRE} * 0.95", 34) | {"after": 0.1},
    "Licks": rising(torn(26, 235.0, 0.75, 0.1, 30.0, 40.0, material="MI_FX_FlameDeep", after=0.12, life=(0.3, 0.65), wide=(24, 46), tall=(56, 120), drag=1.8,
                         colour=f"{DIM_FIRE} * (0.4 + rand(0.4)) + {FIRE} * 0.35", alpha="1.0 - {age}", grow=f"0.4 + 0.75 * {EASE}"), "80.0 + rand(130.0)"),
    "Sparks": rising(torn(30, 262.0, 0.75, 0.1, 240.0, 260.0, material="MI_FX_Ember", after=0.1, life=(0.3, 0.7), wide=(4, 8), tall=(18, 40), drag=1.4, falls=-620,
                          colour=f"{FIRE} * (4.0 + rand(6.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "40.0 + rand(150.0)"),
}


def white_burst(after: float, many: float, wide: float) -> dict:
    """Where a fire that was put out bursts white, `wide` times as large as for one body."""
    return {
        "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": after, "life": (0.1, 0.1), "wide": (130 * wide, 130 * wide), "tall": (170 * wide, 170 * wide), "at": "float3(0, 0, 10)",
                  "colour": f"({FIRE} * 0.3 + 0.7) * 9.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
        "Light": {"light": 240.0 * wide, "burst": 1, "after": after, "life": (0.45, 0.45), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)",
                  "colour": f"({FIRE} * 0.6 + 0.35) * 22.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
        "White": {"material": "MI_FX_Flame", "burst": round(13 * many), "after": after, "life": (0.22, 0.48), "wide": (40, 74), "tall": (90, 170), "along": True, "drag": 3.4,
                  "at": f"{OUT} * rand(16.0) + float3(0, 0, -30.0 + rand(60.0))", "speed": f"({OUT} + float3(0, 0, rand(1.1) - 0.2)) * (240.0 + rand({360.0 * wide:.1f}))",
                  "colour": f"{FIRE} * 0.9 + 0.55", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
        "Rays": {"material": "MI_FX_Ember", "burst": round(12 * many), "after": after, "life": (0.12, 0.26), "wide": (8, 16), "tall": (90, 180), "along": True, "drag": 4.0,
                 "at": f"{OUT} * 14.0 + float3(0, 0, 10)", "speed": f"({OUT} + float3(0, 0, rand(1.4) - 0.4)) * (380.0 + rand({460.0 * wide:.1f}))",
                 "colour": f"({FIRE} * 0.45 + 0.55) * 8.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Sparks": {"material": "MI_FX_Ember", "burst": round(18 * many), "after": after, "life": (0.35, 0.9), "wide": (4, 8), "tall": (18, 40), "along": True, "drag": 1.3, "falls": -820,
                   "at": f"{OUT} * rand(20.0) + float3(0, 0, 10)", "speed": f"{OUT} * (90.0 + rand({330.0 * wide:.1f})) + float3(0, 0, 90.0 + rand(330.0))",
                   "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
        "Smoke": {"material": "MI_FX_Smoke", "burst": round(5 * many), "after": after + 0.1, "life": (0.6, 1.1), "wide": (80, 130), "tall": (80, 130), "tilt": 180, "drag": 0.8,
                  "at": f"{OUT} * rand(34.0) + float3(0, 0, rand(50.0))", "speed": f"{OUT} * 40.0 + float3(0, 0, 50.0 + rand(50.0))", "colour": f"{ASH} * 0.9",
                  "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    }


#: EXTINCTION, on each enemy whose fire goes out: a dark blink of a tenth of a second ON THAT BODY ONLY, never the screen's, and then it bursts white.
EXTINGUISH = {
    "Dark": {"material": "MI_FX_Smoke", "burst": 5, "life": (0.12, 0.16), "wide": (110, 150), "tall": (150, 200), "at": f"{OUT} * rand(12.0) + float3(0, 0, -26.0 + rand(52.0))", "tilt": 20,
             "colour": "float3(0.004, 0.003, 0.003)", "alpha": "1.0 - 0.6 * {age} * {age}", "grow": "1.05 - 0.45 * {age}"},
} | white_burst(0.11, 1.0, 1.0)
#: AND ALL OF THEM IN ONE ENEMY, its skill enchantment: one large burst, larger with every fire that flew there.
WHITEOUT = white_burst(0.12, 2.6, 2.2)
#: AND ON EVERYBODY EXTINCTION STRIKES, burning or not, at the same moment as those bursts: a small white one without a light of its own.
WHITEN = {name: spec for name, spec in white_burst(0.11, 0.45, 0.5).items() if name != "Light"}
#: FLASHPOINT'S WAY, made for 400 cm: the user crosses as a streak of sparks and not as fire.
DART = {
    "Thread": {"material": "MI_FX_Slash", "burst": 3, "life": (0.2, 0.32), "wide": (7, 16), "tall": (420, 430), "at": f"float3(200, {SIDE} * 6.0 * {BESIDE}, 0)", "speed": "float3(5, 0, 0)",
               "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.3 + 0.25", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 110, "life": (0.25, 0.7), "wide": (4, 8), "tall": (24, 60), "follows": True, "along": True, "size": THICK, "drag": 1.7, "falls": -420,
               "at": f"float3({ALONG} * 395.0, (rand(2.0) - 1.0) * 24.0 * {BESIDE}, (rand(2.0) - 1.0) * 40.0 * {BESIDE})",
               "speed": f"float3(140.0 + rand(320.0), {SIDE} * rand(70.0) * {BESIDE}, 20.0 + rand(90.0))", "colour": f"{FIRE} * (5.0 + rand(8.0))",
               "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
    "Dust": {"material": "MI_FX_Ember", "burst": 90, "life": (0.4, 1.0), "wide": (3, 5), "tall": (5, 11), "follows": True, "along": True, "size": THICK, "drag": 1.5,
             "at": f"float3({ALONG} * 395.0, (rand(2.0) - 1.0) * 30.0 * {BESIDE}, (rand(2.0) - 1.0) * 46.0 * {BESIDE})",
             "speed": f"float3(30.0 + rand(110.0), (rand(2.0) - 1.0) * 50.0 * {BESIDE}, 10.0 + rand(50.0))", "colour": f"{FIRE} * (3.0 + rand(6.0))",
             "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
}
#: AND WHERE IT ARRIVES, made for a radius of 300 cm: every flame there is sucked in to the middle and bursts out again round both of them.
INRUSH = {
    "In": {"material": "MI_FX_FlameDeep", "burst": 30, "life": (0.12, 0.15), "wide": (22, 40), "tall": (90, 170), "along": True, "at": f"{OUT} * (170.0 + rand(90.0)) + float3(0, 0, rand(60.0) - 30.0)",
           "speed": f"{OUT} * -1450.0", "colour": f"{DIM_FIRE} * 0.5 + {FIRE} * 0.4", "alpha": "min(1.0, {age} * 5.0)", "grow": "1.0 - 0.6 * {age}"},
    "Scorch": LAYER["Scorch"] | {"after": 0.13, "wide": (340, 340), "tall": (340, 340), "colour": f"{FIRE} * 0.6"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.12, "life": (0.1, 0.1), "wide": (170, 170), "tall": (140, 140), "at": "float3(0, 0, 0)",
              "colour": f"({FIRE} * 0.6 + 0.4) * 6.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}", "behind": True},
    "Light": {"light": 440.0, "burst": 1, "after": 0.12, "life": (0.5, 0.5), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)", "colour": f"{FIRE} * 14.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Out": {"material": "MI_FX_Flame", "burst": 34, "after": 0.12, "life": (0.28, 0.6), "wide": (46, 84), "tall": (100, 190), "along": True, "drag": 3.0,
            "at": f"{OUT} * 36.0 + float3(0, 0, rand(50.0) - 35.0)", "speed": f"{OUT} * (520.0 + rand(380.0)) + float3(0, 0, rand(120.0) - 10.0)",
            "colour": f"{FIRE} * (0.5 + rand(0.45))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 70, "after": 0.12, "life": (0.35, 0.95), "wide": (4, 9), "tall": (22, 50), "along": True, "drag": 1.3, "falls": -760,
               "at": f"{OUT} * 30.0", "speed": f"{OUT} * (180.0 + rand(560.0)) + float3(0, 0, 60.0 + rand(320.0))", "colour": f"{FIRE} * (5.0 + rand(8.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 12, "after": 0.24, "life": (0.6, 1.2), "wide": (110, 170), "tall": (90, 150), "tilt": 180, "drag": 0.9,
              "at": f"{OUT} * (90.0 + rand(110.0))", "speed": f"{OUT} * 60.0 + float3(0, 0, 40.0 + rand(50.0))", "colour": f"{ASH} * 0.9", "alpha": "0.55 * (1.0 - {age})",
              "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: TOUCH OFF, made for 400 cm: a spark that runs over the ground from the blade to each fire.
FUSE = {
    "Line": {"material": "MI_FX_Slash", "burst": 2, "life": (0.22, 0.3), "wide": (8, 16), "tall": (430, 430), "at": "float3(200, 0, 0) + " + on_the_floor("5.0"), "speed": "float3(5, 0, 0)",
             "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.4 + 0.2", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Char": {"material": "MI_FX_Scorch", "burst": 1, "life": (0.8, 0.9), "wide": (18, 24), "tall": (450, 450), "at": "float3(200, 0, 1)", "follows": True, "floor": True,
             "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 0.7", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 44, "life": (0.2, 0.55), "wide": (3, 6), "tall": (14, 32), "at": f"float3({ALONG} * 395.0, 0, 0) + " + on_the_floor("6.0"),
               "speed": f"float3(60.0 + rand(120.0), {SIDE} * (20.0 + rand(110.0)), 60.0 + rand(170.0))", "drag": 1.2, "falls": -620, "follows": True, "along": True, "size": THICK,
               "colour": f"{FIRE} * (5.0 + rand(8.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: AND EACH FIRE BURSTS, as `RUPTURE`, once the spark has had time to run there.
KINDLE = {name: spec | {"after": spec.get("after", 0.0) + 0.09} for name, spec in RUPTURE.items()}
#: AND EACH FIRE THROWN AWAY FROM THE USER, its skill enchantment, made for 600 cm: a cone of fire along X.
FAN_OUT = "float3(1.0, (rand(2.0) - 1.0) * 0.5, (rand(2.0) - 1.0) * 0.12)"
CONE_BURST = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (120, 120), "tall": (120, 120), "at": "float3(30, 0, 10)", "follows": True,
              "colour": f"({FIRE} * 0.65 + 0.35) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 380.0, "burst": 1, "life": (0.5, 0.5), "wide": (1, 1), "tall": (1, 1), "at": "float3(190, 0, 40)", "follows": True, "colour": f"{FIRE} * 13.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 46, "life": (0.3, 0.65), "wide": (50, 96), "tall": (120, 230), "follows": True, "along": True, "drag": 2.3,
             "at": "float3(20.0 + rand(40.0), 0, rand(40.0) - 20.0)", "speed": f"{FAN_OUT} * (420.0 + rand(1350.0))", "colour": f"{DIM_FIRE} * 0.3 + {FIRE} * (0.45 + rand(0.4))",
             "alpha": "1.0 - {age}", "grow": f"0.3 + 0.9 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 60, "life": (0.35, 0.9), "wide": (4, 9), "tall": (24, 54), "follows": True, "along": True, "drag": 1.4, "falls": -560,
               "at": "float3(20, 0, 10)", "speed": f"{FAN_OUT} * (400.0 + rand(1000.0)) + float3(0, 0, rand(180.0))", "colour": f"{FIRE} * (5.0 + rand(8.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 12, "after": 0.12, "life": (0.6, 1.2), "wide": (110, 180), "tall": (100, 160), "follows": True, "tilt": 180, "drag": 0.9,
              "at": "float3(150.0 + rand(330.0), (rand(2.0) - 1.0) * 110.0, 10.0)", "speed": "float3(60.0, 0.0, 40.0 + rand(50.0))", "colour": f"{ASH} * 0.9",
              "alpha": "0.55 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: FIRE THAT LEAPS FROM ONE ENEMY TO ANOTHER, made for 400 cm: a low bow of torn flame through the air, for any skill that spreads one.
BOW = f"sin({ALONG} * 3.14159) * 52.0"
LEAP = {
    "Flames": {"material": "MI_FX_FlameDeep", "burst": 34, "life": (0.2, 0.44), "wide": (14, 30), "tall": (52, 104), "follows": True, "along": True, "size": THICK, "drag": 1.6,
               "at": f"float3({ALONG} * 385.0, (rand(2.0) - 1.0) * 7.0 * {BESIDE}, {BOW})", "speed": f"float3(200.0 + rand(120.0), 0.0, cos({ALONG} * 3.14159) * 90.0)",
               "colour": f"{DIM_FIRE} * (0.4 + rand(0.3)) + {FIRE} * (0.4 + rand(0.3))", "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 36, "life": (0.3, 0.7), "wide": (3, 7), "tall": (16, 36), "follows": True, "along": True, "size": THICK, "drag": 1.3, "falls": -520,
               "at": f"float3({ALONG} * 390.0, 0.0, {BOW})", "speed": f"float3(110.0 + rand(160.0), {SIDE} * rand(80.0), rand(90.0))", "colour": f"{FIRE} * (4.0 + rand(7.0))",
               "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: THE STAFF'S, 2026-12-23. "Curses and summons burn differently from weapons": darker, redder fire with black smoke.
HELL = f"({DIM_FIRE} * (0.6 + rand(0.5)) + {FIRE} * 0.16)"


def darker(emitters: dict) -> dict:
    """The same burst in a curse's fire."""
    return {name: spec | {"colour": spec["colour"].replace(ASH, f"({SOOT})").replace(FIRE, f"({DIM_FIRE} * 1.5)")}
            | ({"material": "MI_FX_FlameDeep"} if spec.get("material") == "MI_FX_Flame" else {}) for name, spec in emitters.items()}


#: THE STAFF'S BASIC BALL, 34 cm across (at 22 it was a dot in the film of 2026-12-24): a closed dark coal and a thin trail. NO WHITE IN IT and no black smoke, because the Succubus' Soulfire has
#: both, and the player has to see whose shot it is.
COAL_BALL = {
    "Core": {"material": "MI_FX_Glow", "rate": 22, "life": (0.12, 0.2), "wide": (52, 58), "tall": (52, 58), "at": "float3(0, 0, 0)", "follows": True, "colour": f"{DIM_FIRE} * 2.6",
             "alpha": "sin({age} * 3.14159)", "grow": "0.95 + 0.1 * {age}"},
    "Rind": {"material": "MI_FX_FlameDeep", "rate": 130, "life": (0.14, 0.26), "wide": (18, 28), "tall": (34, 50), "follows": True, "along": True,
             "at": f"{OUT} * 10.0 + float3(0, 0, rand(20.0) - 10.0)", "speed": f"{SPUN} * 70.0 + float3(0, 0, rand(30.0) - 15.0)", "colour": f"{DIM_FIRE} * (0.7 + rand(0.5))",
             "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.3 * {age}"},
    "Light": {"light": 130.0, "rate": 12, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10)", "follows": True, "colour": f"{DIM_FIRE} * 8.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Embers": {"material": "MI_FX_Ember", "rate": 46, "life": (0.2, 0.5), "wide": (3, 5), "tall": (9, 20), "along": True, "drag": 1.0, "falls": -160, "at": f"{OUT} * rand(6.0)",
               "speed": f"{OUT} * rand(26.0) + float3(0, 0, rand(20.0))", "colour": f"({DIM_FIRE} * 0.7 + {FIRE} * 0.3) * (4.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Wisp": {"material": "MI_FX_Smoke", "rate": 26, "life": (0.3, 0.6), "wide": (18, 32), "tall": (20, 36), "tilt": 180, "at": f"{OUT} * rand(4.0)", "speed": "float3(0.0, 0.0, 12.0)",
             "colour": "float3(0.1, 0.095, 0.09)", "alpha": "0.45 * (1.0 - {age})", "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
}
#: AND IT GOES OUT WITH A SOFT PUFF, dark all through.
PUFF = {
    "Blink": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)", "colour": f"{DIM_FIRE} * 3.0",
              "alpha": "1.0 - 0.7 * {age}", "grow": "0.7 + 0.3 * {age}"},
    "Fire": {"material": "MI_FX_FlameDeep", "burst": 9, "life": (0.2, 0.4), "wide": (26, 44), "tall": (36, 66), "along": True, "drag": 3.6, "at": f"{OUT} * 8.0",
             "speed": f"({OUT} + float3(0, 0, rand(1.0) - 0.2)) * (90.0 + rand(130.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.45 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "burst": 12, "life": (0.3, 0.7), "wide": (3, 6), "tall": (9, 20), "along": True, "drag": 1.4, "falls": -480, "at": f"{OUT} * rand(8.0)",
               "speed": f"{OUT} * (30.0 + rand(130.0)) + float3(0, 0, 30.0 + rand(110.0))", "colour": f"({DIM_FIRE} * 0.7 + {FIRE} * 0.3) * (3.0 + rand(5.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 5, "after": 0.04, "life": (0.4, 0.75), "wide": (44, 72), "tall": (44, 72), "tilt": 180, "drag": 1.4, "at": f"{OUT} * rand(14.0)",
              "speed": f"{OUT} * 34.0 + float3(0, 0, 26.0 + rand(26.0))", "colour": SOOT, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
}
HELL_BITE = darker(BITE) | {
    "Smoke": {"material": "MI_FX_Smoke", "burst": 4, "after": 0.05, "life": (0.45, 0.85), "wide": (40, 66), "tall": (40, 70), "tilt": 180, "drag": 0.8,
              "at": f"{OUT} * rand(14.0) + float3(0, 0, 26.0)", "speed": f"{OUT} * 16.0 + float3(0, 0, 40.0 + rand(40.0))", "colour": SOOT, "alpha": "0.55 * (1.0 - {age})",
              "grow": f"0.45 + 0.9 * {EASE}", "behind": True}}
#: QUARRY, over the marked enemy for as long as it is hunted, made for a body of 180 cm: three burning claw marks that drip fire.
CLAWS_AT = "float3(0, 0, 134)"
CLAWS = {
    "Torn": {"material": "MI_FX_Claws", "burst": 1, "life": (0.45, 0.45), "wide": (118, 118), "tall": (128, 128), "at": CLAWS_AT, "follows": True, "colour": f"{DIM_FIRE} * 1.2 + {FIRE} * 0.7",
             "alpha": "1.0 - {age}", "grow": f"1.25 - 0.6 * {EASE}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (150, 150), "tall": (150, 150), "at": CLAWS_AT, "follows": True, "colour": f"{DIM_FIRE} * 4.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Marks": {"material": "MI_FX_Claws", "rate": 5, "life": (0.7, 0.9), "wide": (66, 68), "tall": (72, 74), "at": CLAWS_AT, "follows": True, "colour": f"{DIM_FIRE} * 1.0 + {FIRE} * 0.35",
              "alpha": "min(1.0, {age} * 5.0) * (1.0 - {age} * {age})", "grow": "0.99 + 0.03 * {age}"},
    "Drips": {"material": "MI_FX_Ember", "rate": 11, "life": (0.4, 0.8), "wide": (3, 5), "tall": (10, 22), "at": f"{CLAWS_AT} + {OUT} * rand(22.0) + float3(0, 0, rand(36.0) - 24.0)", "along": True,
              "follows": True, "speed": f"{OUT} * rand(10.0) + float3(0, 0, rand(16.0))", "falls": -300, "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (3.0 + rand(5.0))",
              "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 4, "life": (0.7, 1.2), "wide": (30, 50), "tall": (36, 58), "at": f"{CLAWS_AT} + {OUT} * rand(16.0)", "tilt": 180, "drag": 0.5,
              "speed": "float3(5.0, 3.0, 34.0 + rand(26.0))", "colour": SOOT, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AND THEY JUMP TO THE NEXT ONE as it dies, made for 400 cm: three lines side by side, high over the ground.
THIRD = f"(fmod({NUMBER}, 3.0) - 1.0)"
CLAW_JUMP = {
    "Three": {"material": "MI_FX_Slash", "burst": 3, "life": (0.34, 0.36), "wide": (15, 17), "tall": (420, 430), "at": f"float3(200, {THIRD} * 26.0 * {BESIDE}, 0) + float3(0, 0, 110.0) / {S}",
              "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.9 + {FIRE} * 0.5", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "burst": 36, "life": (0.3, 0.75), "wide": (3, 6), "tall": (14, 32), "follows": True, "along": True, "size": THICK, "drag": 1.4, "falls": -420,
               "at": f"float3({ALONG} * 395.0, {THIRD} * 26.0 * {BESIDE}, 0) + float3(0, 0, 110.0) / {S}", "speed": "float3(120.0 + rand(160.0), (rand(2.0) - 1.0) * 30.0, rand(60.0))",
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (4.0 + rand(5.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: AND ITS SKILL ENCHANTMENT, on each creature of the user's that is called to the prey, where it was and where it is: it goes up in embers, and comes out of them.
CINDERS = {
    "Blink": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (150, 150), "tall": (230, 230), "at": "float3(0, 0, 0)", "colour": f"{DIM_FIRE} * 3.0",
              "alpha": "1.0 - 0.7 * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "burst": 54, "life": (0.4, 1.0), "wide": (3, 7), "tall": (12, 30), "along": True, "drag": 0.9,
               "at": f"{OUT} * rand(32.0) + float3(0, 0, rand(160.0) - 80.0)", "speed": f"{SPUN} * (30.0 + rand(60.0)) + float3(0, 0, 70.0 + rand(190.0))",
               "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Licks": {"material": "MI_FX_FlameDeep", "burst": 14, "life": (0.2, 0.45), "wide": (20, 38), "tall": (60, 110), "drag": 1.2, "tilt": 12,
              "at": f"{OUT} * rand(26.0) + float3(0, 0, rand(130.0) - 75.0)", "speed": "float3(0.0, 0.0, 110.0 + rand(160.0))", "colour": HELL, "alpha": "1.0 - {age}",
              "grow": f"0.4 + 0.7 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 6, "after": 0.05, "life": (0.5, 0.95), "wide": (60, 96), "tall": (80, 130), "tilt": 180, "drag": 0.8,
              "at": f"{OUT} * rand(22.0) + float3(0, 0, rand(110.0) - 60.0)", "speed": "float3(0.0, 0.0, 50.0 + rand(50.0))", "colour": SOOT, "alpha": "0.5 * (1.0 - {age})",
              "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
}
#: COMPEL, made for 400 cm: a thin straight lance of dark fire, still for a moment and then eaten from the staff on, with soot falling off it.
HELL_LANCE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.1, 0.1), "wide": (90, 90), "tall": (90, 90), "at": "float3(12, 0, 0)", "follows": True, "size": THICK, "colour": f"{DIM_FIRE} * 5.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Core": {"material": "MI_FX_Slash", "burst": 2, "life": (0.3, 0.38), "wide": (9, 13), "tall": (430, 435), "at": "float3(200, 0, 0)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
             "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.1 + {DIM_FIRE} * 0.6", "alpha": HEAD, "grow": "1.0 - 0.3 * {age}"},
    "Sheath": {"material": "MI_FX_Slash", "burst": 2, "life": (0.36, 0.48), "wide": (30, 44), "tall": (425, 430), "at": "float3(200, 0, 0)", "speed": "float3(5, 0, 0)", "follows": True,
               "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.8", "alpha": HEAD, "grow": "1.0 - 0.4 * {age}", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "burst": 34, "life": (0.25, 0.55), "wide": (12, 24), "tall": (40, 86), "at": f"float3({ALONG} * 390.0, (rand(2.0) - 1.0) * 6.0 * {BESIDE}, 0.0)",
              "speed": "float3(110.0 + rand(120.0), (rand(2.0) - 1.0) * 14.0, 14.0 + rand(30.0))", "drag": 2.0, "follows": True, "along": True, "size": THICK, "colour": HELL,
              "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Drops": {"material": "MI_FX_Ember", "burst": 34, "life": (0.35, 0.8), "wide": (3, 6), "tall": (12, 28), "at": f"float3({ALONG} * 390.0, 0.0, -2.0)",
              "speed": f"float3(40.0 + rand(90.0), {SIDE} * rand(50.0), rand(40.0))", "drag": 1.0, "falls": -560, "follows": True, "along": True, "size": THICK,
              "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(5.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Soot": {"material": "MI_FX_Smoke", "burst": 16, "life": (0.5, 1.0), "wide": (30, 54), "tall": (30, 54), "at": f"float3({ALONG} * 390.0, 0.0, 4.0)", "speed": "float3(30.0, 0.0, 22.0 + rand(26.0))",
             "drag": 0.8, "follows": True, "tilt": 180, "size": THICK, "colour": SOOT, "alpha": f"{PASSED} * 0.6 * (1.0 - {{age}})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AND EACH CREATURE'S BLOW BY THAT ORDER, made for 400 cm: a thin thread from the creature, and the same fire where it lands.
OBEYS = {
    "Thread": {"material": "MI_FX_Slash", "burst": 2, "life": (0.16, 0.22), "wide": (7, 14), "tall": (400, 410), "at": "float3(200, 0, 0)", "speed": "float3(5, 0, 0)", "follows": True,
               "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 1.0 + {FIRE} * 0.25", "alpha": HEAD, "grow": "1.0 - 0.4 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.06, "life": (0.1, 0.1), "wide": (110, 110), "tall": (110, 110), "at": "float3(385, 0, 10)", "follows": True, "size": "1.0",
              "colour": f"{DIM_FIRE} * 5.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Spurt": {"material": "MI_FX_FlameDeep", "burst": 10, "after": 0.06, "life": (0.2, 0.42), "wide": (22, 42), "tall": (54, 96), "at": "float3(380, 0, 10)", "follows": True, "along": True,
              "size": "1.0", "speed": f"{CONE} * (130.0 + rand(210.0))", "drag": 3.2, "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 12, "after": 0.06, "life": (0.25, 0.55), "wide": (4, 7), "tall": (16, 34), "at": "float3(380, 0, 10)", "follows": True, "along": True,
               "size": "1.0", "speed": f"{CONE} * (80.0 + rand(300.0)) + float3(0, 0, rand(130.0))", "drag": 1.5, "falls": -700,
               "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: SUBJUGATE, made for a body of 180 cm: THREE CHAINS OF TEN LINKS, each leaning another way, that whip round the enemy one link after another.
LINK = f"fmod({NUMBER}, 30.0)"
LINK_RING = f"(floor({LINK} / 10.0) - 1.0)"
LINK_TURN = f"({LINK} * 0.628319 + {LINK_RING} * 0.9)"
LINK_LEANS = f"({LINK_RING} * 14.0 + 9.0)"


def links(reach: float) -> dict:
    """One link of the three chains, on a circle `reach` cm round the body, lying along the chain."""
    return {"material": "MI_FX_Chain", "follows": True, "along": True, "wide": (reach * 0.72, reach * 0.72), "tall": (reach * 0.68, reach * 0.68),
            "at": f"float3(cos({LINK_TURN}) * {reach}, sin({LINK_TURN}) * {reach}, {LINK_RING} * 44.0 + 6.0 + sin({LINK_TURN}) * {LINK_LEANS})",
            "speed": f"float3(-sin({LINK_TURN}) * {reach}, cos({LINK_TURN}) * {reach}, cos({LINK_TURN}) * {LINK_LEANS}) * 0.06"}


CHAINS = {
    "Links": links(43.0) | {"burst": 30, "life": (1.1, 1.15), "colour": f"{DIM_FIRE} * 1.1 + {FIRE} * 0.45",
                            "alpha": f"(Particles.Age < {LINK} * 0.008 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.12 - 0.12 * min(1.0, {age} * 4.0)"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.2, "life": (0.1, 0.1), "wide": (210, 210), "tall": (250, 250), "at": "float3(0, 0, 0)", "follows": True,
              "colour": f"{DIM_FIRE} * 5.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.5 * {age}", "behind": True},
    "Light": {"light": 240.0, "burst": 1, "after": 0.1, "life": (0.8, 0.8), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)", "follows": True, "colour": f"{DIM_FIRE} * 14.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Licks": {"material": "MI_FX_FlameDeep", "burst": 24, "after": 0.12, "life": (0.3, 0.75), "wide": (14, 28), "tall": (40, 84), "tilt": 14, "drag": 1.0,
              "at": f"{OUT} * 42.0 + float3(0, 0, floor(rand(3.0)) * 44.0 - 38.0)", "speed": f"{OUT} * rand(20.0) + float3(0, 0, 50.0 + rand(80.0))", "follows": True, "colour": HELL,
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 30, "after": 0.2, "life": (0.3, 0.8), "wide": (3, 7), "tall": (14, 32), "along": True, "drag": 1.3, "falls": -700,
               "at": f"{OUT} * 40.0 + float3(0, 0, rand(100.0) - 45.0)", "speed": f"{OUT} * (50.0 + rand(200.0)) + float3(0, 0, 30.0 + rand(140.0))",
               "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.15, "life": (0.7, 1.3), "wide": (60, 100), "tall": (70, 120), "tilt": 180, "drag": 0.6,
              "at": f"{OUT} * 30.0 + float3(0, 0, rand(90.0) - 40.0)", "speed": f"{OUT} * 14.0 + float3(0, 0, 40.0 + rand(40.0))", "colour": SOOT, "alpha": "0.55 * (1.0 - {age})",
              "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: AND ON ONE THAT NOW BELONGS TO THE PLAYER, for as long as it does: the same links half sunk into its skin. DARK while its old pack still takes it for
#: one of theirs (`FULL` 0), and glowing from then on.
THRALL = {
    "Links": links(33.0) | {"rate": 42, "life": (1.2, 1.6), "colour": f"lerp(float3(0.012, 0.009, 0.009), {DIM_FIRE} * 0.95 + {FIRE} * 0.3, {FULL})",
                            "alpha": "min(1.0, {age} * 5.0) * min(1.0, (1.0 - {age}) * 5.0)", "grow": "1.0 + 0.02 * {age}"},
    "Skin": {"material": "MI_FX_Glow", "rate": 4, "life": (0.7, 1.0), "wide": (96, 110), "tall": (150, 165), "at": "float3(0, 0, 0)", "follows": True, "colour": f"{DIM_FIRE} * 0.5",
             "alpha": f"{FULL} * sin({{age}} * 3.14159)", "grow": "0.95 + 0.1 * {age}", "behind": True},
    "Embers": {"material": "MI_FX_Ember", "rate": 7, "life": (0.6, 1.1), "wide": (3, 5), "tall": (8, 18), "along": True, "drag": 0.7,
               "at": f"{OUT} * 34.0 + float3(0, 0, rand(110.0) - 50.0)", "speed": f"{OUT} * rand(16.0) + float3(0, 0, 36.0 + rand(60.0))",
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (3.0 + rand(5.0))", "alpha": f"{FULL} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.6 * {age}"},
}
#: VESSELSTEP, at both ends of the trade, made for a radius of 300 cm: a narrow column of hellfire that hides who goes and who comes.
HELL_PILLAR = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (150, 150), "tall": (420, 420), "at": on_the_floor("130.0"), "colour": f"{DIM_FIRE} * 6.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Light": {"light": 420.0, "burst": 1, "life": (0.6, 0.6), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("120.0"), "colour": f"{DIM_FIRE} * 18.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    "Scorch": LAYER["Scorch"] | {"wide": (260, 260), "tall": (260, 260), "colour": f"{DIM_FIRE} * 1.2"},
    "Column": {"material": "MI_FX_FlameDeep", "burst": 74, "life": (0.3, 0.85), "wide": (50, 88), "tall": (150, 270), "along": True, "drag": 1.8, "at": f"{OUT} * rand(26.0) + "
               + on_the_floor("14.0 + rand(90.0)"), "speed": f"{OUT} * rand(8.0) + float3(0, 0, 260.0 + rand(620.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.4 + 0.75 * {EASE}"},
    "Skirt": {"material": "MI_FX_FlameDeep", "burst": 12, "life": (0.3, 0.55), "wide": (24, 56), "tall": (50, 120), "along": True, "drag": 3.0, "at": f"{OUT} * 50.0 + " + on_the_floor("24.0"),
              "speed": f"{OUT} * (200.0 + rand(260.0)) + float3(0, 0, 10.0 + rand(60.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.4 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 60, "life": (0.45, 1.1), "wide": (4, 8), "tall": (18, 42), "along": True, "drag": 1.0, "falls": -760, "at": f"{OUT} * rand(36.0) + "
               + on_the_floor("20.0"), "speed": f"{OUT} * (50.0 + rand(300.0)) + float3(0, 0, 240.0 + rand(560.0))", "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(7.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Soot": {"material": "MI_FX_Smoke", "burst": 16, "after": 0.1, "life": (0.8, 1.6), "wide": (80, 140), "tall": (110, 190), "tilt": 40, "drag": 0.5, "at": f"{OUT} * rand(56.0) + "
             + on_the_floor("70.0 + rand(130.0)"), "speed": "float3(14.0, 8.0, 70.0 + rand(80.0))", "colour": SOOT, "alpha": "0.7 * min(1.0, {age} * 6.0) * (1.0 - {age})",
             "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AND THE GROUND THAT BURNS THERE, made for a radius of 200 cm: low, dark, and smoking black.
HELL_GROUND = darker(burning(80, 16))
HELL_GROUND["Smoke"] |= {"rate": 12}
# FEW, OF VERY DIFFERENT SIZES, AND TWO IN THREE NEAR THE RIM: sixty tufts of one size stood evenly over the whole circle (the film of 2026-12-24).
HELL_GROUND["Flames"] |= {"rate": 46, "wide": (12, 54), "tall": (20, 96), "at": f"{OUT} * (190.0 * pow(rand(1.0), 0.22)) + float3(0, 0, 16.0)", "colour": f"{DIM_FIRE} * (0.4 + rand(0.9))"}
#: SUMMON IMP, out of the cleft it climbs out of, made for its 90 cm: a few flames, sparks and soot. The cleft itself, two meters long, is broken ground
#: (`Tear` in `generate_ground_looks.py`), and the imp's own hands are on its edge (the owner's rule of 2026-12-23: stone first, a thin deep glow).
SLIT = "float3((rand(2.0) - 1.0) * 74.0, (rand(2.0) - 1.0) * 5.0, 0.0) + "
TEAR = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (46, 46), "tall": (62, 62), "at": on_the_floor("4.0"), "colour": f"{FIRE} * 2.6",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Curtain": {"material": "MI_FX_FlameDeep", "burst": 16, "life": (0.25, 0.7), "wide": (14, 28), "tall": (36, 84), "tilt": 10, "drag": 1.2, "at": SLIT + on_the_floor("8.0"),
                "speed": "float3(0.0, 0.0, 60.0 + rand(150.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 34, "life": (0.4, 1.0), "wide": (3, 7), "tall": (14, 34), "along": True, "drag": 1.0, "falls": -620, "at": SLIT + on_the_floor("10.0"),
               "speed": f"{OUT} * rand(120.0) + float3(0, 0, 130.0 + rand(300.0))", "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
    "Soot": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.1, "life": (0.7, 1.4), "wide": (44, 76), "tall": (54, 96), "tilt": 180, "drag": 0.6, "at": SLIT + on_the_floor("30.0"),
             "speed": f"{OUT} * 14.0 + float3(0, 0, 50.0 + rand(50.0))", "colour": SOOT, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AND THROWN, its skill enchantment: the imp flies as a burning bundle, larger and more ragged than the staff's ball, and black smoke marks its way.
BUNDLE = {
    "Coat": {"material": "MI_FX_FlameDeep", "rate": 110, "life": (0.16, 0.34), "wide": (20, 40), "tall": (46, 86), "follows": True, "tilt": 180, "at": f"{OUT} * (10.0 + rand(18.0)) + float3(0, 0, rand(48.0) - 24.0)",
             "speed": f"{SPUN} * (60.0 + rand(90.0)) + float3(0, 0, 20.0 + rand(50.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.45 + 0.7 * {EASE}"},
    "Heart": {"material": "MI_FX_Glow", "rate": 16, "life": (0.14, 0.24), "wide": (90, 110), "tall": (90, 110), "at": "float3(0, 0, 0)", "follows": True, "colour": f"{DIM_FIRE} * 1.8",
              "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "rate": 80, "life": (0.3, 0.8), "wide": (4, 7), "tall": (14, 32), "along": True, "drag": 1.0, "falls": -520, "at": f"{OUT} * rand(26.0)",
               "speed": f"{OUT} * (20.0 + rand(110.0)) + float3(0, 0, rand(80.0))", "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Soot": {"material": "MI_FX_Smoke", "rate": 36, "life": (0.5, 1.0), "wide": (44, 80), "tall": (44, 80), "tilt": 180, "drag": 0.8, "at": f"{OUT} * rand(16.0)",
             "speed": f"{OUT} * rand(20.0) + float3(0, 0, 16.0 + rand(26.0))", "colour": SOOT, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.6 + 0.8 * {EASE}", "behind": True},
}
#: AND BURSTS WHERE IT LANDS, made for a radius of 250 cm as `RUPTURE` is.
HELL_BURST = darker(RUPTURE)
HELL_BURST["Light"] |= {"light": 480.0, "colour": f"{DIM_FIRE} * 20.0"}


#: THE WAND'S, THE WHIP'S AND THE AURA'S, 2026-12-23.
def along_a(curve, count: int, long_cm: float, wide: float, run: float, fades: float, colour: str, part: str = ALONG, **more) -> dict:
    """A stroke that runs along a bent line: `curve` says, for a place from 0 to 1, where that is in the effect's own space.

    It appears from its beginning to its end within `run` seconds and goes out the same way. Its thickness grows little with the scale."""
    ahead, back = curve(f"({part} + 0.02)"), curve(f"({part} - 0.02)")
    piece = long_cm / count * 5.0
    return {"material": "MI_FX_Slash", "burst": count, "life": (run + fades, run + fades + 0.02), "wide": (wide, wide * 1.15), "tall": (piece, piece), "at": curve(part),
            "speed": f"({ahead} - {back}) * 0.4", "follows": True, "along": True, "size": f"float2({THICK} * (1.15 - 0.6 * {part}), {S})", "colour": colour,
            "alpha": f"(Particles.Age < {part} * {run} ? 0.0 : 1.0) * saturate(1.0 - (Particles.Age - {run} - {part} * {fades} * 0.5) / {fades * 0.6:.4f}) * "
                     "(1.0 - 0.1 * {age})", "grow": "1.0 - 0.15 * {age}"} | more


#: THE WAND'S BASIC ATTACK: a thin fast spark of dark fire with a short thread of smoke.
SPARK = {
    "Head": {"material": "MI_FX_Ember", "rate": 60, "life": (0.05, 0.09), "wide": (9, 13), "tall": (54, 80), "at": "float3(-14.0 - rand(16.0), 0, 0)", "speed": "float3(20, 0, 0)",
             "follows": True, "along": True, "colour": f"{DIM_FIRE} * 4.0 + {FIRE} * 2.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Light": {"light": 130.0, "rate": 12, "life": (0.12, 0.12), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 8)", "follows": True, "colour": f"{DIM_FIRE} * 9.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Thread": {"material": "MI_FX_Smoke", "rate": 70, "life": (0.12, 0.26), "wide": (6, 11), "tall": (10, 18), "tilt": 180, "at": f"{OUT} * rand(2.0)", "speed": "float3(0.0, 0.0, 8.0)",
               "colour": SOOT, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.6 + 0.7 * {EASE}", "behind": True},
    "Embers": {"material": "MI_FX_Ember", "rate": 30, "life": (0.15, 0.35), "wide": (3, 4), "tall": (8, 16), "along": True, "falls": -200, "at": f"{OUT} * rand(3.0)",
               "speed": f"{OUT} * rand(30.0)", "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (3.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: AND ITS SMALL PRICK, on what it struck.
PRICK = {
    "Blink": {"material": "MI_FX_Glow", "burst": 1, "life": (0.05, 0.05), "wide": (52, 52), "tall": (52, 52), "at": "float3(0, 0, 30)", "colour": f"{DIM_FIRE} * 4.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 11, "life": (0.18, 0.42), "wide": (3, 6), "tall": (14, 30), "along": True, "drag": 1.8, "falls": -700,
               "at": f"{OUT} * rand(10.0) + float3(0, 0, 24.0 + rand(14.0))", "speed": f"{OUT} * (40.0 + rand(230.0)) + float3(0, 0, 20.0 + rand(170.0))",
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Wisp": {"material": "MI_FX_Smoke", "burst": 3, "after": 0.03, "life": (0.3, 0.55), "wide": (24, 38), "tall": (24, 40), "tilt": 180, "drag": 1.0,
             "at": f"{OUT} * rand(8.0) + float3(0, 0, 30.0)", "speed": f"{OUT} * 12.0 + float3(0, 0, 30.0 + rand(24.0))", "colour": SOOT, "alpha": "0.45 * (1.0 - {age})",
             "grow": f"0.45 + 0.8 * {EASE}", "behind": True},
}
#: A SIGN DRAWN IN THE AIR before the user, as a curse is laid. Made for a body of 180 cm.
SIGN_DRAWN = {
    "Sign": {"material": "MI_FX_Sign", "burst": 1, "life": (0.34, 0.34), "wide": (46, 46), "tall": (54, 54), "at": "float3(66, 0, 48)", "follows": True, "colour": f"{DIM_FIRE} * 1.4 + {FIRE} * 0.5",
             "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age} * {age})", "grow": f"0.7 + 0.4 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 12, "life": (0.2, 0.5), "wide": (3, 5), "tall": (10, 22), "follows": True, "along": True, "drag": 1.2, "falls": -420,
               "at": "float3(66.0, rand(40.0) - 20.0, 30.0 + rand(40.0))", "speed": f"{OUT} * rand(50.0) + float3(40.0, 0, 10.0 + rand(50.0))",
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: HEX OF CINDERS, on the hexed enemy, whose middle lies 20 cm under the place this is hung at: twelve burning letters turn round it, close on it in half a
#: second, and what stays are glowing flakes on its skin.
IN_THE_BODY = "float3(0, 0, -20)"
HEX = {
    "Letters": {"material": "MI_FX_SignRing", "burst": 1, "life": (0.62, 0.62), "wide": (300, 300), "tall": (300, 300), "at": f"{IN_THE_BODY} + float3(0, 0, 22)", "follows": True, "flat": True,
                "spin": 150, "colour": f"{DIM_FIRE} * 1.6 + {FIRE} * 0.7", "alpha": "min(1.0, {age} * 7.0) * (1.0 - pow({age}, 6.0))", "grow": "1.0 - 0.68 * {age} * {age}"},
    "Glow": {"material": "MI_FX_Glow", "burst": 1, "after": 0.52, "life": (0.16, 0.16), "wide": (150, 150), "tall": (210, 210), "at": IN_THE_BODY, "follows": True, "colour": f"{DIM_FIRE} * 4.0",
             "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Bursts": {"material": "MI_FX_Ember", "burst": 24, "after": 0.54, "life": (0.25, 0.6), "wide": (3, 6), "tall": (12, 26), "along": True, "drag": 1.6, "falls": -480,
               "at": f"{IN_THE_BODY} + {OUT} * 30.0 + float3(0, 0, rand(100.0) - 40.0)", "speed": f"{OUT} * (30.0 + rand(120.0)) + float3(0, 0, 20.0 + rand(90.0))", "follows": True,
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Flakes": {"material": "MI_FX_Chunk", "rate": 26, "life": (0.6, 1.1), "wide": (5, 10), "tall": (7, 14), "tilt": 180, "spin": 90, "follows": True, "drag": 0.8,
               "at": f"{IN_THE_BODY} + {OUT} * (30.0 + rand(6.0)) + float3(0, 0, rand(124.0) - 58.0)", "speed": f"{OUT} * rand(9.0) + float3(0, 0, 4.0 + rand(18.0))",
               "colour": BASALT, "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"},
    "Smoulder": {"material": "MI_FX_Smoke", "rate": 5, "life": (0.6, 1.1), "wide": (22, 38), "tall": (28, 48), "tilt": 180, "drag": 0.5, "at": f"{IN_THE_BODY} + {OUT} * 24.0 + float3(0, 0, rand(80.0) - 20.0)",
                 "speed": "float3(4.0, 3.0, 32.0 + rand(24.0))", "follows": True, "colour": SOOT, "alpha": "0.4 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: EACH TICK OF A HEXED ENEMY'S BURN SPLASHES, its skill enchantment, made for 400 cm: the letters flare, and one spark flies in a low bow to the other.
HEX_SPARK = {
    "Letters": {"material": "MI_FX_SignRing", "burst": 1, "life": (0.26, 0.26), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)", "follows": True, "flat": True, "size": "1.0", "spin": 120,
                "colour": f"{DIM_FIRE} * 1.4 + {FIRE} * 0.6", "alpha": "1.0 - {age} * {age}", "grow": f"0.8 + 0.35 * {EASE}"},
    "Spark": along_a(lambda a: f"float3({a} * 385.0, 0.0, 10.0 + sin({a} * 3.14159) * 44.0)", 18, 400.0, 9.0, 0.09, 0.08, f"{DIM_FIRE} * 1.2 + {FIRE} * 0.7"),
    "Embers": {"material": "MI_FX_Ember", "burst": 14, "life": (0.25, 0.55), "wide": (3, 5), "tall": (10, 22), "follows": True, "along": True, "size": THICK, "drag": 1.3, "falls": -420,
               "at": f"float3({ALONG} * 385.0, 0.0, 10.0 + sin({ALONG} * 3.14159) * 44.0)", "speed": f"float3(90.0 + rand(120.0), {SIDE} * rand(40.0), rand(50.0))",
               "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (4.0 + rand(5.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: MALEFICE: a thin, crooked bolt of dark fire. ITS TRAIL STAYS IN THE WORLD, so that a bolt that turns toward its enemy draws its bend.
CROOKED = {
    "Bolt": {"material": "MI_FX_Slash", "rate": 170, "life": (0.05, 0.09), "wide": (9, 15), "tall": (40, 66), "at": f"float3(-6.0 - {ALONG} * 120.0, (rand(2.0) - 1.0) * 9.0, (rand(2.0) - 1.0) * 9.0)",
             "speed": "float3(26.0, (rand(2.0) - 1.0) * 22.0, (rand(2.0) - 1.0) * 22.0)", "follows": True, "along": True, "size": f"{S} * (1.2 - 0.8 * {ALONG})",
             "colour": f"{DIM_FIRE} * 1.4 + {FIRE} * 0.5", "alpha": "0.75 - 0.3 * {age}", "grow": "1.0 - 0.2 * {age}"},
    "Head": {"material": "MI_FX_Glow", "rate": 26, "life": (0.08, 0.14), "wide": (32, 42), "tall": (32, 42), "at": "float3(-4, 0, 0)", "follows": True, "colour": f"{DIM_FIRE} * 4.0 + {FIRE} * 0.6",
             "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.3 * {age}"},
    "Light": {"light": 240.0, "rate": 12, "life": (0.14, 0.14), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10)", "follows": True, "colour": f"{DIM_FIRE} * 16.0",
              "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Trail": {"material": "MI_FX_FlameDeep", "rate": 150, "life": (0.16, 0.34), "wide": (9, 18), "tall": (18, 38), "tilt": 180, "drag": 1.0, "at": f"{OUT} * rand(7.0) + float3(0, 0, rand(10.0) - 5.0)",
              "speed": f"{OUT} * rand(24.0) + float3(0, 0, 14.0 + rand(20.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
    "Soot": {"material": "MI_FX_Smoke", "rate": 70, "life": (0.3, 0.65), "wide": (18, 32), "tall": (18, 34), "tilt": 180, "drag": 0.8, "at": f"{OUT} * rand(5.0)", "speed": "float3(0.0, 0.0, 18.0 + rand(16.0))",
             "colour": SOOT, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}


def thread(turns: float, wide: float):
    """Three threads that wind round one line and meet at both of its ends, 400 cm long."""
    third = f"(fmod({NUMBER}, 3.0) * 2.1)"
    return lambda a: (f"float3({a} * 390.0, sin({a} * {turns} + {third}) * sin({a} * 3.14159) * {wide} * {BESIDE}, "
                      f"cos({a} * {turns} + {third}) * sin({a} * 3.14159) * {wide} * {BESIDE} + 10.0)")


#: A CURSE GOES ON to another enemy, made for 400 cm: black threads that glow at the edge.
BLACK_THREAD = {
    "Edges": along_a(thread(8.0, 17.0), 60, 700.0, 17.0, 0.12, 0.3, f"{DIM_FIRE} * 1.3 + {FIRE} * 0.2", behind=True),
    "Threads": along_a(thread(8.0, 17.0), 72, 640.0, 11.0, 0.12, 0.34, "float3(0.012, 0.004, 0.004)", material="MI_FX_Ember"),
    "Embers": {"material": "MI_FX_Ember", "burst": 18, "life": (0.3, 0.7), "wide": (3, 5), "tall": (9, 20), "follows": True, "along": True, "size": THICK, "drag": 1.2, "falls": -260,
               "at": thread(8.0, 17.0)(ALONG), "speed": f"float3(30.0 + rand(60.0), {SIDE} * rand(24.0), rand(20.0))", "colour": f"({DIM_FIRE} * 0.7 + {FIRE} * 0.3) * (4.0 + rand(4.0))",
               "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
}
#: ANATHEMA DRAGS EVERYBODY TOGETHER, its skill enchantment, made for 400 cm: the same threads from where an enemy stood, which run in toward the end.
TIGHT = f"saturate((Particles.Age - {ALONG} * 0.26) / 0.05)"
THREADS_PULL = {
    "Edges": along_a(thread(5.0, 9.0), 60, 600.0, 15.0, 0.02, 0.4, f"{DIM_FIRE} * 1.5 + {FIRE} * 0.3", behind=True) | {"alpha": f"(1.0 - {TIGHT}) * (1.0 - 0.2 * {{age}})"},
    "Threads": along_a(thread(5.0, 9.0), 66, 420.0, 10.0, 0.02, 0.4, "float3(0.012, 0.004, 0.004)", material="MI_FX_Ember") | {"alpha": f"(1.0 - {TIGHT}) * (1.0 - 0.2 * {{age}})"},
    "Dust": {"material": "MI_FX_Smoke", "burst": 14, "life": (0.4, 0.8), "wide": (30, 54), "tall": (26, 46), "tilt": 180, "drag": 0.9, "follows": True, "size": THICK,
             "at": f"float3({ALONG} * 380.0, 0.0, 0.0) + " + on_the_floor("10.0"), "speed": f"float3(60.0, {SIDE} * rand(30.0), 20.0 + rand(26.0))", "colour": SOOT,
             "alpha": f"{PASSED} * 0.5 * (1.0 - {{age}})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
}
#: ANATHEMA, on each enemy it damns: one burning letter falls on it out of the air, and it burns where that struck.
BRAND_FALLS = 0.15
BRAND_FALL = {
    "Letter": {"material": "MI_FX_Sign", "burst": 1, "life": (BRAND_FALLS, BRAND_FALLS), "wide": (96, 96), "tall": (112, 112), "at": "float3(0, 0, 250)", "speed": "float3(0, 0, -1500)",
               "colour": f"{DIM_FIRE} * 1.8 + {FIRE} * 0.9", "alpha": "min(1.0, {age} * 6.0)", "grow": "1.0 - 0.3 * {age}"},
    "Tail": {"material": "MI_FX_FlameDeep", "burst": 16, "life": (0.14, 0.3), "wide": (22, 40), "tall": (70, 130), "at": f"{OUT} * rand(16.0) + float3(0, 0, 60.0 + rand(200.0))",
             "speed": "float3(0.0, 0.0, 60.0 + rand(60.0))", "colour": HELL, "alpha": "(Particles.Age < 0.05 ? 0.0 : 1.0) * (1.0 - {age})", "grow": "1.0 - 0.5 * {age}", "behind": True},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": BRAND_FALLS, "life": (0.12, 0.12), "wide": (210, 210), "tall": (210, 210), "at": "float3(0, 0, 24)", "colour": f"{DIM_FIRE} * 6.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Spurt": {"material": "MI_FX_FlameDeep", "burst": 14, "after": BRAND_FALLS, "life": (0.25, 0.5), "wide": (28, 50), "tall": (70, 130), "along": True, "drag": 3.2, "at": f"{OUT} * 10.0 + float3(0, 0, 20)",
              "speed": f"{OUT} * (120.0 + rand(200.0)) + float3(0, 0, 40.0 + rand(150.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 18, "after": BRAND_FALLS, "life": (0.3, 0.75), "wide": (4, 7), "tall": (16, 34), "along": True, "drag": 1.4, "falls": -760, "at": f"{OUT} * rand(14.0) + float3(0, 0, 24)",
               "speed": f"{OUT} * (60.0 + rand(280.0)) + float3(0, 0, 60.0 + rand(200.0))", "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 5, "after": BRAND_FALLS + 0.05, "life": (0.5, 0.95), "wide": (60, 96), "tall": (60, 100), "tilt": 180, "drag": 0.8, "at": f"{OUT} * rand(20.0) + float3(0, 0, 30)",
              "speed": f"{OUT} * 20.0 + float3(0, 0, 44.0 + rand(40.0))", "colour": SOOT, "alpha": "0.55 * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}
#: AND THE BRAND BURNS ON, small, OVER ITS HEAD for as long as it is damned: on its chest it would lie inside the body from most sides. ITS EYES ARE `MADNESS`, which every enemy has that is mad.
BRANDED = {
    "Brand": {"material": "MI_FX_Sign", "rate": 5, "life": (0.7, 0.9), "wide": (34, 36), "tall": (40, 42), "at": "float3(0, 0, 104)", "follows": True, "colour": f"{DIM_FIRE} * 1.5 + {FIRE} * 0.45",
              "alpha": "min(1.0, {age} * 5.0) * (1.0 - {age} * {age})", "grow": "0.98 + 0.04 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 9, "life": (0.4, 0.8), "wide": (3, 5), "tall": (9, 18), "at": f"{OUT} * (10.0 + rand(12.0)) + float3(0, 0, 84.0 + rand(28.0))", "along": True, "follows": True,
               "speed": f"{OUT} * rand(10.0) - float3(0, 0, 10.0 + rand(60.0))", "colour": f"({DIM_FIRE} * 0.7 + {FIRE} * 0.3) * (3.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 5, "life": (0.6, 1.1), "wide": (22, 38), "tall": (28, 48), "at": "float3(0, 0, 112)", "tilt": 180, "drag": 0.5, "speed": "float3(5.0, 3.0, 36.0 + rand(26.0))",
              "colour": SOOT, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: HOW HIGH ON A BODY, from 0 to 1, in another order than the way round: by ALONG both would go together, as a thread goes round a screw.
UP = f"frac({NUMBER} * 0.754878)"
#: FOUL WAKE, where the user stood: a shape of smoke, as high as the body, that sinks into low flames.
SMOKE_SHAPE = {
    "Shape": {"material": "MI_FX_Smoke", "burst": 26, "life": (0.5, 1.0), "wide": (42, 66), "tall": (50, 80), "tilt": 180, "drag": 0.6, "at": f"{OUT} * rand(20.0) + float3(0, 0, {UP} * 160.0 - 78.0)",
              "speed": f"{OUT} * (6.0 + rand(18.0)) - float3(0, 0, 40.0 + {UP} * 90.0)", "colour": f"{SOOT} + {DIM_FIRE} * 0.05", "alpha": "0.9 * (1.0 - {age} * {age})", "grow": f"0.75 + 0.45 * {EASE}"},
    "Glow": {"material": "MI_FX_FlameDeep", "burst": 14, "life": (0.3, 0.65), "wide": (20, 36), "tall": (50, 92), "tilt": 14, "drag": 0.8, "at": f"{OUT} * rand(18.0) + float3(0, 0, {UP} * 130.0 - 76.0)",
             "speed": f"{OUT} * rand(14.0) - float3(0, 0, 60.0 + rand(60.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
    "Spreads": {"material": "MI_FX_FlameDeep", "burst": 28, "after": 0.12, "life": (0.4, 0.85), "wide": (40, 70), "tall": (44, 84), "along": True, "drag": 3.6, "at": f"{OUT} * 20.0 + " + on_the_floor("14.0"),
                "speed": f"{OUT} * (260.0 + rand(520.0)) + float3(0, 0, 6.0 + rand(20.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Low": {"material": "MI_FX_Smoke", "burst": 12, "after": 0.1, "life": (0.7, 1.3), "wide": (80, 130), "tall": (50, 84), "tilt": 40, "drag": 2.2, "at": f"{OUT} * 24.0 + " + on_the_floor("18.0"),
            "speed": f"{OUT} * (120.0 + rand(260.0)) + float3(0, 0, 8.0 + rand(14.0))", "colour": SOOT, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    "Embers": {"material": "MI_FX_Ember", "burst": 26, "life": (0.4, 0.95), "wide": (3, 6), "tall": (10, 24), "along": True, "drag": 1.2, "falls": -260, "at": f"{OUT} * rand(24.0) + float3(0, 0, {UP} * 150.0 - 74.0)",
               "speed": f"{SPUN} * (20.0 + rand(60.0)) + float3(0, 0, rand(80.0))", "colour": f"({DIM_FIRE} * 0.6 + {FIRE} * 0.4) * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
}


def brighter(after: float, many: int, strong: float) -> dict:
    return {"material": "MI_FX_FlameDeep", "burst": many, "after": after, "life": (0.5, 0.9), "wide": (24, 42), "tall": (70, 130), "tilt": 14, "follows": True, "drag": 0.8,
            "at": f"{OUT} * (14.0 + rand(18.0)) + float3(0, 0, {UP} * 130.0 - 76.0)", "speed": f"{OUT} * rand(16.0) + float3(0, 0, 90.0 + rand(120.0))", "colour": f"{HELL} * {strong} + {FIRE} * {strong - 1.0:.2f}",
            "alpha": "1.0 - {age}", "grow": f"0.4 + 0.8 * {EASE}"}


#: THE SHAPE STANDS INSTEAD, its skill enchantment: a figure of embers (`FCataclysmSkillBodies::StandIn`) that burns brighter twice before its three seconds are over.
DECOY = {
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 26, "life": (0.3, 0.6), "wide": (18, 32), "tall": (46, 86), "tilt": 14, "follows": True, "drag": 0.8, "at": f"{OUT} * (16.0 + rand(16.0)) + float3(0, 0, rand(120.0) - 78.0)",
              "speed": f"{OUT} * rand(12.0) + float3(0, 0, 60.0 + rand(80.0))", "colour": HELL, "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 26, "life": (0.5, 1.0), "wide": (3, 6), "tall": (10, 24), "along": True, "follows": True, "drag": 0.8, "at": f"{OUT} * (18.0 + rand(18.0)) + float3(0, 0, rand(150.0) - 78.0)",
               "speed": f"{OUT} * rand(26.0) + float3(0, 0, 60.0 + rand(90.0))", "colour": f"({DIM_FIRE} * 0.5 + {FIRE} * 0.5) * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Brighter": brighter(1.1, 22, 1.2),
    "Brightest": brighter(2.2, 40, 1.5),
    "Smoke": {"material": "MI_FX_Smoke", "rate": 8, "life": (0.7, 1.2), "wide": (34, 58), "tall": (44, 74), "tilt": 180, "follows": True, "drag": 0.5, "at": f"{OUT} * 14.0 + float3(0, 0, 20.0 + rand(60.0))",
              "speed": "float3(5.0, 3.0, 44.0 + rand(34.0))", "colour": SOOT, "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: AND THE GROUND IT FLED burns low and dirty.
WAKE_GROUND = darker(burning(64, 12))
WAKE_GROUND["Flames"] = WAKE_GROUND["Flames"] | {"wide": (30, 54), "tall": (34, 66), "colour": f"{DIM_FIRE} * (0.7 + rand(0.5))"}
WAKE_GROUND["Smoke"] = WAKE_GROUND["Smoke"] | {"rate": 11, "alpha": "0.5 * sin({age} * 3.14159)"}


def whispered(a: str) -> str:
    """From the lips to the ear, so it lies higher than the middle of a body."""
    return f"float3({a} * 392.0, sin({a} * 11.0) * sin({a} * 3.14159) * 20.0 * {BESIDE}, 62.0 / {S} + cos({a} * 8.0) * sin({a} * 3.14159) * 13.0 * {BESIDE})"


#: WHISPER OF MADNESS, made for 400 cm: one thread of red smoke winds to the enemy's ear.
WHISPER = {
    "Thread": {"material": "MI_FX_Smoke", "burst": 74, "life": (0.55, 0.95), "wide": (11, 19), "tall": (15, 26), "tilt": 180, "follows": True, "size": THICK, "drag": 0.6, "at": whispered(ALONG),
               "speed": f"float3(22.0, {SIDE} * rand(5.0), 5.0 + rand(8.0))", "colour": f"{DIM_FIRE} * (1.1 + rand(0.7))", "alpha": f"(Particles.Age < {ALONG} * 0.22 ? 0.0 : 1.0) * 0.95 * (1.0 - {{age}})",
               "grow": f"0.6 + 1.1 * {EASE}"},
    "Core": along_a(whispered, 40, 430.0, 7.0, 0.22, 0.3, f"{DIM_FIRE} * 1.6 + {FIRE} * 0.25", material="MI_FX_Ember"),
    "Ear": {"material": "MI_FX_Glow", "burst": 1, "after": 0.22, "life": (0.2, 0.2), "wide": (54, 54), "tall": (54, 54), "at": f"float3(388.0, 0, 62.0 / {S})", "follows": True, "size": "1.0", "colour": f"{DIM_FIRE} * 4.0",
            "alpha": "sin({age} * 3.14159)", "grow": "0.7 + 0.5 * {age}"},
}


def lash(long_cm: float, bow: float):
    """The whip leaves the hand in a bow and comes down straight at its tip, `long_cm` away. `bow` is how far it bends."""
    return lambda a: (f"float3({a} * {long_cm}, (sin({a} * 3.14159) + 0.45 * sin({a} * 6.28319)) * {bow}, (sin({a} * 3.14159) - 0.35 * sin({a} * 6.28319)) * {bow * 0.7:.1f} + 14.0 * (1.0 - {a}))")


def snap(at: str, after: float, large: float) -> dict:
    """The bright crack at a lash's tip."""
    return {"Snap": {"material": "MI_FX_Glow", "burst": 1, "after": after, "life": (0.08, 0.08), "wide": (90 * large, 90 * large), "tall": (90 * large, 90 * large), "at": at, "follows": True, "size": THICK,
                     "colour": f"({FIRE} * 0.7 + 0.3) * 8.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
            "Rays": {"material": "MI_FX_Ember", "burst": round(9 * large), "after": after, "life": (0.1, 0.24), "wide": (4, 8), "tall": (26 * large, 60 * large), "at": at, "follows": True, "along": True, "size": THICK,
                     "speed": f"({OUT} + float3(0.5, 0, rand(1.2) - 0.3)) * (130.0 + rand({210.0 * large:.1f}))", "drag": 3.6, "colour": f"({FIRE} * 0.7 + 0.3) * 8.0", "alpha": "1.0 - {age} * {age}",
                     "grow": "1.0 - 0.6 * {age}"}}


#: THE BASIC ATTACK, made for 300 cm: a thin line of fire runs out along the bent lash, and one small snap at its end.
CRACK = {
    "Line": along_a(lash(292.0, 26.0), 30, 330.0, 8.0, 0.07, 0.1, f"{FIRE} * (0.9 + 0.8 * {ALONG}) + 0.15"),
    "Heat": along_a(lash(292.0, 26.0), 26, 330.0, 24.0, 0.07, 0.11, f"{DIM_FIRE} * 0.7", behind=True),
    "Sparks": {"material": "MI_FX_Ember", "burst": 9, "after": 0.07, "life": (0.2, 0.42), "wide": (3, 5), "tall": (10, 22), "at": "float3(288.0, 0, 0)", "follows": True, "along": True, "size": THICK, "drag": 1.4,
               "falls": -620, "speed": f"{OUT} * rand(110.0) + float3(50.0, 0, 20.0 + rand(90.0))", "colour": f"{FIRE} * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
} | snap("float3(290, 0, 0)", 0.07, 0.8)
#: SEARING LASH, made for 500 cm: longer, bent wider, brighter toward its tip, and what it leaves glows along the floor under it.
LONG = lash(488.0, 46.0)
LONG_LASH = {
    "Line": along_a(LONG, 48, 570.0, 15.0, 0.1, 0.22, f"{FIRE} * (0.7 + 1.5 * {ALONG}) + 0.35 * {ALONG}"),
    "Heat": along_a(LONG, 42, 570.0, 48.0, 0.1, 0.24, f"{DIM_FIRE} * (0.6 + 0.4 * {ALONG})", behind=True),
    "Licks": {"material": "MI_FX_FlameDeep", "burst": 46, "life": (0.25, 0.6), "wide": (16, 32), "tall": (44, 92), "at": LONG(ALONG), "speed": f"float3(90.0 + rand(110.0), {SIDE} * rand(50.0), 20.0 + rand(60.0))",
              "drag": 2.2, "follows": True, "along": True, "size": THICK, "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.35", "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": f"0.5 + 0.6 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 46, "life": (0.3, 0.8), "wide": (4, 8), "tall": (18, 40), "at": LONG(ALONG), "speed": f"float3(60.0 + rand(200.0), {SIDE} * (20.0 + rand(170.0)), 40.0 + rand(150.0))",
               "drag": 1.4, "falls": -640, "follows": True, "along": True, "size": THICK, "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Char": {"material": "MI_FX_Scorch", "burst": 1, "after": 0.06, "life": (0.9, 0.9), "wide": (34, 34), "tall": (520, 520), "at": "float3(250, 0, 1)", "follows": True, "floor": True, "size": f"float2({THICK}, {S})",
             "colour": f"{FIRE} * 0.7", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Light": {"light": 260.0, "burst": 1, "after": 0.06, "life": (0.35, 0.35), "wide": (1, 1), "tall": (1, 1), "at": "float3(430, 0, 40)", "follows": True, "colour": f"{FIRE} * 12.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
} | snap("float3(486, 0, 0)", 0.1, 1.7)
#: AND ON EACH ENEMY A GLOWING WELT, slanting across the side the lash came from.
WELT = {
    "Welt": {"material": "MI_FX_Slash", "burst": 2, "life": (0.5, 0.6), "wide": (9, 14), "tall": (86, 96), "at": "float3(-24, 0, 22)", "speed": "float3(0, 4, 3)", "follows": True, "along": True,
             "colour": f"{DIM_FIRE} * 1.0 + {FIRE} * 0.9", "alpha": "0.65 - 0.65 * {age} * {age}", "grow": "1.0 - 0.35 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.05, 0.05), "wide": (56, 56), "tall": (56, 56), "at": "float3(-20, 0, 26)", "follows": True, "colour": f"({FIRE} * 0.8 + 0.2) * 5.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Licks": {"material": "MI_FX_FlameDeep", "burst": 9, "after": 0.03, "life": (0.3, 0.6), "wide": (12, 22), "tall": (34, 64), "tilt": 14, "follows": True, "drag": 1.0,
              "at": f"float3(-24.0, {ALONG} * 60.0 - 30.0, {ALONG} * 45.0)", "speed": "float3(-6.0, 0.0, 40.0 + rand(60.0))", "colour": f"{DIM_FIRE} * (0.5 + rand(0.4)) + {FIRE} * 0.3", "alpha": "1.0 - {age}",
              "grow": f"0.4 + 0.7 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 16, "life": (0.25, 0.6), "wide": (3, 7), "tall": (16, 34), "follows": True, "along": True, "drag": 1.5, "falls": -760,
               "at": f"float3(-20.0, {ALONG} * 60.0 - 30.0, {ALONG} * 45.0)", "speed": f"{OUT} * (40.0 + rand(220.0)) + float3(0, 0, 40.0 + rand(170.0))", "colour": f"{FIRE} * (5.0 + rand(6.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: COIL OF EMBERS, round the user: two slow coils of the lash, knee high and chest high. BRIGHT FOR HALF A SECOND, then thin and dark with a glowing edge.
#: IN NO ORDER, or the band would be seen only on the side where its newest pieces are.
COIL_PART = ALONG
COIL_TURN = f"(frac({COIL_PART} * 2.0) * 5.6 + floor({COIL_PART} * 2.0) * 2.4 + {NUMBER} * 0.008)"


def coil(reach: float) -> dict:
    return {"follows": True, "along": True, "at": f"float3(cos({COIL_TURN}), sin({COIL_TURN}), 0.0) * {reach} + float3(0, 0, floor({COIL_PART} * 2.0) * 76.0 - 50.0 + frac({COIL_PART} * 2.0) * 17.0)",
            "speed": f"float3(-sin({COIL_TURN}), cos({COIL_TURN}), 0.06) * 36.0"}


COILS = {
    "Winds": coil(47.0) | {"material": "MI_FX_Ember", "burst": 54, "life": (0.45, 0.55), "wide": (12, 15), "tall": (38, 44), "colour": f"{FIRE} * 2.6 + 0.2",
                           "alpha": f"(Particles.Age < {COIL_PART} * 0.16 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.3 * {age}"},
    "Band": coil(47.0) | {"material": "MI_FX_Smoke", "rate": 108, "life": (0.45, 0.55), "wide": (13, 15), "tall": (40, 46), "colour": "float3(0.02, 0.012, 0.01)", "alpha": "0.9 * sin({age} * 3.14159)", "grow": "1.08 - 0.16 * {age}",
                          "behind": True},
    "Edge": coil(47.0) | {"material": "MI_FX_Ember", "rate": 108, "life": (0.45, 0.55), "wide": (6, 8), "tall": (34, 40), "colour": f"{DIM_FIRE} * 1.1 + {FIRE} * 0.35", "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.1 - 0.2 * {age}"},
    "Embers": {"material": "MI_FX_Ember", "rate": 10, "life": (0.4, 0.8), "wide": (3, 5), "tall": (9, 18), "along": True, "falls": -160, "at": f"{OUT} * 47.0 + float3(0, 0, floor(rand(2.0)) * 76.0 - 44.0)", "follows": True,
               "speed": f"{SPUN} * -20.0 + float3(0, 0, rand(20.0))", "colour": f"{FIRE} * (2.0 + rand(3.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: A COIL SNAPS OUT at whoever comes near and throws it away, made for 400 cm.
COIL_SNAP = {
    "Line": along_a(lash(385.0, 34.0), 34, 440.0, 13.0, 0.06, 0.16, f"{FIRE} * (0.9 + 0.9 * {ALONG}) + 0.2"),
    "Heat": along_a(lash(385.0, 34.0), 30, 440.0, 36.0, 0.06, 0.18, f"{DIM_FIRE} * 0.8", behind=True),
    "Sparks": {"material": "MI_FX_Ember", "burst": 20, "after": 0.05, "life": (0.25, 0.6), "wide": (4, 7), "tall": (18, 36), "at": "float3(375.0, 0, rand(50.0) - 20.0)", "follows": True, "along": True, "size": THICK,
               "speed": f"{CONE} * (180.0 + rand(320.0))", "drag": 1.7, "falls": -560, "colour": f"{FIRE} * (5.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
} | snap("float3(380, 0, 0)", 0.06, 1.2)
#: A COIL CLOSES ROUND A SHOT and throws it back, its skill enchantment: a small ring of the lash pulls tight where that was.
SMALL_TURN = f"({ALONG} * 6.28319)"
COIL_CATCH = {
    "Loop": {"material": "MI_FX_Ember", "burst": 26, "life": (0.2, 0.24), "wide": (9, 12), "tall": (26, 30), "follows": True, "along": True, "at": f"float3(0.0, cos({SMALL_TURN}) * 40.0, sin({SMALL_TURN}) * 40.0)",
             "speed": f"float3(0.0, -cos({SMALL_TURN}) * 130.0 - sin({SMALL_TURN}) * 90.0, -sin({SMALL_TURN}) * 130.0 + cos({SMALL_TURN}) * 90.0)", "colour": f"{FIRE} * 2.4 + 0.25",
             "alpha": f"(Particles.Age < {ALONG} * 0.05 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.4 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.14, "life": (0.1, 0.1), "wide": (130, 130), "tall": (130, 130), "at": "float3(0, 0, 0)", "colour": f"({FIRE} * 0.7 + 0.3) * 6.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Thrown": {"material": "MI_FX_FlameDeep", "burst": 12, "after": 0.14, "life": (0.2, 0.42), "wide": (18, 34), "tall": (60, 110), "follows": True, "along": True, "at": "float3(6, 0, 0)",
               "speed": f"{CONE} * (240.0 + rand(420.0))", "drag": 2.6, "colour": f"{DIM_FIRE} * 0.4 + {FIRE} * (0.5 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
}
#: THE GATHERING, made for 1000 cm, on each enemy it drags in: a burning cord from where that stood, which is pulled in toward the end within a third of a second.
CORD_IN = f"saturate(1.0 - (Particles.Age - {ALONG} * 0.3) / 0.05)"
HAUL_CORD = {
    "Cord": {"material": "MI_FX_Slash", "burst": 46, "life": (0.42, 0.42), "wide": (11, 13), "tall": (90, 90), "at": f"float3({ALONG} * 980.0, sin({ALONG} * 3.14159) * 22.0 * {BESIDE}, 6.0)", "speed": "float3(5, 0, 0)",
             "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{FIRE} * 1.5 + 0.2", "alpha": f"{CORD_IN} * (1.0 - 0.3 * {{age}})", "grow": "1.0 - 0.1 * {age}"},
    "Heat": {"material": "MI_FX_Slash", "burst": 38, "life": (0.42, 0.42), "wide": (32, 42), "tall": (110, 110), "at": f"float3({ALONG} * 980.0, sin({ALONG} * 3.14159) * 22.0 * {BESIDE}, 6.0)", "speed": "float3(5, 0, 0)",
             "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * 0.8", "alpha": f"{CORD_IN} * (1.0 - 0.3 * {{age}})", "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Skid": {"material": "MI_FX_Ember", "burst": 40, "life": (0.3, 0.75), "wide": (3, 7), "tall": (14, 32), "at": f"float3({ALONG} * 960.0, 0, 0) + " + on_the_floor("8.0"), "follows": True, "along": True, "size": THICK,
             "speed": f"float3(60.0 + rand(120.0), {SIDE} * rand(80.0), 30.0 + rand(110.0))", "drag": 1.3, "falls": -560, "colour": f"{FIRE} * (4.0 + rand(6.0))",
             "alpha": f"(Particles.Age < {ALONG} * 0.25 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.7 * {age}"},
    "Dust": {"material": "MI_FX_Smoke", "burst": 12, "life": (0.5, 0.95), "wide": (44, 74), "tall": (36, 60), "at": f"float3({ALONG} * 940.0, 0, 0) + " + on_the_floor("16.0"), "follows": True, "tilt": 180, "size": THICK,
             "speed": "float3(50.0, 0.0, 20.0 + rand(26.0))", "drag": 0.9, "colour": f"{ASH} * 0.8", "alpha": f"(Particles.Age < {ALONG} * 0.25 ? 0.0 : 1.0) * 0.5 * (1.0 - {{age}})", "grow": f"0.5 + 0.8 * {EASE}",
             "behind": True},
}
#: AND THE HEAP THEY LIE IN, for the two seconds before they can rise: low flames in their midst and smoke over them. NO HIGHER THAN THE KNEE, because they are to be struck there.
HEAP = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": 0.26, "life": (0.12, 0.12), "wide": (170, 170), "tall": (100, 100), "at": on_the_floor("50.0"), "colour": f"({FIRE} * 0.7 + 0.3) * 6.0",
              "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Light": {"light": 440.0, "burst": 1, "after": 0.26, "life": (0.7, 0.7), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("90.0"), "colour": f"{FIRE} * 14.0", "alpha": "(1.0 - {age}) * (1.0 - {age})",
              "grow": "1.0 - 0.1 * {age}"},
    "Burst": {"material": "MI_FX_Flame", "burst": 30, "after": 0.26, "life": (0.35, 0.75), "wide": (50, 90), "tall": (90, 170), "along": True, "drag": 3.4, "at": f"{OUT} * (30.0 + rand(60.0)) + " + on_the_floor("12.0"),
              "speed": f"{OUT} * (180.0 + rand(260.0)) + float3(0, 0, 30.0 + rand(110.0))", "colour": f"{DIM_FIRE} * 0.3 + {FIRE} * (0.5 + rand(0.4))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Low": {"material": "MI_FX_FlameDeep", "burst": 56, "after": 0.3, "life": (0.5, 1.9), "wide": (26, 48), "tall": (36, 70), "tilt": 14, "at": f"{OUT} * (170.0 * sqrt(rand(1.0))) + " + on_the_floor("12.0"),
            "speed": "float3(0.0, 0.0, 10.0 + rand(24.0))", "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.3", "alpha": "1.0 - {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 20, "after": 0.35, "life": (1.0, 2.0), "wide": (90, 150), "tall": (90, 150), "tilt": 180, "drag": 0.5, "at": f"{OUT} * (150.0 * sqrt(rand(1.0))) + " + on_the_floor("50.0"),
              "speed": f"{OUT} * rand(14.0) + float3(0, 0, 40.0 + rand(50.0))", "colour": f"{ASH} * 0.8", "alpha": "0.42 * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
    "Scorch": LAYER["Scorch"] | {"after": 0.26, "life": (2.2, 2.2), "wide": (360, 360), "tall": (360, 360), "colour": f"{FIRE} * 0.6"},
}
#: REEL, made for 1000 cm: the whip bites into the ground at the far end, and its taut burning line gets shorter from the hand on as the user is pulled along it.
REEL_AT = f"float3({ALONG} * 985.0, 0.0, 0.0) + lerp(float3(0, 0, 14), {on_the_floor('6.0')}, {ALONG})"
REEL_LINE = {
    "Line": {"material": "MI_FX_Slash", "burst": 46, "life": (0.34, 0.34), "wide": (8, 9), "tall": (90, 90), "at": REEL_AT, "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2(1.0, {S})",
             "colour": f"{FIRE} * 1.9 + 0.3", "alpha": CORD_COOLS, "grow": "1.0 - 0.1 * {age}"},
    "Heat": {"material": "MI_FX_Slash", "burst": 38, "life": (0.34, 0.34), "wide": (26, 34), "tall": (110, 110), "at": REEL_AT, "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2(1.0, {S})",
             "colour": f"{DIM_FIRE} * 0.8", "alpha": CORD_COOLS, "grow": "1.0 - 0.1 * {age}", "behind": True},
    "Bite": {"material": "MI_FX_Glow", "burst": 1, "after": 0.05, "life": (0.1, 0.1), "wide": (130, 130), "tall": (130, 130), "at": "float3(985, 0, 0) + " + on_the_floor("16.0"), "follows": True, "size": "1.0",
             "colour": f"({FIRE} * 0.7 + 0.3) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 34, "after": 0.05, "life": (0.3, 0.8), "wide": (4, 8), "tall": (18, 42), "at": "float3(980, 0, 0) + " + on_the_floor("10.0"), "follows": True, "along": True, "size": "1.0",
               "speed": f"({OUT} * (70.0 + rand(230.0)) + float3(-60.0, 0, 90.0 + rand(260.0))) / {S}", "drag": 1.3, "falls": -760, "colour": f"{FIRE} * (5.0 + rand(7.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.7 * {age}"},
    "Scorch": {"material": "MI_FX_Scorch", "burst": 1, "after": 0.05, "life": (1.4, 1.4), "wide": (120, 120), "tall": (120, 120), "at": "float3(985, 0, 1)", "follows": True, "floor": True, "size": "1.0", "colour": FIRE,
               "alpha": "1.0 - {age}", "grow": f"0.75 + 0.25 * {EASE}", "behind": True},
}
#: TETHER, made for 400 cm, for as long as it holds two enemies: a chain that hangs between them. IT TIGHTENS AND GLOWS WHITE as one pulls away: `User.Strength`.
TETHER_LINKS = 22.0
TETHER_PART = f"((fmod({NUMBER}, {TETHER_LINKS}) + 0.5) / {TETHER_LINKS})"
SLACK = f"(1.0 - {FULL})"


def hangs(a: str) -> str:
    return f"float3({a} * 400.0, 0.0, -58.0 * 4.0 * {a} * (1.0 - {a}) * {SLACK})"


TETHER = {
    "Links": {"material": "MI_FX_Chain", "rate": 132, "life": (0.4, 0.42), "wide": (17, 17), "tall": (27, 27), "at": hangs(TETHER_PART), "speed": f"float3(4.0, 0.0, -2.3 * (1.0 - 2.0 * {TETHER_PART}) * {SLACK})",
              "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"lerp({DIM_FIRE} * 1.3 + {FIRE} * 0.55, {FIRE} * 0.9 + 1.1, {FULL} * {FULL})",
              "alpha": "min(1.0, {age} * 5.0) * (1.0 - pow({age}, 4.0))", "grow": "1.01 - 0.02 * {age}"},
    "Heat": {"material": "MI_FX_Glow", "rate": 40, "life": (0.4, 0.5), "wide": (34, 44), "tall": (66, 74), "at": hangs(ALONG), "speed": f"float3(4.0, 0.0, -2.3 * (1.0 - 2.0 * {ALONG}) * {SLACK})", "follows": True,
             "along": True, "size": f"float2({THICK}, {S})", "colour": f"{DIM_FIRE} * (0.8 + 1.8 * {FULL})", "alpha": "sin({age} * 3.14159)", "grow": "1.05 - 0.1 * {age}", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 34, "life": (0.25, 0.5), "wide": (10, 19), "tall": (26, 50), "at": hangs(ALONG), "speed": "float3(0.0, 0.0, 26.0 + rand(40.0))", "follows": True, "tilt": 14, "size": THICK,
              "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.3", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Drips": {"material": "MI_FX_Ember", "rate": 22, "life": (0.35, 0.7), "wide": (3, 5), "tall": (10, 22), "at": hangs(ALONG), "speed": f"{OUT} * rand(14.0)", "falls": -420, "along": True, "follows": True, "size": THICK,
              "colour": f"{FIRE} * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: AND THE LASH'S TIP AS IT FLIES THERE.
LASH_TIP = {
    "Tip": {"material": "MI_FX_Slash", "rate": 90, "life": (0.06, 0.1), "wide": (12, 18), "tall": (90, 130), "at": "float3(-46.0, (rand(2.0) - 1.0) * 5.0, (rand(2.0) - 1.0) * 5.0)", "speed": "float3(30, 0, 0)", "follows": True,
            "along": True, "colour": f"{FIRE} * 1.4 + 0.2", "alpha": "0.7 - 0.2 * {age}", "grow": "1.0 - 0.3 * {age}"},
    "Light": {"light": 200.0, "rate": 12, "life": (0.14, 0.14), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10)", "follows": True, "colour": f"{FIRE} * 9.0", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    "Line": {"material": "MI_FX_FlameDeep", "rate": 130, "life": (0.14, 0.26), "wide": (8, 14), "tall": (24, 44), "tilt": 20, "at": f"{OUT} * rand(4.0)", "speed": "float3(0.0, 0.0, 10.0 + rand(14.0))",
             "colour": f"{DIM_FIRE} * (0.6 + rand(0.4)) + {FIRE} * 0.35", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 50, "life": (0.2, 0.45), "wide": (3, 6), "tall": (12, 26), "along": True, "falls": -320, "at": f"{OUT} * rand(4.0)", "speed": f"{OUT} * rand(60.0) + float3(0, 0, rand(30.0))",
               "colour": f"{FIRE} * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: CONFLAGRATION, made for 400 cm, for as long as the aura is on: what stands on A RING OF BURNT GROUND AND NOT OF FLAME. The owner on the first one, 2026-12-24:
#: "way too orange": 170 flames a second closed it to one even band. Five places glow at a time, with two to four dark flames up to the ankle on each of the
#: four youngest and a thin smoke over them. NO LIGHT, and nothing spins. Knee high in all sixteen places for half a second as it is lit.
SMALL_FIRE = f"({DIM_FIRE} * (0.6 + rand(0.35)) + {FIRE} * 0.14)"
RING_GLOWS, RING_BURNING = burnt_places.CONFLAGRATION
RING_FLAMES, RING_SMOKES = 22, 7
HELL_RING = {
    "Lit": {"material": "MI_FX_FlameLow", "burst": 48, "life": (0.3, 0.5), "wide": (24, 40), "tall": (34, 74), "at": burnt_places.at_in_hlsl(NUMBER, "rand(56.0) - 28.0") + " + " + on_the_floor("18.0"),
            "speed": "float3(0.0, 0.0, 14.0 + rand(24.0))", "tilt": 12, "size": THICK, "follows": True, "colour": SMALL_FIRE, "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Flames": {"material": "MI_FX_FlameLow", "rate": RING_FLAMES, "life": (0.5, 0.7), "wide": (20, 32), "tall": (26, 56), "at": on_a_glow(RING_FLAMES, RING_GLOWS, RING_BURNING, 20.0, 12.0) + on_the_floor("12.0"),
               "speed": "float3(0.0, 0.0, 6.0 + rand(10.0))", "tilt": 14, "size": THICK, "follows": True, "colour": SMALL_FIRE, "alpha": BURNS_AWAY, "grow": f"0.7 + 0.4 * {EASE}"},
    "Under": low_smoke(RING_SMOKES, RING_GLOWS, RING_BURNING, 1.0),
    "Smoke": thin_smoke(RING_SMOKES, RING_GLOWS, RING_BURNING, 1.0),
}
#: AND AT THE FEET OF WHOEVER STANDS IN IT: the same dark fire, a few small flames, because thirty may stand there.
AT_THE_FEET = f"{OUT} * (18.0 + rand(20.0)) + "
INSIDE = {
    "Flames": {"material": "MI_FX_FlameLow", "rate": 9, "life": (0.3, 0.55), "wide": (18, 26), "tall": (28, 44), "at": AT_THE_FEET + on_the_floor("12.0"), "speed": "float3(0.0, 0.0, 14.0 + rand(20.0))", "tilt": 12,
               "follows": True, "colour": SMALL_FIRE, "alpha": BURNS_AWAY, "grow": f"0.4 + 0.7 * {EASE}", "behind": True},
    "Tips": {"material": "MI_FX_Smoke", "rate": 4, "life": (0.4, 0.7), "wide": (18, 28), "tall": (22, 34), "at": AT_THE_FEET + on_the_floor("28.0"), "speed": "float3(3.0, 2.0, 30.0 + rand(20.0))", "tilt": 180, "drag": 0.6,
             "follows": True, "colour": SOOT, "alpha": "0.5 * sin({age} * 3.14159)", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}


#: NO LEAVES (the coordinating session on the game's pictures of 2026-12-31): "where the old soft spot of 20 to 60 cm was scattered by the dozen, the
#: new simulated puff reads as dead leaves flying about". A simulated puff has a torn edge and folds, and drawn small it is a scrap. So an emitter that
#: wears one (`CLOUDS`) and whose pictures are smaller than `MASS_BELOW` cm becomes FEWER, LARGER pictures over the same area: `MASS_TIMES` as large, at
#: least `MASS_SIZES[0]` and at most `MASS_SIZES[1]` cm; the number down with the square of that, but never under half of what a row of them needs, so
#: that each still overlaps its neighbours by half; thinner by what that leaves too many; and lifted by a part of what it grew, so that its body
#: stays where the small one's was and is not under the floor. A mass has one body and a torn edge.
#: ONLY FINE SINGLE THINGS STAY SMALL, under `FINE_BELOW` cm: flakes, grains and threads.
CLOUDS = ("MI_FX_Dust", "MI_FX_Smoke", "MI_Death_Dust")
MASS_BELOW, FINE_BELOW, MASS_TIMES, MASS_SIZES, MASS_TALLEST = 90.0, 20.0, 2.4, (100.0, 220.0), 330.0
#: THE COVER RULE comes after it (`tools/effect_cover.py`): what is scattered lies over itself as one body, at least `effect_cover.LEAST`. A mass
#: is first made larger, then its place narrower, then more of them; what still stands apart is kept in `NOT_COVERED` and done by hand.
#: NOTHING STAYS SMALL any more: Haymaker's `Pressed` and `Beaten` were kept as the film of 2026-12-31 showed them, and the coordinating session no
#: longer excepts them. WHAT KEEPS ITS OWN OPACITY, each with its reason:
KEPT_OPAQUE = {
    ("NS_AshCloud_Demonic", "Core"): "accepted as it is on 2026-12-31: the cloud IS the one who walks in it, and hides him",
    ("NS_AshCloud_Demonic", "Wake"): "accepted with it on 2026-12-31",
}
#: WHAT IS PLACED BY HAND, picture by picture, and is left as it is by every rule:
BY_HAND = {("NS_War_Stakes_Grown", "Puffs"): "eight pictures along the ring of the stakes that grew",
           ("NS_War_Cleft", "Sides"): "a torn wall along each side of the crack, highest over its middle",
           ("NS_War_Sword_Dust", "Dust"): "six torn pictures over each other along the outer half of the Sword's band, under its slivers",
           **{("NS_War_Fan", f"Arc{n}"): "a torn front of a roar, unevenly far out" for n in (1, 2, 3, 4)},
           ("NS_Death_Dust_Ball", "Body"): "the ball itself, whole in its first picture", ("NS_Death_Dust_Ball", "Ball"): "the ball itself, for as long as it flies"}
#: What the cover rule could not make hold, by effect and emitter, with what was found. `python tools/effect_cover.py` prints it for every script.
NOT_COVERED: dict = {}
#: THE EFFECTS THAT KEEP FEWER, LARGER CLOUDS (`massed`), by name: each was accepted with them by the coordinating session on the game's pictures
#: (2026-12-31), and what was accepted is not changed unseen. EVERY OTHER EFFECT HAS NO SMALL CLOUD (`one_cloud`, below) since the run that made
#: every effect again; until then lists held the effects each rule had been shown on, because `build()` refuses to go on while a made effect is
#: older than its settings.
MASSED = ("NS_War_Haymaker", "NS_War_Crash", "NS_War_Sword_Bites", "NS_Slam_Demonic", "NS_Collapse_Demonic", "NS_Plunge_Demonic", "NS_AshCloud_Demonic")


#: THERE IS NO SMALL CLOUD (the coordinating session on the game's pictures, 2026-12-31). A simulated cloud drawn smaller than 1.2 m "reads as
#: popcorn", fewer and larger ones (`massed`) were clouds of a metre that stood alone, a soft blurred puff in their place was "round blurred
#: spots: that is `T_FX_Soft` again", and ONE picture of the wall standing alone "reads as a lump cut out with scissors". So an emitter of clouds
#: (`CLOUDS`) whose pictures are smaller than `ONE_CLOUD_BELOW` cm becomes ONE CLOUD OVER THE SAME PLACE OUT OF SEVERAL PICTURES: `ONE_CLOUD_COUNT`
#: of the wall's, `ONE_CLOUD_SIZES` cm, half over each other, each thin (`ONE_CLOUD_COVERS`), unlike the others in turn, size and start (within
#: `ONE_CLOUD_STARTS` s), and short (gone after `ONE_CLOUD_GONE`: a light blow, a heavy one). THE PLACE DECIDES, not the single picture: "Forty
#: clouds of 0.4 m scattered over 3 m are one cloud of 3 m broken into crumbs" (`effect_cover.place_across`). WHERE THE WHOLE PLACE IS UNDER
#: `NO_PLACE_BELOW` cm (a stab, a jab, a bullet, a fist, a shot that strikes) THERE IS NO CLOUD: only sparks, chips and drops. A STREAM (a fire's
#: smoke, what trails behind a shot) covers a way that its numbers do not say, so it keeps a cloud however small its place works out: as many
#: pictures alive at once. The fine single things under `FINE_BELOW` cm stay as they are, AND SO DOES A JOLT: dust that jumps for the first
#: three pictures of a blow and is gone within `JOLT_AT_MOST` s is the blow's first moment and no cloud that stands.
ONE_CLOUD_BELOW, NO_PLACE_BELOW, ONE_CLOUD_SIZES, ONE_CLOUD_COVERS, ONE_CLOUD_GONE, JOLT_AT_MOST = 120.0, 120.0, (120, 180), (0.15, 0.25), (0.45, 0.7), 0.12
ONE_CLOUD_COUNT, ONE_CLOUD_STARTS = (3, 5), 0.08
#: HOW MUCH ONE PICTURE OF SUCH A CLOUD COVERS, and from when: each begins at its own moment within `ONE_CLOUD_STARTS` s.
ONE_CLOUD_SHOWS = (f"(Particles.Age < frac({NUMBER} * 0.37) * {ONE_CLOUD_STARTS} ? 0.0 : "
                   f"({ONE_CLOUD_COVERS[0]} + {ONE_CLOUD_COVERS[1] - ONE_CLOUD_COVERS[0]:.2f} * frac({NUMBER} * 0.7548777)))")


def one_cloud(spec: dict) -> dict | None:
    """The same emitter as one cloud over the same place, None where the place is too small for a cloud, and itself where it is no small cloud."""
    if spec.get("material") not in CLOUDS or not FINE_BELOW <= sum(spec["wide"]) / 2 < ONE_CLOUD_BELOW or spec["life"][1] <= JOLT_AT_MOST:
        return spec
    try:
        across = effect_cover.place_across(spec)
    except effect_cover.NotWorkedOut:
        across = None
    if across is not None and across < NO_PLACE_BELOW and spec.get("burst"):
        return None
    # HALF OVER EACH OTHER: one picture for every half of a picture's width that the place is across.
    least, most = ONE_CLOUD_COUNT
    pictures = min(max(round((across or 0.0) / (sum(ONE_CLOUD_SIZES) / 4)), least), most)
    if not spec.get("burst"):
        # A STREAM that kept forty alive at once drew a trail behind something that flies: a tenth as many, so that the way stays covered.
        pictures = max(pictures, min(round(spec["rate"] * sum(spec["life"]) / 2 / 10.0), most))
    gone = ONE_CLOUD_GONE[1] if spec["life"][1] > 0.6 else ONE_CLOUD_GONE[0]
    shape = min(max(sum(spec["tall"]) / sum(spec["wide"]), 0.6), 1.0)
    made = spec | {"wide": ONE_CLOUD_SIZES, "tall": tuple(round(one * shape) for one in ONE_CLOUD_SIZES), "life": (gone, gone),
                   "alpha": f"{ONE_CLOUD_SHOWS} * (1.0 - {{age}} * {{age}})", "grow": f"0.7 + 0.4 * {EASE}"}
    made |= {"burst": pictures} if spec.get("burst") else {"rate": round(pictures / gone, 1)}
    if not (spec.get("floor") or spec.get("flat") or "plane" in spec):
        # LIFTED by a part of what it grew, so that its body stays where the small one's was and is not under the floor. EACH TURNED ANOTHER WAY.
        made["at"] = f"{spec['at']} + float3(0.0, 0.0, {0.3 * (sum(ONE_CLOUD_SIZES) - sum(spec['wide'])) / 2:.1f})"
        if not spec.get("along"):
            made["tilt"] = max(spec.get("tilt", 0), 35)
    return made


#: WHAT A WIDE PLACE GETS INSTEAD OF THREE TO FIVE PICTURES (the coordinating session on the pictures of all 377 effects, 2026-12-31: five pictures over a
#: place of 5 to 17 m were "single lumps", and over a way "a row of dots"). FROM `WIDE_PLACE` cm on, what the place IS decides (`matter_of`):
#: A BLOW, something heavy lands, bursts or splits, so stones or splinters fly with it: the recipe of every ground blow (`thrown_dust`).
#: A WAVE, nothing heavy lands (a hem, a voice, a gust, the wind of a jump): one low torn front that runs outward (`one_wave`).
#: AN ARC of a swing: the same pictures along the arc, each when the blade has passed. A TRAIL: one thin streak along the way (`one_trail`).
#: A STREAM: as many alive as its place needs, and behind something that MOVES one for every piece of the WAY (`by_the_metre`).
WIDE_PLACE = 250.0
#: WHAT AN EFFECT'S CLOUDS ARE where the numbers do not say it, by name. Everything else is sorted by its own numbers.
IS_A_WAVE = ("NS_Death_Choir", "NS_War_Jump", "NS_Death_Ridge_Line", "NS_Death_Sweeps", "NS_Death_Jumps", "NS_Death_Device_Pull", "NS_War_Device_Pull",
             "NS_Death_Wheel")
#: THE LINE NAMES DUST, SO THE EFFECT HAS SOME (the owner approved those lines on 2026-12-23; the coordinating session, 2026-12-31: "the effect follows the
#: line"). One soft pinch at a place under `NO_PLACE_BELOW`, by effect and emitter, with the words of `docs/Skill_Looks.md` that name it.
A_PINCH = {
    ("NS_Death_Stab", "Pinch"): "a pinch of dust where it lands", ("NS_Death_Nick", "Dust"): "grey dust falls from the cut",
    ("NS_Death_Cut", "Dust"): "grey dust falls from the cut", ("NS_Death_Sword_Cut", "Dust"): "fine dust falls from it",
    ("NS_Death_Hew", "Dust"): "dry dust falls from it", ("NS_Death_Knuckles", "Burst"): "Grey dust jumps from the knuckles",
    ("NS_Death_Butt", "Puff"): "a puff of grey dust at the butt of the spear", ("NS_Death_Splinter_Breaks", "Dust"): "it breaks to dust",
    ("NS_Death_Snap", "Dust"): "its tip snaps and sheds bone dust", ("NS_Death_Bolt_Strikes", "Dust"): "dust falls where it strikes",
    ("NS_Death_Ball_Falls", "Dust"): "Where it lands it falls apart", ("NS_Puff_Demonic", "Smoke"): "it goes out with a soft puff",
    ("NS_War_Jab_Air", "Jet"): "A short jet of dust along the thrust",
}
#: Its pictures: three, half over each other, each 0.38 to 0.5 opaque (at 0.2 to 0.3 nothing of
#: three was seen on the floor whose hue they have), begun within 0.05 s, gone after 0.4 s. A jet is six along 1.2 m.
PINCH_WIDE, PINCH_COVERS, PINCH_GONE = (35, 60), (0.38, 0.5), (0.35, 0.4)
#: SEEN TOO LITTLE OR TOO MUCH in the game's pictures of that rule (the coordinating session, 2026-12-31): dust at the knuckles and at the butt was
#: faint, and the splinter's and the bolt's were a star. How much each picture covers, and of the bolt's there are two.
PINCH_OF_ITS_OWN = {"NS_Death_Knuckles": (0.5, 0.6), "NS_Death_Butt": (0.5, 0.6), "NS_Death_Splinter_Breaks": (0.25, 0.35)}
PINCH_OF_TWO = ("NS_Death_Bolt_Strikes",)
#: WAVES THE GAME DRAWS MUCH LARGER than they are made, by how many times: the noose of a whip closes from 12 m on. Their pictures grow less than the ring.
PLAYED_LARGER = {"NS_Death_Sweeps": 12.0, "NS_Death_Jumps": 4.0}
#: Judged right on those pictures and left as the night made them: heavy blows and fire.
STAYS_ONE_CLOUD = ("NS_Thump_Demonic", "NS_War_Device_Burst", "NS_Ridge_Demonic", "NS_RidgeRing_Demonic", "NS_War_Clay", "NS_Death_Barrow", "NS_Death_Dust_Runs",
                   "NS_Death_Rag", "NS_War_Punch", "NS_Way_Demonic", "NS_HellPillar_Demonic", "NS_Low_Demonic", "NS_Splash_Demonic", "NS_War_Gore", ("NS_War_Upheaved", "Stands"))
#: TWICE AS THICK AS THE OTHERS THAT STAY ONE CLOUD: beside the pictures from before the night the blood's dark mist was gone, and the burst of grave dust
#: that runs ahead of a fist was hardly seen (2026-12-31).
CLOUD_THICKER = ("NS_War_Gore", "NS_Death_Dust_Runs")
#: A WAVE'S PICTURES: as long along the wave and as high as the coordinating session said, each at most 0.3 opaque, 0.6 to 1.4 times as large as the middle
#: one, half over the next: one for every `WAVE_EVERY` cm of the ring, `WAVE_MANY` of them. NEVER A CLOSED RING: `WAVE_OPEN` of its circle stays open
#: and at one place it is thin. It is at its edge at `WAVE_THERE` s and gone at `WAVE_GONE`.
WAVE_WIDE, WAVE_TALL, WAVE_EVERY, WAVE_MANY, WAVE_OPEN, WAVE_THERE, WAVE_GONE, WAVE_COVERS = (80, 130), (44, 64), 40.0, (12, 64), 75.0 / 360.0, 0.4, 0.55, 0.3
#: A TRAIL'S PICTURES, one for every `TRAIL_EVERY` cm of a way of `TRAIL_PLAYED` cm, which is as long as most are played; gone `TRAIL_GONE` s after what
#: leaves it has passed. BEHIND SOMETHING THAT MOVES: small ones, and larger ones where the trail was of larger ones.
TRAIL_WIDE, TRAIL_LARGER, TRAIL_EVERY, TRAIL_PLAYED, TRAIL_GONE, TRAIL_COVERS, TRAIL_ALIVE = (60, 90), (90, 130), 32.0, 1000.0, 0.45, (0.15, 0.25), 22
#: THICKER BY SO MUCH: dark smoke, which at a quarter was not seen on the dark floor at all, and what is so fast that its pictures lie only half over each other.
TRAIL_SMOKE, TRAIL_FAST, TRAIL_FASTEST = 2.0, 1.7, (120, 160)
#: Smoke and ash hang longer than dust.
TRAIL_SMOKE_GONE = 0.75
#: WHICH OF THESE a picture is, by its sizes: none of them is a small cloud, for they lie over each other and are one body.
KINDS = {(35, 60): "pinch", WAVE_WIDE: "wave", WAVE_TALL: "wave", TRAIL_WIDE: "trail", TRAIL_LARGER: "trail", TRAIL_FASTEST: "trail", (74, 137): "arc", (38, 70): "arc"}
#: The dust along a straight front, a bar of wind, covers a little more than a wave round a wide place: it is one thin row, seen for a third of a second.
ROW_COVERS = 0.42
#: THE DUST ALONG A BLADE'S ARC LIES ALONG THE ARC (the coordinating session on the game's pictures, 2026-12-31: single tufts at even steps, every one
#: turned outward). One picture for every `ARC_EVERY` cm, up to `ARC_NOISE` cm off its place, `ARC_LONG` along the arc and `ARC_LOW` across it, each
#: `ARC_COVERS` opaque at most. ONE OR TWO REAL GAPS, two where the arc is longer than `ARC_TWO_GAPS`: `ARC_GAP` cm of free floor, for which two middles stand
#: that far apart and `ARC_SEEN` more, which is how much of a picture is seen.
ARC_EVERY, ARC_NOISE, ARC_LONG, ARC_LOW, ARC_COVERS, ARC_GAP, ARC_TWO_GAPS, ARC_SEEN, ARC_MANY = 28.0, 12.0, (74, 137), (38, 70), 0.34, (40.0, 60.0), 700.0, 80.0, (5, 64)
#: HALF AS MUCH FOR THE SMOKE behind an arc of fire: at 28 cm two to three pictures lie over each other, and before the night there was next to none of it.
ARC_SMOKE = 0.17
#: A wave that covers more than the others and is not thin a third of the way round: the wheel of bolts was seen on one side only (2026-12-31).
WAVE_OF_ITS_OWN = {"NS_Death_Wheel": 0.4}
#: THE RECIPE'S DUST, FEWER OF IT: with one for every 25 cm the ring of earth lay under a cloud, and the mine's was a closed ring, so one side of it is open.
THROWN_FEWER, THROWN_OPEN = {"NS_Death_Hands_Out": 6, "NS_War_Mine": 8}, ("NS_War_Mine",)
#: Behind a thrown axe and a thrown sword the dust was hardly seen on the cobbles, though they are slower than `TRAIL_FAST` asks.
TRAIL_THICKER = ("NS_War_Saw", "NS_War_Gash")
#: HOW FAST WHAT CARRIES A STREAM MOVES IN THE GAME, in cm a second, for every effect that is carried. The shot tool shows it at rest, so a picture of it
#: does not show the gaps: at 4 pictures a second a thrown axe left one lump every four metres. A shot has its row's own `Speed`, a charge its range over
#: its duration, and one without a duration its range over 0.3 s (`UCataclysmMovementSkill::LeapSeconds`); a walk is 6 m a second.
MOVES = {
    "NS_Skid_Demonic": 4000.0, "NS_Lance_Demonic": 4000.0, "NS_Comet_Demonic": 3000.0, "NS_Wedge_Demonic": 2000.0, "NS_Bulwark_Demonic": 950.0,
    "NS_Blood_Demonic": 1400.0, "NS_CoalBall_Demonic": 2400.0, "NS_Bundle_Demonic": 1400.0, "NS_Crooked_Demonic": 2600.0,
    "NS_Death_Flakes": 1400.0, "NS_Death_Sheds": 950.0, "NS_Death_Dust_Ball": 2400.0, "NS_Death_Marrow": 2400.0, "NS_Death_Lance_Dust": 2400.0,
    "NS_Death_Runs_Off": 600.0, "NS_Death_Follows": 600.0, "NS_Death_Whirls": 600.0,
    "NS_War_Saw": 1800.0, "NS_War_Gash": 1800.0, "NS_War_Crumbles": 1400.0, "NS_War_Ploughs": 3000.0, "NS_War_Furrow": 1000.0, "NS_War_Gallop": 2700.0,
    "NS_War_Slides": 1400.0, "NS_War_Point_Drags": 600.0, "NS_War_Drags": 400.0,
    "NS_Soulfire_Flight": 1200.0, "NS_Mortar_Flight": 1400.0, "NS_Abomination_Runs": 1500.0,
}
#: What makes a picture wait until the blade or the runner has passed it, at the start of an emitter's `alpha`.
WAITS = re.compile(r"^\(+(.+?) \? 0\.0 : ")


def opened(text: str, name: str, count: int) -> str:
    """A setting whose pictures stood all round a blow, with `WAVE_OPEN` of the circle left free, on a side worked out of the effect's name."""
    part = f"((fmod({NUMBER}, {count}.0) + 0.2 + 0.6 * frac({NUMBER} * 0.7548777)) / {count}.0)"
    return text.replace(ROUND, f"({part} * {2 * math.pi * (1.0 - WAVE_OPEN):.3f} + {sum(map(ord, name)) % 63 / 10.0})")


def one_arc(name: str, spec: dict) -> dict:
    """The dust along a blade's arc: pictures that lie along it, at uneven steps, with one or two real gaps, and that go the way of the blade together."""
    angle = float(re.search(r"cos\(\(\(0\.5 - .+?\) \* ([\d.]+)\)", str(spec["at"]))[1])
    # HOW FAR OUT IT LIES, AND HOW FAST IT GOES along the arc and outward, in the middle of what its settings throw.
    chance, far, along, outward, rises = random.Random(1), 0.0, 0.0, 0.0, 0.0
    for number in range(200):
        place = effect_cover.worked_out(spec["at"], number, chance)
        goes = effect_cover.worked_out(spec["speed"], number, chance)
        out = math.hypot(place.x, place.y)
        far += out / 200
        along += (goes.x * place.y - goes.y * place.x) / out / 200
        outward += (goes.x * place.x + goes.y * place.y) / out / 200
        rises += goes.z / 200
    turns = along > outward
    if turns:
        # A PICTURE IS TURNED TO ITS FLIGHT, and what flies outward as fast as along the arc stood across it.
        outward = min(outward, 0.25 * along)
    long = angle * far
    gaps = 2 if long > ARC_TWO_GAPS else 1
    turn = sum(map(ord, name)) % 10 / 10.0
    wide = [ARC_SEEN + ARC_GAP[0] + (ARC_GAP[1] - ARC_GAP[0]) * one - ARC_EVERY for one in (turn, 1.0 - turn)][:gaps]
    count = min(max(round((long - sum(wide)) / ARC_EVERY), ARC_MANY[0]), ARC_MANY[1])
    nth = f"fmod({NUMBER}, {count}.0)"
    after = [round(count * (first + 0.14 * turn)) for first in ((0.22, 0.6) if gaps == 2 else (0.4,))]
    jumps = "".join(f" + floor(({nth} + {count - one}.0) / {count}.0) * {gap:.1f}" for one, gap in zip(after, wide, strict=True))
    part = f"(({nth} * {ARC_EVERY} + {ARC_EVERY / 2} + (2.0 * frac({NUMBER} * {NUMBER} * 0.2360680) - 1.0) * {ARC_NOISE}{jumps}) / {count * ARC_EVERY + sum(wide):.1f})"
    drag, life = float(spec.get("drag", 0.0)), sum(spec["life"]) / 2

    def gone(seconds: float) -> float:
        return (1.0 - math.exp(-drag * seconds)) / drag if drag else seconds

    faster = min(max(gone(0.8 * life) / gone(WAVE_THERE), 1.0), 2.5)
    stands = f"((0.5 - {part}) * {angle:.4f})"
    # NOUGHT HAS NO SIGN HERE: what cancels out to nearly nothing came out as "-0.0" on Windows and as "0.0" on GitHub's Linux, and an effect's
    # mark (`tools/effect_settings.py`) then said it was older than its settings there.
    along_it, out_of_it = round(along * faster, 1) + 0.0, round(outward * faster, 1) + 0.0
    # TOGETHER, or the quick ones would close the gaps.
    speed = (f"(float3(sin({stands}), -cos({stands}), 0.0) * {along_it:.1f} + float3(cos({stands}), sin({stands}), 0.0) * {out_of_it:.1f}) "
             f"* (0.9 + 0.2 * frac({NUMBER} * 0.6180340)) + float3(0.0, 0.0, {min(max(rises, -10.0), 25.0):.1f})")
    shows = f"(Particles.Age < frac({NUMBER} * 0.37) * 0.1 ? 0.0 : {ARC_SMOKE if spec['material'] == 'MI_FX_Smoke' else ARC_COVERS} * (0.6 + 0.4 * frac({NUMBER} * 0.5698403)))"
    waits = WAITS.match(spec["alpha"])
    if waits:
        shows = f"({waits[1].replace(ALONG, part)} ? 0.0 : {shows})"
    return {k: v for k, v in spec.items() if k != "falls"} | {
        "burst": count, "life": (WAVE_GONE - 0.07, WAVE_GONE), "wide": ARC_LOW if turns else ARC_LONG, "tall": ARC_LONG if turns else ARC_LOW, "along": True,
        "speed": speed, "at": f"{str(spec['at']).replace(ALONG, part)} + float3(0.0, 0.0, {0.25 * sum(ARC_LOW) / 2:.1f})",
        "alpha": f"{shows} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": f"0.6 + 0.6 * {EASE}", "behind": True}


def one_wave(name: str, spec: dict, across: float) -> dict:
    """One low torn front in place of the clouds of a wide place. Where its pictures lay all round, they lie over a part of the circle, unevenly."""
    ring = ROUND in str(spec.get("at", "")) and "cos(((" not in str(spec["at"])
    long, narrow = max(effect_cover.spread(spec))
    way = math.pi * across * (1.0 - WAVE_OPEN) if ring else 1.75 * long
    way *= PLAYED_LARGER.get(name, 1.0) ** 0.6
    count = min(max(round(way / WAVE_EVERY), WAVE_MANY[0]), WAVE_MANY[1])
    if not ring:
        count = min(max(count, 5), max(spec["burst"], 5))
    nth = f"fmod({NUMBER}, {count}.0)"
    waits = WAITS.match(spec["alpha"])
    thin = "1.0"
    made = dict(spec)
    if ring:
        # WHERE IT IS OPEN is the effect's own, worked out of its name, so that two of them are not open on the same side.
        turn = sum(map(ord, name)) % 63 / 10.0
        part = f"(({nth} + 0.15 + 0.7 * frac({NUMBER} * 0.7548777)) / {count}.0)"
        angle = f"({part} * {2 * math.pi * (1.0 - WAVE_OPEN):.3f} + {turn})"
        for text in ("at", "speed"):
            made[text] = str(spec[text]).replace(ROUND, angle)
        # ITS TWO ENDS FRAY, and a third of the way round it is thin.
        thin = f"(saturate({part} * 6.0) * saturate((1.0 - {part}) * 6.0)" + (")" if name in WAVE_OF_ITS_OWN else f" * (0.35 + 0.65 * saturate(abs({part} - 0.36) * 9.0)))")
    drag, life = float(spec.get("drag", 0.0)), sum(spec["life"]) / 2

    def gone(seconds: float) -> float:
        return (1.0 - math.exp(-drag * seconds)) / drag if drag else seconds

    faster = min(max(gone(0.8 * life) / gone(WAVE_THERE), 1.0), 2.5)
    begins = f"frac({NUMBER} * 0.37) * 0.1"
    covers = 0.5 if name.startswith("NS_Void_") else WAVE_OF_ITS_OWN.get(name, WAVE_COVERS) if ring else ROW_COVERS
    shows = f"(Particles.Age < {begins} ? 0.0 : {covers} * (0.6 + 0.4 * frac({NUMBER} * 0.7548777)))"
    if waits:
        shows = f"({waits[1]} ? 0.0 : {shows})"
    size = spec.get("size")
    # ONE THAT RUNS ROUND, not outward, is turned to its flight as well: its long side is then the picture's height.
    round_it = str(spec.get("speed", "")).startswith("float3(-sin(")
    return made | {
        "burst": count, "life": (WAVE_GONE - 0.07, WAVE_GONE), "wide": WAVE_TALL if round_it else WAVE_WIDE, "tall": WAVE_WIDE if round_it else WAVE_TALL, "along": True,
        "speed": f"({made.get('speed', 'float3(0.0, 0.0, 0.0)')}) * ({faster:.2f} * (0.78 + 0.26 * frac({NUMBER} * 0.6180340))) + {_side(name, spec)}",
        "at": f"{made['at']} + float3(0.0, 0.0, {0.25 * sum(WAVE_TALL) / 2:.1f})",
        "alpha": f"{shows} * {thin} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": f"0.6 + 0.6 * {EASE}", "behind": True} | ({"size": size} if size else {})


def _side(name: str, spec: dict) -> str:
    """A little of its way to one side or the other, unlike for each picture: it frays outward, and no two stand turned alike."""
    return f"float3(cos({NUMBER} * 1.9), sin({NUMBER} * 1.9), 0.3) * {14.0 if ROUND in str(spec.get('at', '')) else 8.0}"


def _once_there(spec: dict) -> str:
    """An emitter's `alpha` without what makes a picture wait: how much it covers once it is seen."""
    waits = WAITS.match(spec["alpha"])
    return "(" * (len(waits[0]) - len(waits[0].lstrip("("))) + spec["alpha"][waits.end():] if waits else spec["alpha"]


def _smoke(spec: dict) -> float:
    """How much thicker than dust a trail of smoke is: `TRAIL_SMOKE` where it was thick before, and hardly where it was a breath under a line of fire."""
    if spec["material"] != "MI_FX_Smoke":
        return 1.0
    try:
        return TRAIL_SMOKE if float(effect_cover.worked_out(_once_there(spec), 0, random.Random(1), 0.1)) * sum(spec["wide"]) / 2 >= 30.0 else 1.0
    except effect_cover.NotWorkedOut:
        return TRAIL_SMOKE


def one_trail(spec: dict) -> dict:
    """One thin streak along the way in place of the clouds that lay along it: pictures that lie half over each other, unlike in size and turn, a little to
    either side, each there when what leaves them has passed. NOT DRAWN OUT: a simulated picture drawn out was "a rope of lumps"."""
    long = max(effect_cover.spread(spec))[0] * 1.75
    played = max(TRAIL_PLAYED / long, 1.0)
    grows = played ** 0.4 if "0.4" in str(spec.get("size", "")) else 1.0
    count = math.ceil(long * played / (TRAIL_EVERY * grows))
    part = f"((fmod({NUMBER}, {count}.0) + 0.2 + 0.6 * frac({NUMBER} * 0.7548777)) / {count}.0)"

    def along(text: str) -> str:
        return re.sub(re.escape(f"frac({NUMBER} / ") + r"[\d.]+\)", part, str(text).replace(f"sqrt({ALONG})", ALONG).replace(ALONG, part))

    waits = WAITS.match(spec["alpha"])
    comes = re.match(r"Particles\.Age < (.+)$", along(waits[1])) if waits else None
    # WHAT WAS DENSE STAYS THE DENSER ONE: ash that a blade tears loose is thick, a breath of dust under a bolt is not.
    try:
        dense = max(float(effect_cover.worked_out(_once_there(spec), 1, random.Random(1), 0.1)) / 0.4, 1.0)
    except effect_cover.NotWorkedOut:
        dense = 1.0
    dense = min(dense, 1.6) * _smoke(spec) if _smoke(spec) > 1.0 or "Smoke" not in spec["material"] else 1.0
    shows = f"{dense:.2f} * ({TRAIL_COVERS[0]} + {TRAIL_COVERS[1] - TRAIL_COVERS[0]:.2f} * frac({NUMBER} * 0.5698403))"
    gone = TRAIL_SMOKE_GONE if spec["material"] == "MI_FX_Smoke" else TRAIL_GONE
    if comes:
        last = float(effect_cover.worked_out(waits[1].replace("Particles.Age < ", "").replace(ALONG, "1.0").replace("Engine.Owner.Scale.x", "2.0"), 13, random.Random(1)))
        alpha = f"(Particles.Age < {comes[1]} ? 0.0 : {shows} * saturate(1.0 - pow(saturate((Particles.Age - {comes[1]}) / {gone}), 2.0))) * (1.0 - {{age}} * {{age}} * {{age}})"
        life = round(last + gone, 2)
    else:
        life = round(gone + 0.2, 2)
        alpha = f"({along(waits[1])} ? 0.0 : {shows}) * (1.0 - {{age}} * {{age}})" if waits else f"{shows} * (1.0 - {{age}} * {{age}})"
    return {k: v for k, v in spec.items() if k != "along"} | {
        "burst": count, "life": (life, life), "wide": TRAIL_WIDE, "tall": (48, 72), "tilt": 180, "at": f"{along(spec['at'])} + float3(0.0, 0.0, 8.0)",
        "speed": f"({along(spec.get('speed', 'float3(0.0, 0.0, 0.0)'))}) * 0.5", "alpha": alpha, "grow": f"0.7 + 0.5 * {EASE}"}


def by_the_metre(spec: dict, speed: float, thicker: bool = False) -> dict:
    """The stream behind something that moves at `speed`: one picture for every piece of its way, at most half of itself from the next, and no more than
    `TRAIL_ALIVE` at once, for which a fast one's are gone sooner."""
    large = sum(spec["wide"]) / 2 >= 70.0
    wide, every = (TRAIL_FASTEST, 60.0) if speed > 2500.0 and sum(spec["wide"]) / 2 >= 40.0 else (TRAIL_LARGER, 48.0) if large else (TRAIL_WIDE, TRAIL_EVERY)
    rate = max(round(speed / every, 1), 8.0)
    life = round(min(TRAIL_GONE, TRAIL_ALIVE / rate), 2)
    dense = max(_smoke(spec), TRAIL_FAST if (speed > 2500.0 or thicker) and "Smoke" not in spec["material"] else 1.0)
    return {k: v for k, v in spec.items() if k != "along"} | {
        "rate": rate, "life": (life, life), "wide": wide, "tall": tuple(round(one * 0.8) for one in wide), "tilt": 180,
        "alpha": f"{dense:.2f} * ({TRAIL_COVERS[0]} + {TRAIL_COVERS[1] - TRAIL_COVERS[0]:.2f} * frac({NUMBER} * 0.5698403)) * (1.0 - {{age}} * {{age}})",
        "grow": f"0.8 + 0.4 * {EASE}"}


def as_many_as_its_place_needs(spec: dict) -> dict:
    """What a wide place breathes out all the time, a machine's circle of 8 m: five clouds alive at once stood 10 m apart. As many as were there before the
    rule, and at most one for every 90 cm of its edge; each comes and goes softly."""
    made = one_cloud(spec)
    try:
        across = effect_cover.place_across(spec)
    except effect_cover.NotWorkedOut:
        return made
    alive = min(effect_cover.many_of(spec), math.pi * 0.8 * across / 90.0, 40.0)
    if across < 600.0 or alive <= ONE_CLOUD_COUNT[1]:
        return made
    life = round(max(sum(spec["life"]) / 2, 0.9), 2)
    return made | {"rate": round(alive / life, 1), "life": (life, life),
                   "alpha": f"({ONE_CLOUD_COVERS[0]} + {ONE_CLOUD_COVERS[1] - ONE_CLOUD_COVERS[0]:.2f} * frac({NUMBER} * 0.7548777)) * 1.2 * sin({{age}} * 3.14159)"}


def one_pinch(spec: dict, jet: bool = False, covers: tuple = PINCH_COVERS, many: int = 3) -> dict:
    """One soft pinch of dust that drifts the way of the blow. OFF A BLADE'S ARC it falls from one place, past the arc's middle, not from all of it."""
    nth = f"fmod({NUMBER}, {6 if jet else many}.0)"
    off = f"(0.56 + 0.07 * {nth})"
    texts = {text: re.sub(re.escape(f"({NUMBER} / ") + r"[\d.]+\)", off, str(spec[text])) for text in ("at", "speed")}
    if "cos(((" in texts["at"]:
        texts = {text: words.replace(ALONG, off) for text, words in texts.items()}
    size = PINCH_WIDE
    if jet:
        texts["at"] = f"float3(300.0 - 100.0 / {S} + ({nth} + 0.7 * frac({NUMBER} * 0.7548777)) * 19.0 / {S}, (rand(2.0) - 1.0) * 5.0, 12.0)"
        texts["speed"] = "float3(90.0 + rand(120.0), (rand(2.0) - 1.0) * 20.0, (rand(2.0) - 1.0) * 12.0)"
    else:
        # CLOSE TOGETHER: what threw a dozen small ones apart leaves three beside each other.
        texts["speed"] = f"({texts['speed']}) * 0.45"
    return {k: v for k, v in spec.items() if k != "along"} | texts | {
        "burst": 6 if jet else many, "life": PINCH_GONE, "wide": size, "tall": (round(size[0] * 0.8), round(size[1] * 0.8)), "tilt": 180,
        # NOT ITS DARKEST: dust of the floor's hue is seen by its light half only.
        "colour": f"({spec['colour']}) * 1.25" if "Dust" in spec["material"] else spec["colour"],
        "alpha": f"(Particles.Age < frac({NUMBER} * 0.37) * 0.05 ? 0.0 : ({covers[0]} + {covers[1] - covers[0]:.2f} * frac({NUMBER} * 0.7548777))) * (1.0 - {{age}} * {{age}})",
        "grow": f"0.8 + 0.5 * {EASE}"}


def matter_of(name: str, part: str, emitters: dict) -> dict | None:
    """What one emitter of small clouds becomes: nothing, one cloud, a wave, a trail or a blow's dust, by the place it fills and by what it is."""
    spec = emitters[part]
    if not is_a_small_cloud(spec) and (name, part) not in WAVES_AS_WELL:
        return spec
    if (name, part) in A_PINCH:
        return one_pinch(spec, jet=part == "Jet", covers=PINCH_OF_ITS_OWN.get(name, PINCH_COVERS), many=2 if name in PINCH_OF_TWO else 3)
    if name in STAYS_ONE_CLOUD or (name, part) in STAYS_ONE_CLOUD:
        made = one_cloud(spec)
        return made | {"alpha": f"2.0 * {made['alpha']}"} if made and name in CLOUD_THICKER else made
    if spec.get("rate"):
        if name in MOVES and not spec.get("follows"):
            return by_the_metre(spec, MOVES[name], name in TRAIL_THICKER)
        return one_cloud(spec) if name.endswith("_Demonic") else as_many_as_its_place_needs(spec)
    try:
        across, (soon, late) = effect_cover.place_across(spec), effect_cover.spread(spec)
    except effect_cover.NotWorkedOut:
        return one_cloud(spec)
    at = str(spec.get("at", ""))
    row = all(narrow < 0.3 * long for long, narrow in (soon, late)) and "cos(((" not in at and (ALONG in at or f"frac({NUMBER} / " in at)
    if across < WIDE_PLACE or (not row and ALONG not in at and ROUND not in at):
        return one_cloud(spec)
    # ONE BODY FOR ONE PLACE: a second row of clouds along the same way, or a second ring at the edge the first one runs out to, would be a second one.
    if any(_same_place(spec, other) for other in list(emitters.values())[:list(emitters).index(part)]):
        return None
    if row:
        return one_trail(spec)
    stones = any(other.get("material") in ("MI_FX_Chunk", "MI_Death_Chip") for other in emitters.values())
    if stones and name not in IS_A_WAVE and "cos(((" not in at and ROUND in at:
        made = thrown_dust(across / 2, spec["colour"], **{k: spec[k] for k in ("after", "size", "follows") if k in spec})
        made["burst"] = THROWN_FEWER.get(name, made["burst"])
        return made | ({text: opened(made[text], name, made["burst"]) for text in ("at", "speed")} if name in THROWN_OPEN else {})
    return one_arc(name, spec) if "cos(((" in at and ALONG in at else one_wave(name, spec, across)


def _same_place(spec: dict, other: dict) -> bool:
    if not is_a_small_cloud(other) or other.get("rate") or other.get("after", 0.0) > spec.get("after", 0.0):
        return False
    try:
        mine, its = max(effect_cover.spread(spec)), max(effect_cover.spread(other))
    except effect_cover.NotWorkedOut:
        return False
    return (mine[1] < 0.3 * mine[0]) == (its[1] < 0.3 * its[0]) and its[0] > 0.7 * mine[0]


#: Large clouds that are a wave as well: the wind of a jump was forty single ones, and what the wheel of bolts stirs up two dozen.
WAVES_AS_WELL = {("NS_War_Jump", "Runs"), ("NS_Death_Wheel", "Dust")}


def is_a_small_cloud(spec: dict) -> bool:
    return spec.get("material") in CLOUDS and FINE_BELOW <= sum(spec["wide"]) / 2 < ONE_CLOUD_BELOW and spec["life"][1] > JOLT_AT_MOST


def is_a_leaf(spec: dict) -> bool:
    """Whether an emitter wears a simulated cloud at a size at which it reads as a scrap."""
    return spec.get("material") in CLOUDS and FINE_BELOW <= sum(spec["wide"]) / 2 < MASS_BELOW


def massed(spec: dict) -> dict:
    """The same emitter as fewer, larger pictures over the same area (see `CLOUDS`). One that is no leaf comes back as it is."""
    if not is_a_leaf(spec):
        return spec
    middle = sum(spec["wide"]) / 2
    larger = min(max(middle * MASS_TIMES, MASS_SIZES[0]), MASS_SIZES[1]) / middle
    many = "rate" if "rate" in spec else "burst"
    # WITH THE SQUARE, which keeps what they cover; a row of them needs half as many as it is shorter, and never fewer than that.
    even, row = spec[many] / larger ** 2, 0.5 * spec[many] / larger
    fewer = max(even, row)
    if many == "burst":
        fewer = max(math.ceil(fewer - 1e-9), 1)
    else:
        # ONE THAT IS MADE ALL THE TIME keeps at least one and a half alive at once, or it is seen to come and go.
        fewer = round(min(max(fewer, 1.5 / (sum(spec["life"]) / 2)), spec[many]), 1)
    # A PICTURE THAT WAS DRAWN OUT TALL is not drawn out further than `MASS_TALLEST` cm: a column of smoke becomes a cloud, not a pillar of 5 m.
    taller = max(min(larger, MASS_TALLEST / spec["tall"][1]), 1.0)
    made = spec | {"wide": tuple(round(one * larger, 1) for one in spec["wide"]), "tall": tuple(round(one * taller, 1) for one in spec["tall"]), many: fewer}
    thinner = min(max(even / fewer, 0.5), 1.0)
    if thinner < 0.995:
        made["alpha"] = f"{thinner:.2f} * ({spec['alpha']})"
    if not (spec.get("floor") or spec.get("flat") or "plane" in spec):
        made["at"] = f"{spec['at']} + float3(0.0, 0.0, {0.3 * middle * (larger - 1.0):.1f})"
    return made


def without_leaves(systems: dict) -> dict:
    """A script's effects as the rules make them. THERE IS NO SMALL CLOUD (`one_cloud`); in the seven effects of `MASSED` a small cloud is fewer,
    larger ones instead (`massed`). THEN THE COVER RULE on every cloud that is left and is not the recipe's (`is_thrown`)."""
    made = {}
    for name, emitters in systems.items():
        made[name] = {}
        for part, spec in emitters.items():
            if (name, part) in BY_HAND:
                made[name][part] = spec
                continue
            if name not in MASSED:
                one = matter_of(name, part, emitters)
                if one is None:
                    continue
                if one is not spec or is_thrown(spec):
                    made[name][part] = one
                    continue
            made[name][part], said = effect_cover.covered(massed(spec) if name in MASSED else spec, opaque=(name, part) not in KEPT_OPAQUE)
            if said:
                NOT_COVERED[(name, part)] = said
    return made


SYSTEMS = {"NS_Layer_Demonic": LAYER, "NS_Body_Glow": GLOW, "NS_Way_Demonic": WAY, "NS_Cut_Demonic": CUT,
           "NS_Nick_Demonic": NICK, "NS_Flare_Demonic": FLARE, "NS_Low_Demonic": LOW, "NS_Rend_Demonic": REND,
           "NS_Gash_Demonic": GASH, "NS_Image_Demonic": IMAGE, "NS_Wound_Demonic": WOUND, "NS_Ground_Demonic": without_its_flames(GROUND),
           "NS_Thump_Demonic": THUMP, "NS_Molten_Demonic": MOLTEN, "NS_Slam_Demonic": SLAM, "NS_Collapse_Demonic": COLLAPSE,
           "NS_Ridge_Demonic": RIDGE, "NS_Split_Demonic": SPLIT,
           "NS_Hew_Demonic": HEW, "NS_Cleave_Demonic": CLEAVE, "NS_Wheel_Demonic": WHEEL, "NS_Blast_Demonic": BLAST,
           "NS_Plunge_Demonic": PLUNGE, "NS_Flight_Demonic": FLIGHT, "NS_Blaze_Demonic": BLAZE, "NS_Lava_Demonic": LAVA,
           "NS_Blazing_Demonic": BLAZING, "NS_Trail_Demonic": without_its_flames(TRAIL),
           "NS_AshCloud_Demonic": ASH_CLOUD, "NS_AshTrail_Demonic": ASH_TRAIL, "NS_Fester_Demonic": FESTER, "NS_Rupture_Demonic": RUPTURE,
           "NS_RidgeRing_Demonic": RIDGE_RING, "NS_Return_Demonic": RETURN, "NS_Settle_Demonic": SETTLE, "NS_Grate_Dust": GRATE_DUST,
           "NS_Device_Strike": DEVICE_STRIKE, "NS_Device_Flare": DEVICE_FLARE, "NS_Device_Pull": DEVICE_PULL, "NS_Device_Wave": DEVICE_WAVE,
           "NS_Device_Given": DEVICE_GIVEN, "NS_Device_Holds": DEVICE_HOLDS, "NS_Sweep_Half": SWEEP_HALF, "NS_Sweep_Round": SWEEP_ROUND,
           "NS_Chop_Demonic": CHOP, "NS_Butcher_Demonic": BUTCHER, "NS_Whirl_Demonic": WHIRL, "NS_Rack_Demonic": RACK, "NS_Bite_Demonic": BITE,
           "NS_Cord_Demonic": CORD, "NS_Skid_Demonic": SKID, "NS_Lodged_Demonic": LODGED, "NS_KillCut_Demonic": KILL_CUT,
           "NS_Knuckle_Demonic": KNUCKLE, "NS_Coal_Demonic": COAL, "NS_Hook_Demonic": HOOK, "NS_Pyre_Demonic": PYRE, "NS_Wedge_Demonic": WEDGE,
           "NS_Blood_Demonic": BLOOD, "NS_Splash_Demonic": SPLASH, "NS_TallFire_Demonic": TALL_FIRE,
           "NS_Streak_Demonic": STREAK, "NS_Comet_Demonic": COMET, "NS_HeldFire_Demonic": HELD_FIRE, "NS_Primed_Demonic": PRIMED,
           "NS_Slant_Demonic": SLANT, "NS_Heft_Demonic": HEFT, "NS_Reap_Demonic": REAP, "NS_Answer_Demonic": ANSWER,
           "NS_Burden_Demonic": BURDEN, "NS_Topple_Demonic": TOPPLE, "NS_ToppleRound_Demonic": TOPPLE_ROUND, "NS_Bulwark_Demonic": BULWARK,
           "NS_Smoulder_Demonic": SMOULDER, "NS_Skewered_Demonic": SKEWERED, "NS_Simmer_Demonic": SIMMER, "NS_Pillar_Demonic": PILLAR, "NS_Shatter_Demonic": SHATTER,
           "NS_Rooted_Demonic": ROOTED, "NS_LeapTrail_Demonic": LEAP_TRAIL, "NS_CalledBack_Demonic": CALLED_BACK,
           "NS_Thrust_Demonic": THRUST, "NS_Pierce_Demonic": PIERCE, "NS_Lance_Demonic": LANCE, "NS_Skewer_Demonic": SKEWER,
           "NS_Bar_Demonic": BAR, "NS_Spearhead_Demonic": SPEARHEAD, "NS_Thicket_Demonic": THICKET, "NS_ThicketLine_Demonic": THICKET_LINE, "NS_Madness_Demonic": MADNESS,
           "NS_Fence_Demonic": FENCE, "NS_Ashes_Demonic": ASHES, "NS_Taken_Demonic": TAKEN, "NS_Leap_Demonic": LEAP, "NS_Quench_Demonic": QUENCH,
           "NS_Extinguish_Demonic": EXTINGUISH, "NS_Whiteout_Demonic": WHITEOUT, "NS_Whiten_Demonic": WHITEN, "NS_Kindle_Demonic": KINDLE, "NS_Cinders_Demonic": CINDERS, "NS_Dart_Demonic": DART, "NS_Inrush_Demonic": INRUSH,
           "NS_Fuse_Demonic": FUSE, "NS_ConeBurst_Demonic": CONE_BURST,
           "NS_CoalBall_Demonic": COAL_BALL, "NS_Puff_Demonic": PUFF, "NS_HellBite_Demonic": HELL_BITE, "NS_Claws_Demonic": CLAWS,
           "NS_ClawJump_Demonic": CLAW_JUMP, "NS_HellLance_Demonic": HELL_LANCE, "NS_Obeys_Demonic": OBEYS, "NS_Chains_Demonic": CHAINS,
           "NS_Thrall_Demonic": THRALL, "NS_HellPillar_Demonic": HELL_PILLAR, "NS_HellGround_Demonic": HELL_GROUND, "NS_Tear_Demonic": TEAR,
           "NS_Bundle_Demonic": BUNDLE, "NS_HellBurst_Demonic": HELL_BURST,
           "NS_Spark_Demonic": SPARK, "NS_Prick_Demonic": PRICK, "NS_Sign_Demonic": SIGN_DRAWN, "NS_Hex_Demonic": HEX,
           "NS_HexSpark_Demonic": HEX_SPARK, "NS_Crooked_Demonic": CROOKED, "NS_BlackThread_Demonic": BLACK_THREAD,
           "NS_ThreadsPull_Demonic": THREADS_PULL, "NS_BrandFall_Demonic": BRAND_FALL, "NS_Branded_Demonic": BRANDED,
           "NS_SmokeShape_Demonic": SMOKE_SHAPE, "NS_Decoy_Demonic": DECOY, "NS_WakeGround_Demonic": without_its_flames(WAKE_GROUND), "NS_Whisper_Demonic": WHISPER,
           "NS_Crack_Demonic": CRACK, "NS_LongLash_Demonic": LONG_LASH, "NS_Welt_Demonic": WELT, "NS_Coils_Demonic": COILS,
           "NS_CoilSnap_Demonic": COIL_SNAP, "NS_CoilCatch_Demonic": COIL_CATCH, "NS_HaulCord_Demonic": HAUL_CORD, "NS_Heap_Demonic": HEAP,
           "NS_ReelLine_Demonic": REEL_LINE, "NS_Tether_Demonic": TETHER, "NS_LashTip_Demonic": LASH_TIP, "NS_HellRing_Demonic": HELL_RING,
           "NS_Inside_Demonic": INSIDE}
SYSTEMS = without_leaves(SYSTEMS)


def stop(why: str) -> None:
    unreal.log_error(why)
    raise SystemExit(1)


def tool(name: str, tools: str = SYSTEM_TOOLS, **arguments):
    """Run one of the engine's tools and answer what it returned.

    THE ARGUMENT NAMES ARE UNREAL 5.9'S. 5.8 called `emitterRef` `emitterToRemove` or `emitter`, and `rendererRef`
    `rendererToRemove` or `renderer`. 5.9 refuses the old names (seen 2026-12-22).
    """
    call = unreal.ToolsetRegistry.execute_tool(tools, name, json.dumps(arguments))
    if call is None:
        stop(f"{name}: the registry answered nothing")
    give_up = time.monotonic() + 30.0
    while not call.is_complete and time.monotonic() < give_up:
        time.sleep(0.05)
    if not call.is_complete:
        stop(f"{name}: no answer in 30 seconds")
    if call.error:
        stop(f"{name}: {call.error}\n  asked: {json.dumps(arguments)[:1500]}")
    answer = call.value
    answer = json.loads(answer) if isinstance(answer, str) and answer.strip() else answer
    return answer.get("returnValue") if isinstance(answer, dict) else answer


def asset(path: str) -> dict[str, str]:
    return {"refPath": path}


class System:
    def __init__(self, name: str):
        path = f"{FOLDER}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            stop(f"{path} already exists. Remove its file and run this again.")
        self.name, self.path = name, f"{path}.{name}"
        tool("CreateNiagaraSystem", assetName=name, assetPath=FOLDER,
             templateSystem=asset("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
        # THE TEMPLATE BRINGS AN EMITTER, and nothing reports it as an issue.
        tool("RemoveEmitter", emitterRef=self.at("Fountain"))
        colour = asset("/Script/CoreUObject.LinearColor")
        tool("AddUserVariables", system=asset(self.path), variablesToAdd=[
            {"name": f"User.{user}", "type": {"classStructOrEnum": colour}, "description": why,
             "defaultValue": {"struct": colour, "value": dict(zip("rgba", default, strict=True))}}
            for user, default, why in (
                ("ElementColour", (1, 1, 1, 1), "The damage type's main colour, set by the game. White: nothing set it."),
                ("ElementColourDark", (0, 0, 0, 1), "The damage type's dark colour, set by the game."))] + [
            {"name": "User.Floor", "type": {"classStructOrEnum": asset(FLOAT)},
             "description": "How far below the effect the floor lies, in cm. A body's middle stands 96 above it.",
             "defaultValue": {"struct": asset(FLOAT), "value": {"value": 94.0}}},
            {"name": "User.Strength", "type": {"classStructOrEnum": asset(FLOAT)},
             "description": "How full what it shows is, 0 to 1: a store, a count of kills or blows. 1: nothing counts.",
             "defaultValue": {"struct": asset(FLOAT), "value": {"value": 1.0}}}])
        tool("SetSystemData", system=asset(self.path),
             systemData={"propertyValues": json.dumps({"EffectType": asset(EFFECT_TYPE)})})

    def at(self, emitter="", script="", module="", renderer=-1, inputs=()):
        return {"system": asset(self.path), "emitterName": emitter, "scriptName": script, "moduleName": module,
                "rendererIndex": renderer, "inputNameStack": list(inputs)}

    def module(self, emitter: str, script: str, path: str, **inputs) -> None:
        """Add a module and set its inputs, each named with _ for a space."""
        name = path.rsplit("/", 1)[-1]
        said = tool("AddModule", moduleLocationRef=self.at(emitter, script), moduleAsset=asset(f"{path}.{name}"))
        self.set(emitter, script, said["moduleName"], **inputs)

    def set(self, emitter: str, script: str, module: str, **inputs) -> None:
        for name, value in inputs.items():
            name = name.replace("_", " ")
            tool("SetStackInputData", stackInputRef=self.at(emitter, script, module, inputs=[name]),
                 inputData=self.value(emitter, script, module, name, value))

    def value(self, emitter: str, script: str, module: str, name: str, value) -> dict:
        extra = "/Script/NiagaraEditor.NiagaraExt_StackInputData_"
        if isinstance(value, bool):
            # TRUE IS -1 to Niagara.
            return {"struct": asset("/Script/Niagara.NiagaraBool"), "value": {"value": -1 if value else 0}}
        if isinstance(value, int):
            return {"struct": asset("/Script/Niagara.NiagaraInt32"), "value": {"value": value}}
        if isinstance(value, float):
            return {"struct": asset("/Script/Niagara.NiagaraFloat"), "value": {"value": value}}
        if value.startswith("="):
            return {"struct": asset(extra + "HlslExpression"), "value": {"hlslExpression": value[1:]}}
        # A CHOICE, by the words the editor shows: the names behind them are not in the order shown.
        now = tool("GetStackInputData", stackInputRef=self.at(emitter, script, module, inputs=[name]))
        kind = now["value"]["enum"]
        told = tool("UEnum_Info", INFO_TOOLS, enum=kind)
        told = json.loads(told) if isinstance(told, str) else told
        for one in told["Values"]:
            if one["DisplayName"] == value:
                return {"struct": asset(extra + "Enum"),
                        "value": {"enum": kind, "enumName": one["Name"], "displayName": value}}
        return stop(f"{module}, {name}: no choice {value!r} among {[one['DisplayName'] for one in told['Values']]}")

    def emitter(self, name: str, spec: dict) -> None:
        tool("AddEmitter", system=asset(self.path), templateEmitter=asset(MINIMAL), emitterName=name)
        lasts = "rate" in spec
        if spec.get("follows"):
            tool("SetEmitterData", emitterRef=self.at(name),
                 emitterData={"propertyValues": json.dumps({"bLocalSpace": True})})
        self.set(name, EMITTER, "EmitterState", Life_Cycle_Mode="Self", Loop_Behavior="Infinite" if lasts else "Once",
                 Loop_Duration=1.0 if lasts else float(spec["life"][1]) + spec.get("after", 0.0))
        if lasts:
            self.module(name, EMITTER, "/Niagara/Modules/Emitter/SpawnRate", SpawnRate=float(spec["rate"]))
        else:
            self.module(name, EMITTER, "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous", Spawn_Count=spec["burst"],
                        Spawn_Time=float(spec.get("after", 0.0)))

        def between(pair) -> str:
            return f"{float(pair[0])} + rand({float(pair[1] - pair[0])})"

        self.set(name, SPAWN, "InitializeParticle", Lifetime=f"={between(spec['life'])}", Color_Mode="Direct Set",
                 Color=f"=float4({spec['colour']}, 1.0)", UsePositionOffset=True,
                 Position_Offset=f"={place_of(spec)}", Sprite_Size_Mode="Non-Uniform",
                 Sprite_Size=f"=float2({between(spec['wide'])}, {between(spec['tall'])}) * {spec.get('size', S)}")
        if "tilt" in spec:
            self.set(name, SPAWN, "InitializeParticle", Sprite_Rotation_Mode="Direct Angle (Degrees)",
                     Sprite_Rotation_Angle=f"=(rand(2.0) - 1.0) * {float(spec['tilt'])}")
        if "speed" in spec:
            self.module(name, SPAWN, "/Niagara/Modules/Spawn/Velocity/AddVelocity", Velocity=f"=({spec['speed']}) * {'1.0' if spec.get('follows') else S}")
        if "falls" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Update/Forces/GravityForce",
                        Gravity=f"=float3(0, 0, {spec['falls']}) * {S}")
        if "drag" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Update/Forces/Drag", Drag=float(spec["drag"]))
        if "speed" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Solvers/SolveForcesAndVelocity")
        self.module(name, UPDATE, "/Niagara/Modules/Update/Color/ScaleColor", ScaleA=True,
                    Scale_Alpha=f"={spec['alpha'].format(age=AGE)}")
        self.module(name, UPDATE, "/Niagara/Modules/Update/Size/ScaleSpriteSize",
                    Scale_Sprite_Size_Mode="Uniform", Uniform_Scale_Factor=f"={spec['grow'].format(age=AGE)}")
        if "spin" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Update/Orientation/SpriteRotationRate",
                        Rotation_Rate=f"=({NUMBER} * 0.37 - floor({NUMBER} * 0.37) - 0.5) * {float(spec['spin']) * 2.0}")
        if "light" in spec:
            self.parameters(name, {"Particles.LightRadius": (FLOAT, {"value": spec["light"]})})
            tool("RemoveRenderer", rendererRef=self.at(name, renderer=0))
            tool("AddRenderer", newRendererLocation=self.at(name),
                 rendererClass=asset("/Script/Niagara.NiagaraLightRendererProperties"))
            # WITHOUT IT the light weakens with the square of the distance and needs a brightness in the thousands.
            # IN A CALL OF ITS OWN: 5.9 refuses `DefaultExponent` until an earlier call has turned this off (2026-12-22).
            tool("SetRendererData", rendererRef=self.at(name, renderer=0), rendererData={"propertyValues": json.dumps({
                "bUseInverseSquaredFalloff": False})})
            tool("SetRendererData", rendererRef=self.at(name, renderer=0), rendererData={"propertyValues": json.dumps({
                "bAlphaScalesBrightness": True, "DefaultExponent": 2.0})})
            return
        lies = spec.get("floor") or spec.get("flat") or "plane" in spec
        if lies:
            # LEVEL, or in the plane whose upward side `plane` names. The picture's top points along X in either.
            x, y, z = spec.get("plane", (0.0, 0.0, 1.0))
            self.parameters(name, {"Particles.SpriteFacing": (VECTOR, {"x": x, "y": y, "z": z}),
                                   "Particles.SpriteAlignment": (VECTOR, {"x": 1.0, "y": 0.0, "z": 0.0})})
        tool("SetRendererData", rendererRef=self.at(name, renderer=0), rendererData={"propertyValues": json.dumps({
            "Material": asset(f"{MATERIALS}/{spec['material']}.{spec['material']}"), "bCastShadows": False,
            "Alignment": "CustomAlignment" if lies else "VelocityAligned" if spec.get("along") else "Automatic",
            "FacingMode": "CustomFacingVector" if lies else "Automatic",
            "SortOrderHint": -1 if spec.get("behind") else 1 if spec.get("front") else 0})})

    def parameters(self, emitter: str, values: dict) -> None:
        """Set particle values that no module sets."""
        tool("AddSetParametersModule", moduleLocationRef=self.at(emitter, SPAWN), parameters=[
            {"variable": {"name": name, "type": {"classStructOrEnum": asset(kind)}},
             "defaultValue": {"struct": asset(kind), "value": value}} for name, (kind, value) in values.items()])

    def save(self) -> None:
        summary = json.dumps(tool("GetSystemSummary", system=asset(self.path)))
        for emitter in SYSTEMS[self.name]:
            if f'"{emitter}"' not in summary:
                stop(f"{self.name} has no emitter {emitter}")
        # THE TOOLS DO NOT ALWAYS MARK WHAT THEY CHANGED, so it is saved regardless, and the file is looked at.
        if not unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False):
            stop(f"Could not save {self.path}")
        content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
        file = content / "Effects" / "Systems" / "Skills" / f"{self.name}.uasset"
        if not file.is_file() or time.time() - file.stat().st_mtime > 120:
            stop(f"{file} was not written")
        unreal.log(f"Built {self.path}: {len(SYSTEMS[self.name])} emitters, {file.stat().st_size} bytes.")


#: AN EDITOR THAT MADE ALL OF THEM ONE AFTER THE OTHER GREW TO 29 GB (Death's, 2026-12-23), so one makes at most this many, and one of more
#: than so many emitters is made in an editor of its own. The script then logs `GOES_ON`, and is started again until it does not.
#: `obj gc` collects at once, where `SystemLibrary.collect_garbage` only asks for it in the next frame, and a script run has none (read in
#: Unreal 5.9's `UnrealEngine.cpp`). It keeps every saved asset that is loaded, so only a new editor frees those.
MOST_IN_ONE_EDITOR = 4
MOST_EMITTERS_BESIDE_OTHERS = 6
GOES_ON = "More effects are still to be made: start this script again. Left: "
#: The folder in which several editors say what each of them makes (`tools/run_editor_shares.py`), "" when one runs alone.
CLAIMS = os.environ.get("CATACLYSM_CLAIMS", "")


def is_claimed(name: str) -> bool:
    return bool(CLAIMS) and (pathlib.Path(CLAIMS) / name).exists()


def claim(name: str) -> bool:
    """Take this effect, or answer False because another editor was first. Mode "x" lets only one make the file."""
    if not CLAIMS:
        return True
    try:
        (pathlib.Path(CLAIMS) / name).open("x").close()
    except FileExistsError:
        return False
    return True


def build() -> None:
    # A FILE THAT IS THERE IS LEFT AS IT IS, so one that was made from other settings has to go first.
    older = [name for name, emitters in SYSTEMS.items()
             if effect_settings.is_older(name, emitters) and not is_claimed(name) and unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{name}")]
    if older:
        stop(f"Made from other settings than those of now: {', '.join(older)}. Run `python tools/effect_settings.py delete-older` and start again.")
    made = 0
    full = False
    for name, emitters in SYSTEMS.items():
        if unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{name}"):
            unreal.log(f"{name} is there already.")
            continue
        if is_claimed(name):
            continue
        large = len(emitters) > MOST_EMITTERS_BESIDE_OTHERS
        # LEFT FOR ANOTHER START. A smaller one further down may still be made here, so this goes on looking.
        if full or made == MOST_IN_ONE_EDITOR or (made and large):
            continue
        if not claim(name):
            continue
        system = System(name)
        for emitter, spec in emitters.items():
            system.emitter(emitter, spec)
        # THE LAST EMITTER A SCRIPT ADDS IS LEFT WITH ITS LAST STEPS NOT COMPILED: a scorch mark stood in the air as a small
        # white ball, and when it was moved to the first place, the splinters that were then the last no longer flew (seen
        # 2026-12-22). So one more is added and taken away again.
        system.emitter("Last", emitters[next(iter(emitters))])
        tool("RemoveEmitter", emitterRef=system.at("Last"))
        system.save()
        effect_settings.record({name: effect_settings.mark(emitters)})
        made += 1
        full = large
        unreal.SystemLibrary.execute_console_command(None, "obj gc")
    left = sum(not is_claimed(one) and not unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{one}") for one in SYSTEMS)
    if left:
        unreal.log(f"{GOES_ON}{left}")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the skill effects raised {type(error).__name__}: {error}")
        sys.exit(1)
