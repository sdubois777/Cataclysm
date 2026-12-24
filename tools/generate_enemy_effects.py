"""Build the effects of the enemies' attacks, one for each entry of `SYSTEMS`, as `docs/Enemy_Looks.md` says they look.

    python tools/run_editor_python.py --allow-rendering tools/generate_enemy_effects.py

`generate_skill_effects.py` says how an effect is built and what each word of an emitter means; this uses its builder and holds
the enemies' numbers only. It builds those that have no file: to build one anew, remove its `.uasset` from
`game/Content/Effects/Systems/Enemies/` and run it again.

ONLY A FEW IN ONE EDITOR, which gives no memory back before it ends: a run that built all of Death's effects held 29 GB, and one effect of
twelve emitters about 10 GB (2026-12-23). `for_this_editor` says which. Start it again until its last line says that none is left.

NEVER TAKEN FOR THE PLAYER'S. Demonic's creatures burn darker and dirtier than the player does: a spell is dark red with black
smoke, and what a machine of theirs fires is a dark lump that glows only where it is thin.

A SHOT'S EFFECT FLIES ALONG ITS OWN X. What `follows` flies with it; everything else stays in the air where it was made, which is
what draws the tail, and its places and speeds are the world's and not the flight's. `CataclysmEnemyVisualsDemonic.cpp` holds the sizes: both strikes are made for a radius of 50 cm.
"""
from __future__ import annotations

import pathlib
import sys
import time

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import generate_skill_effects as skills  # noqa: E402 -- it lies beside this file, and the editor does not look there
from generate_skill_effects import ASH, DUST_COLOUR, EASE, FIRE, NUMBER, OUT, ROUND  # noqa: E402

FOLDER = "/Game/Effects/Systems/Enemies"
#: Every direction, spread evenly, where `OUT` lies flat.
HIGH = f"(2.0 * frac({NUMBER} * 0.618034) - 1.0)"
AROUND = f"float3(cos({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), sin({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), {HIGH})"
#: Across a flight, for what streams back along it.
ACROSS = f"float3(0.0, cos({ROUND}), sin({ROUND}))"
#: A SPELL'S FIRE: the type's own colour with most of its yellow taken out, so it is dark red and never orange.
DEEP = f"({FIRE} * float3(0.75, 0.26, 0.2))"
#: What a lump of molten slag glows in: orange that turns yellow where it is hottest, and never white.
SLAG = f"({FIRE} * float3(1.0, 1.75, 1.6))"
#: Nearly white, and only ever small.
WHITE = f"({FIRE} * 0.35 + float3(0.65, 0.6, 0.55))"
#: SMOKE THAT IS BLACK and not grey, on any floor.
SOOT = f"({ASH} * 0.12 + 0.0025)"
#: SMOKE NEVER HIDES A PERSON, by the coordinating session's rule of 2026-12-24: it is soft and half see-through (`MI_FX_Billow`), gone after half
#: a second, and where something strikes it stays on the floor, below the knee.
LOW = skills.on_the_floor("16.0")
UP_AND_DOWN = "sin({age} * 3.14159)"

#: ONE OF SIX PIECES, always in the same place on the lump: what lasts for a whole flight is made anew many times a second, and a piece that
#: takes over stands where the last one did.
PIECE = f"fmod({NUMBER}, 6.0)"
LUMP = f"float3(cos({PIECE} * 2.4) * (0.35 + 0.13 * {PIECE}), sin({PIECE} * 2.4) * (0.35 + 0.13 * {PIECE}), sin({PIECE} * 1.7) * 0.5)"

#: FIRE GATHERS OVER THE OPEN PALM for the half second of the wind-up. Its heart is made once and grows until it is thrown.
SOULFIRE_GATHER = {
    "Heat": {"material": "MI_FX_Glow", "burst": 1, "life": (0.53, 0.53), "wide": (110, 110), "tall": (110, 110), "at": "float3(0, 0, 14.0)",
             "follows": True, "colour": f"{DEEP} * 0.7", "alpha": "{age} * (1.0 - pow({age}, 12.0))", "grow": "0.35 + 0.65 * {age}", "behind": True},
    "Light": {"light": 220.0, "burst": 1, "life": (0.53, 0.53), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 16.0)", "follows": True,
              "colour": f"{DEEP} * 3.0", "alpha": "{age} * (1.0 - pow({age}, 12.0))", "grow": "1.0"},
    "Drawn": {"material": "MI_FX_Ember", "rate": 110, "life": (0.08, 0.12), "wide": (3, 6), "tall": (14, 28),
              "at": f"{AROUND} * (36.0 + rand(14.0)) + float3(0, 0, 14.0)", "speed": f"{AROUND} * -330.0", "follows": True, "along": True,
              "colour": f"{DEEP} * (5.0 + rand(6.0))", "alpha": "min(1.0, {age} * 4.0)", "grow": "1.0 - 0.6 * {age}"},
    # EACH FLAME LIVES A TENTH OF A SECOND, so none hangs in the air where the hand was when it throws.
    "Flames": {"material": "MI_FX_FlameDeep", "rate": 150, "life": (0.06, 0.1), "wide": (18, 32), "tall": (30, 56),
               "at": f"{AROUND} * rand(12.0) + float3(0, 0, 14.0)", "speed": f"{OUT} * rand(30.0) + float3(0, 0, 90.0 + rand(120.0))",
               "follows": True, "along": True, "colour": f"{DEEP} * (0.5 + rand(0.35))", "alpha": "1.0 - 0.8 * {age}",
               "grow": f"0.55 + 0.6 * {EASE}"},
    "Smoke": {"material": "MI_FX_Billow", "rate": 34, "life": (0.3, 0.5), "wide": (30, 54), "tall": (30, 54),
              "at": f"{OUT} * rand(8.0) + float3(0, 0, 34.0)", "speed": f"{OUT} * rand(16.0) + float3(0, 0, 60.0 + rand(50.0))", "drag": 0.8,
              "tilt": 180, "colour": SOOT, "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age} * {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
    "Heart": {"material": "MI_FX_Glow", "burst": 2, "life": (0.52, 0.54), "wide": (34, 34), "tall": (34, 34), "at": "float3(0, 0, 14.0)",
              "follows": True, "colour": f"{WHITE} * 7.0", "alpha": "min(1.0, {age} * 4.0) * (1.0 - pow({age}, 12.0))", "grow": f"0.12 + 0.88 * {EASE}"},
}
#: A FLAMING FIREBALL: a small heart that is nearly white, torn dark red flames that stream back from it, and a long tail of black smoke.
SOULFIRE_FLIGHT = {
    "Smoke": {"material": "MI_FX_Billow", "rate": 90, "life": (0.35, 0.55), "wide": (56, 100), "tall": (56, 100),
              "at": f"{AROUND} * rand(16.0) + float3(0, 0, 6.0)", "speed": f"{AROUND} * rand(30.0) + float3(0, 0, 24.0 + rand(34.0))", "drag": 0.8,
              "tilt": 180, "colour": SOOT, "alpha": "min(1.0, {age} * 10.0) * (1.0 - {age} * {age})", "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
    # RAGS OF FIRE THAT ARE TORN OFF, go dark and are gone in the smoke.
    "Rags": {"material": "MI_FX_FlameDeep", "rate": 80, "life": (0.1, 0.34), "wide": (20, 44), "tall": (26, 60),
             "at": f"{AROUND} * rand(17.0)", "speed": f"{AROUND} * (20.0 + rand(70.0)) + float3(0, 0, 40.0 + rand(60.0))",
             "drag": 1.5, "tilt": 180, "colour": f"{DEEP} * (0.35 + rand(0.35))", "alpha": "0.85 - 0.85 * {age}", "grow": f"0.35 + 0.65 * {EASE}", "behind": True},
    "Heat": {"material": "MI_FX_Glow", "rate": 12, "life": (0.2, 0.26), "wide": (150, 170), "tall": (150, 170), "at": "float3(-8.0, 0, 0)",
             "follows": True, "colour": f"{DEEP} * 0.5", "alpha": UP_AND_DOWN, "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Light": {"light": 260.0, "rate": 14, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -20.0)", "follows": True,
              "colour": f"{DEEP} * 2.3", "alpha": UP_AND_DOWN, "grow": "1.0"},
    # EACH AS LONG AND AS FAST AS IT LIKES, or their ends stand in one line behind the ball.
    "Torn": {"material": "MI_FX_FlameDeep", "rate": 170, "life": (0.08, 0.3), "wide": (18, 40), "tall": (46, 120),
             "at": f"{ACROSS} * rand(18.0) + float3(14.0 - rand(22.0), 0, 0)", "speed": f"float3(-120.0 - rand(420.0), 0, 0) + {ACROSS} * (10.0 + rand(60.0))",
             "follows": True, "along": True, "colour": f"{DEEP} * (0.4 + rand(0.45))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.75 * {age}"},
    "Rim": {"material": "MI_FX_Glow", "rate": 26, "life": (0.09, 0.14), "wide": (66, 78), "tall": (66, 78), "at": f"{ACROSS} * rand(3.0) + float3(6.0, 0, 0)",
            "follows": True, "colour": f"{SLAG} * 1.6", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Heart": {"material": "MI_FX_Glow", "rate": 26, "life": (0.09, 0.14), "wide": (36, 46), "tall": (36, 46), "at": f"{ACROSS} * rand(3.0) + float3(7.0, 0, 0)",
              "follows": True, "colour": f"{WHITE} * 6.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
}
#: IT BURSTS where it stops: a white blink, dark red fire thrown about, and more smoke than fire.
SOULFIRE_STRIKE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)",
              "colour": f"{WHITE} * 9.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 300.0, "burst": 1, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10.0)", "colour": f"{DEEP} * 4.6",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Core": {"material": "MI_FX_FlameDeep", "burst": 9, "life": (0.12, 0.2), "wide": (26, 44), "tall": (44, 78), "at": f"{AROUND} * rand(10.0)",
             "speed": f"{AROUND} * (110.0 + rand(150.0)) + float3(0, 0, 40.0)", "drag": 6.0, "along": True,
             "colour": f"{DEEP} * (1.0 + rand(0.8))", "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Fire": {"material": "MI_FX_FlameDeep", "burst": 22, "life": (0.16, 0.32), "wide": (26, 54), "tall": (50, 112), "at": f"{AROUND} * rand(16.0)",
             "speed": f"{AROUND} * (180.0 + rand(300.0)) + float3(0, 0, 40.0 + rand(60.0))", "drag": 7.0, "along": True,
             "colour": f"{DEEP} * (0.25 + rand(0.5))", "alpha": "0.92 - 0.92 * {age}", "grow": f"0.35 + 0.75 * {EASE}", "behind": True},
    "Smoke": {"material": "MI_FX_Billow", "burst": 14, "after": 0.05, "life": (0.4, 0.55), "wide": (50, 80), "tall": (32, 46), "at": f"{OUT} * rand(30.0) + {LOW}",
              "speed": f"{OUT} * (60.0 + rand(110.0)) + float3(0, 0, 10.0 + rand(16.0))", "drag": 2.0, "tilt": 25, "colour": SOOT,
              "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 9, "life": (0.3, 0.6), "wide": (3, 6), "tall": (14, 28), "at": f"{AROUND} * 8.0",
               "speed": f"{AROUND} * (90.0 + rand(130.0)) + float3(0, 0, 60.0 + rand(100.0))", "drag": 1.6, "falls": -800, "along": True,
               "colour": f"{DEEP} * (3.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}

#: A COAL GROWS DEEP IN THE MUZZLE from 0.4 s before the shot, which comes 0.5 s after the Sentinel begins; sparks fall out of it.
SIEGE_GLOW = {
    "Heat": {"material": "MI_FX_Glow", "burst": 1, "after": 0.1, "life": (0.46, 0.46), "wide": (96, 96), "tall": (96, 96), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{FIRE} * 1.6", "alpha": "{age} * {age} * (1.0 - pow({age}, 10.0))", "grow": "0.5 + 0.5 * {age}", "behind": True},
    "Light": {"light": 220.0, "burst": 1, "after": 0.1, "life": (0.46, 0.46), "wide": (1, 1), "tall": (1, 1), "at": "float3(12.0, 0, 0)", "follows": True,
              "colour": f"{FIRE} * 16.0", "alpha": "{age} * {age} * (1.0 - pow({age}, 10.0))", "grow": "1.0"},
    "Bore": {"material": "MI_FX_Glow", "burst": 2, "after": 0.1, "life": (0.43, 0.46), "wide": (30, 30), "tall": (30, 30), "at": "float3(-12.0, 0, 0)", "follows": True,
             "colour": f"({FIRE} * 0.8 + 0.2) * 8.0", "alpha": "{age} * (1.0 - pow({age}, 10.0))", "grow": "0.5 + 0.5 * {age}"},
    "Falls": {"material": "MI_FX_Ember", "rate": 26, "life": (0.3, 0.55), "wide": (4, 7), "tall": (8, 16), "at": f"{AROUND} * 7.0",
              "speed": f"{OUT} * 15.0", "falls": -700, "along": True, "colour": f"{FIRE} * (6.0 + rand(8.0))",
              "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
}
#: IT FIRES: one short flash forward, sparks, and dirty smoke that is pushed out to both sides. The coal is out 0.3 s later.
SIEGE_FIRE = {
    "Coal": {"material": "MI_FX_Glow", "burst": 2, "life": (0.3, 0.3), "wide": (30, 30), "tall": (30, 30), "at": "float3(-12.0, 0, 0)", "follows": True,
             "colour": f"({FIRE} * 0.8 + 0.2) * 8.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.4 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (150, 150), "tall": (150, 150), "at": "float3(12.0, 0, 0)",
              "follows": True, "colour": f"({FIRE} * 0.7 + 0.3) * 9.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 360.0, "burst": 1, "life": (0.18, 0.18), "wide": (1, 1), "tall": (1, 1), "at": "float3(20.0, 0, 0)", "follows": True, "colour": f"{FIRE} * 24.0",
              "alpha": "1.0 - {age}", "grow": "1.0"},
    "Tongue": {"material": "MI_FX_Flame", "burst": 6, "life": (0.09, 0.18), "wide": (24, 40), "tall": (80, 140), "at": "float3(20.0, 0, 0)",
               "speed": f"float3(420.0 + rand(260.0), 0, 0) + {ACROSS} * rand(60.0)", "follows": True, "drag": 4.0, "along": True,
               "colour": f"{FIRE} * (0.9 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.5 * {EASE}"},
    "Smoke": {"material": "MI_FX_Billow", "burst": 10, "life": (0.4, 0.6), "wide": (40, 70), "tall": (40, 70), "at": "float3(10.0, 0, 0)",
              "speed": f"float3(60.0 + rand(120.0), 0, 0) + {ACROSS} * (50.0 + rand(60.0)) + float3(0, 0, 20.0)", "follows": True, "drag": 2.5,
              "tilt": 180, "colour": f"{ASH} * 1.1", "alpha": "1.0 - {age}", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 16, "life": (0.25, 0.6), "wide": (3, 6), "tall": (18, 36), "at": "float3(14.0, 0, 0)",
               "speed": f"float3(220.0 + rand(300.0), 0, 0) + {ACROSS} * rand(130.0)", "follows": True, "drag": 2.0, "falls": -500, "along": True,
               "colour": f"{FIRE} * (7.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: A HEAVY LUMP OF SLAG: plates of dark crust with bright orange between them, and a white-hot front, that sheds drops of molten stone. Little smoke, and brown, where the
#: Succubus's is black: from the first moment one can tell the two.
SIEGE_FLIGHT = {
    "Sparks": {"material": "MI_FX_Ember", "rate": 90, "life": (0.06, 0.16), "wide": (3, 6), "tall": (18, 38), "at": f"{ACROSS} * rand(18.0) - float3(10.0, 0, 0)",
               "speed": f"float3(-180.0 - rand(420.0), 0, 0) + {ACROSS} * rand(70.0)", "follows": True, "along": True,
               "colour": f"{SLAG} * (2.0 + rand(2.4))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Light": {"light": 280.0, "rate": 14, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -20.0)", "follows": True,
              "colour": f"{SLAG} * 6.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    # THE LUMP: 45 cm of dark crust, and between its pieces it glows bright orange. Two of them, that show each other's seams at the edge.
    "Heat": {"material": "MI_FX_Glow", "rate": 20, "life": (0.12, 0.16), "wide": (110, 124), "tall": (110, 124), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{SLAG} * 0.7", "alpha": UP_AND_DOWN, "grow": "1.0", "behind": True},
    "Lump": {"material": "MI_FX_Slag", "rate": 24, "life": (0.125, 0.125), "wide": (56, 56), "tall": (56, 56), "at": f"float3(fmod({NUMBER}, 2.0) * -9.0, 0, 0)",
             "speed": "float3(1.0, 0.0, 0.0)", "follows": True, "along": True, "colour": f"{SLAG} * float3(0.09, 0.062, 0.045)", "alpha": "1.0 - 0.0 * {age}",
             "grow": f"1.0 - 0.1 * fmod({NUMBER}, 2.0) + 0.0 * {{age}}"},
    # WHITE-HOT IN FRONT, as the page says, and no lamp: a low ragged heat on its forward side.
    "Front": {"material": "MI_FX_Flame", "rate": 46, "life": (0.07, 0.11), "wide": (12, 20), "tall": (18, 30), "at": f"{ACROSS} * rand(11.0) + float3(20.0, 0, 0)",
              "follows": True, "tilt": 180, "colour": f"{SLAG} * 1.7", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Drops": {"material": "MI_FX_Chunk", "rate": 30, "life": (0.5, 0.62), "wide": (6, 12), "tall": (11, 22), "at": f"{AROUND} * rand(14.0)",
              "speed": f"{AROUND} * (40.0 + rand(70.0)) + float3(0, 0, 50.0 + rand(80.0))", "falls": -980, "along": True, "colour": f"{SLAG} * (1.6 + rand(1.2))",
              "alpha": "1.0 - 0.3 * pow({age}, 6.0)", "grow": "1.0 - 0.2 * {age}"},
    # AND WHERE THEY LAND, a fall later, each is a flat splash that glows for a second and turns black.
    "Spots": {"material": "MI_FX_Splash", "rate": 22, "life": (1.2, 1.5), "wide": (18, 38), "tall": (18, 38),
              "at": f"{OUT} * rand(34.0) + float3(0, 0, 1.5)", "floor": True, "tilt": 180, "colour": f"{SLAG} * float3(0.8, 0.58, 0.45)",
              "alpha": "({age} < 0.35 ? 0.0 : 1.0) * (1.35 - 1.35 * {age})", "grow": "1.0"},
}
#: IT BREAKS AND SPLASHES where it stops: pieces of slag that fly on and fall, molten drops, dust. No fire stays.
SIEGE_STRIKE = {
    # WHERE THE SPLASH COMES DOWN, a fall later: flat patches that cool and turn black.
    "Spots": {"material": "MI_FX_Splash", "burst": 16, "after": 0.2, "life": (0.7, 0.95), "wide": (24, 58), "tall": (24, 58),
              "at": f"{OUT} * (8.0 + rand(74.0)) + float3(0, 0, 1.5)", "floor": True, "tilt": 180, "colour": f"{SLAG} * float3(0.9, 0.65, 0.5)",
              "alpha": "1.0 - {age}", "grow": "0.85 + 0.15 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 6.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 300.0, "burst": 1, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10.0)", "colour": f"{SLAG} * 11.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Pieces": {"material": "MI_FX_Slag", "burst": 7, "follows": True, "life": (0.45, 0.8), "wide": (10, 22), "tall": (12, 26), "at": f"{AROUND} * rand(14.0)",
               "speed": f"{AROUND} * (40.0 + rand(200.0)) + float3(30.0, 0, 110.0 + rand(160.0))", "drag": 0.8, "falls": -980, "tilt": 180, "spin": 620,
               "colour": f"{SLAG} * float3(0.09, 0.062, 0.045)", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.8 * pow({age}, 5.0)"},
    "Drops": {"material": "MI_FX_Chunk", "burst": 34, "follows": True, "life": (0.35, 0.7), "wide": (4, 13), "tall": (12, 30), "at": f"{AROUND} * rand(16.0)",
              "speed": f"{AROUND} * (15.0 + rand(250.0)) + float3(20.0, 0, 50.0 + rand(210.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": f"{SLAG} * (1.6 + rand(2.4))", "alpha": "1.0 - 0.4 * pow({age}, 4.0)", "grow": "1.0 - 0.5 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 9, "life": (0.12, 0.26), "wide": (34, 56), "tall": (50, 86), "at": f"{AROUND} * 8.0",
             "speed": f"{AROUND} * (110.0 + rand(110.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
    "Dust": {"material": "MI_FX_Billow", "burst": 10, "life": (0.35, 0.5), "wide": (44, 70), "tall": (28, 42), "at": f"{OUT} * rand(24.0) + {LOW}",
             "speed": f"{OUT} * (70.0 + rand(90.0)) + float3(0, 0, 12.0)", "drag": 2.0, "tilt": 25, "colour": f"{DUST_COLOUR} * 0.8",
             "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
}
#: PITCH: black, with a dull shine where the light falls on it.
PITCH = f"({ASH} * 0.5 + float3(0.03, 0.027, 0.025))"
#: THE MORTAR IS FIRED UPWARD with a short dull flash and a thick ball of black smoke, where Siege Bolt's shot is bright and flat.
MORTAR_FIRE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (110, 110), "tall": (110, 110), "at": "float3(10, 0, 10)", "follows": True,
              "colour": f"{SLAG} * 3.5", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 260.0, "burst": 1, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(10, 0, 20)", "colour": f"{SLAG} * 6.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Smoke": {"material": "MI_FX_Billow", "burst": 16, "follows": True, "life": (0.4, 0.6), "wide": (46, 84), "tall": (46, 84), "at": f"{AROUND} * rand(12.0)",
              "speed": f"{AROUND} * (50.0 + rand(60.0)) + float3(50.0 + rand(60.0), 0, 90.0 + rand(140.0))", "drag": 2.2, "tilt": 180, "colour": SOOT,
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.9 * {EASE}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 10, "follows": True, "life": (0.2, 0.5), "wide": (3, 6), "tall": (14, 26), "at": f"{AROUND} * 8.0",
               "speed": f"{AROUND} * 90.0 + float3(110.0, 0, 200.0 + rand(200.0))", "drag": 1.4, "falls": -900, "along": True,
               "colour": f"{DEEP} * (4.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
}
#: A BLACK BALL OF BURNING PITCH: lumps that are nearly black, small dark flames that lick back over it, a thick trail of black smoke.
#: Its shadow on the floor grows darker and wider as it comes down: `UCataclysmEnemyShotLook` keeps `User.Floor` true while it climbs and falls.
MORTAR_FLIGHT = {
    "Shadow": {"material": "MI_FX_Billow", "rate": 60, "life": (0.05, 0.05), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 1.0)", "floor": True,
               "size": "1.0 - 0.55 * saturate(User.Floor / 500.0)", "colour": "float3(0.0, 0.0, 0.0)", "alpha": "0.75 + 0.0 * {age}", "grow": "1.0", "behind": True},
    "Smoke": {"material": "MI_FX_Billow", "rate": 90, "life": (0.4, 0.6), "wide": (56, 100), "tall": (56, 100), "at": f"{AROUND} * rand(14.0)",
              "speed": f"{AROUND} * rand(26.0) + float3(0, 0, 14.0 + rand(26.0))", "drag": 0.8, "tilt": 180, "colour": SOOT,
              "alpha": "min(1.0, {age} * 10.0) * (1.0 - {age} * {age})", "grow": f"0.45 + 0.75 * {EASE}", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 80, "life": (0.1, 0.24), "wide": (14, 30), "tall": (30, 66), "at": f"{ACROSS} * rand(20.0) - float3(6.0, 0, 0)",
              "speed": f"float3(-90.0 - rand(260.0), 0, 0) + {ACROSS} * rand(40.0)", "follows": True, "along": True,
              "colour": f"{DEEP} * (0.35 + rand(0.45))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Pitch": {"material": "MI_FX_Chunk", "rate": 48, "life": (0.16, 0.16), "wide": (34, 34), "tall": (36, 36), "at": f"{LUMP} * 13.0",
              "speed": f"{LUMP}", "follows": True, "along": True, "colour": PITCH, "alpha": "1.0 - 0.0 * {age}", "grow": f"0.85 + 0.25 * frac({PIECE} * 0.37) + 0.0 * {{age}}"},
    "Seams": {"material": "MI_FX_FlameDeep", "rate": 34, "life": (0.1, 0.18), "wide": (12, 22), "tall": (16, 32), "at": f"{ACROSS} * rand(17.0) - float3(rand(14.0), 0, 0)",
              "follows": True, "tilt": 180, "colour": f"{DEEP} * 1.1", "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0"},
}
#: Pitch burns with a smoke that is grey without a trace of red: some clouds paler, so that the ball is round on a dark floor too.
PITCH_SMOKE = "float3(0.013, 0.0125, 0.012)"
#: ONE PALE YELLOW FLASH AND THICK SMOKE over the circle it strikes, made for a radius of 300 cm. Lumps of pitch fly and fall; nothing stays burning.
MORTAR_STRIKE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.09, 0.09), "wide": (520, 520), "tall": (420, 420), "at": "float3(0, 0, 40)",
              "colour": "float3(7.0, 5.4, 2.4)", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 520.0, "burst": 1, "life": (0.22, 0.22), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 60)", "colour": "float3(22.0, 17.0, 8.0)",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Burst": {"material": "MI_FX_FlameDeep", "burst": 18, "life": (0.12, 0.24), "wide": (60, 110), "tall": (120, 210), "at": f"{OUT} * 20.0 + float3(0, 0, 20)",
              "speed": f"{OUT} * (420.0 + rand(520.0)) + float3(0, 0, 80.0 + rand(160.0))", "drag": 6.0, "along": True, "colour": "float3(1.0, 0.62, 0.22) * (0.7 + rand(0.5))",
              "alpha": "1.0 - {age}", "grow": f"0.4 + 0.7 * {EASE}"},
    "Pitch": {"material": "MI_FX_Chunk", "burst": 20, "life": (0.5, 0.9), "wide": (12, 32), "tall": (16, 40), "at": f"{OUT} * rand(30.0) + float3(0, 0, 20)",
              "speed": f"{OUT} * (60.0 + rand(260.0)) + float3(0, 0, 180.0 + rand(260.0))", "drag": 0.5, "falls": -980, "tilt": 180, "spin": 540,
              "colour": PITCH, "alpha": "1.0 - 0.0 * {age}", "grow": "1.0 - pow({age}, 5.0)"},
    "Roll": {"material": "MI_FX_Billow", "burst": 34, "after": 0.03, "life": (0.45, 0.65), "wide": (130, 200), "tall": (50, 76), "at": f"{OUT} * (20.0 + rand(60.0)) + {LOW}",
             "speed": f"{OUT} * (260.0 + rand(420.0)) + float3(0, 0, 10.0 + rand(30.0))", "drag": 3.2, "tilt": 20, "colour": SOOT,
             "alpha": "1.0 - {age}", "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
    # A DENSE BALL where it strikes: each cloud is half see-through, and many lie over each other. Never higher than 1.2 m, gone after 0.8 s.
    "Smoke": {"material": "MI_FX_Billow", "burst": 40, "after": 0.03, "life": (0.6, 0.75), "wide": (110, 150), "tall": (70, 100),
              "at": f"{OUT} * rand(80.0) + {skills.on_the_floor('16.0 + rand(24.0)')}", "speed": f"{OUT} * (40.0 + rand(130.0)) + float3(0, 0, 20.0 + rand(25.0))",
              "drag": 2.5, "tilt": 25, "colour": f"{PITCH_SMOKE} * (0.5 + rand(1.5))", "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.55 * {EASE}", "behind": True},
}
#: THE BARREL BURSTS in the Sentinel's death `Death_Backfires`: a coal swells in the mouth, and at 0.55 s of the movement slag is thrown out of it.
#: The smoke that follows comes out where the torn mouth is by then. Nothing lies on the floor, and all is gone two seconds after the burst.
BACKFIRES_AT = 0.55
SENTINEL_BACKFIRES = {
    "Coal": {"material": "MI_FX_Glow", "burst": 2, "after": 0.15, "life": (0.42, 0.42), "wide": (44, 44), "tall": (44, 44), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{SLAG} * 6.0", "alpha": "{age} * (1.0 - pow({age}, 14.0))", "grow": "0.4 + 0.6 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": BACKFIRES_AT, "life": (0.08, 0.08), "wide": (170, 170), "tall": (170, 170), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 7.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 420.0, "burst": 1, "after": BACKFIRES_AT, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 13.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Slag": {"material": "MI_FX_Slag", "burst": 9, "after": BACKFIRES_AT, "life": (0.6, 1.1), "wide": (14, 32), "tall": (16, 38), "at": f"{AROUND} * 12.0",
             "speed": f"{AROUND} * (140.0 + rand(220.0)) + float3(0, 0, 150.0 + rand(170.0))", "drag": 0.7, "falls": -980, "tilt": 180, "spin": 560,
             "colour": f"{SLAG} * float3(0.09, 0.062, 0.045)", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.8 * pow({age}, 5.0)"},
    "Drops": {"material": "MI_FX_Chunk", "burst": 36, "after": BACKFIRES_AT, "life": (0.45, 1.0), "wide": (5, 15), "tall": (13, 32), "at": f"{AROUND} * 8.0",
              "speed": f"{AROUND} * (40.0 + rand(340.0)) + float3(0, 0, 110.0 + rand(170.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": f"{SLAG} * (1.6 + rand(2.4))", "alpha": "1.0 - pow({age}, 3.0)", "grow": "1.0 - 0.4 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 8, "after": BACKFIRES_AT, "life": (0.12, 0.28), "wide": (32, 52), "tall": (54, 92), "at": f"{AROUND} * 8.0",
             "speed": f"{AROUND} * (120.0 + rand(110.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
    "Smoke": {"material": "MI_FX_Billow", "burst": 14, "after": BACKFIRES_AT + 0.03, "life": (0.5, 0.8), "wide": (60, 104), "tall": (60, 104), "at": f"{AROUND} * rand(20.0)",
              "speed": f"{AROUND} * (60.0 + rand(60.0)) + float3(0, 0, 60.0 + rand(60.0))", "drag": 1.4, "tilt": 180, "colour": SOOT,
              "alpha": "1.0 - {age}", "grow": f"0.45 + 0.85 * {EASE}", "behind": True},
    "Reek": {"material": "MI_FX_Billow", "burst": 9, "after": BACKFIRES_AT + 0.3, "life": (0.4, 0.6), "wide": (40, 72), "tall": (40, 72), "at": f"{AROUND} * rand(12.0)",
             "speed": f"{AROUND} * rand(26.0) + float3(0, 0, 70.0 + rand(60.0))", "drag": 0.8, "tilt": 180, "colour": SOOT,
             "alpha": "0.85 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}

SYSTEMS = {"NS_Soulfire_Gather": SOULFIRE_GATHER, "NS_Soulfire_Flight": SOULFIRE_FLIGHT, "NS_Soulfire_Strike": SOULFIRE_STRIKE,
           "NS_SiegeBolt_Glow": SIEGE_GLOW, "NS_SiegeBolt_Fire": SIEGE_FIRE, "NS_SiegeBolt_Flight": SIEGE_FLIGHT,
           "NS_SiegeBolt_Strike": SIEGE_STRIKE, "NS_Mortar_Fire": MORTAR_FIRE, "NS_Mortar_Flight": MORTAR_FLIGHT, "NS_Mortar_Strike": MORTAR_STRIKE,
           "NS_Sentinel_Backfires": SENTINEL_BACKFIRES}
#: An effect of more emitters than the first gets an editor of its own; the others share one up to the second and third.
ALONE_ABOVE, MOST_EMITTERS, MOST_EFFECTS = 6, 12, 4


class EnemySystem(skills.System):
    def save(self) -> None:
        summary = str(skills.tool("GetSystemSummary", system=skills.asset(self.path)))
        lacking = [emitter for emitter in SYSTEMS[self.name] if emitter not in summary]
        if lacking:
            skills.stop(f"{self.name} has no emitter {', '.join(lacking)}")
        if not unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False):
            skills.stop(f"Could not save {self.path}")
        content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
        file = content / "Effects" / "Systems" / "Enemies" / f"{self.name}.uasset"
        if not file.is_file() or time.time() - file.stat().st_mtime > 120:
            skills.stop(f"{file} was not written")
        unreal.log(f"Built {self.path}: {len(SYSTEMS[self.name])} emitters, {file.stat().st_size} bytes.")


def for_this_editor(lacking: list[str]) -> list[str]:
    """Which of the effects that have no file one editor builds: the first, and the small ones after it that still fit."""
    now = lacking[:1]
    if not now or len(SYSTEMS[now[0]]) > ALONE_ABOVE:
        return now
    for name in lacking[1:]:
        emitters = len(SYSTEMS[name])
        if emitters <= ALONE_ABOVE and len(now) < MOST_EFFECTS and emitters + sum(len(SYSTEMS[one]) for one in now) <= MOST_EMITTERS:
            now.append(name)
    return now


def build() -> None:
    lacking = [name for name in SYSTEMS if not unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{name}")]
    now = for_this_editor(lacking)
    later = [name for name in lacking if name not in now]
    skills.FOLDER, skills.SYSTEMS, skills.System = FOLDER, {name: SYSTEMS[name] for name in now}, EnemySystem
    skills.EFFECT_TYPE = "/Game/Effects/EffectTypes/FXT_Enemy.FXT_Enemy"
    skills.build()
    unreal.log(f"STILL TO BUILD, START IT AGAIN: {', '.join(later)}" if later else "None is left to build.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the enemies' effects raised {type(error).__name__}: {error}")
        sys.exit(1)
