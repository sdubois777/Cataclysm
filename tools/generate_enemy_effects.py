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
from generate_skill_effects import ASH, EASE, FIRE, NUMBER, OUT, ROUND  # noqa: E402

FOLDER = "/Game/Effects/Systems/Enemies"
#: Every direction, spread evenly, where `OUT` lies flat.
HIGH = f"(2.0 * frac({NUMBER} * 0.618034) - 1.0)"
AROUND = f"float3(cos({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), sin({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), {HIGH})"
#: Across a flight, for what streams back along it.
ACROSS = f"float3(0.0, cos({ROUND}), sin({ROUND}))"
#: A SPELL'S FIRE: the type's own colour with most of its yellow taken out, so it is dark red and never orange.
DEEP = f"({FIRE} * float3(0.75, 0.26, 0.2))"
#: Nearly white, and only ever small.
WHITE = f"({FIRE} * 0.35 + float3(0.65, 0.6, 0.55))"
#: SMOKE THAT IS BLACK and not grey, on any floor.
SOOT = f"({ASH} * 0.45)"
UP_AND_DOWN = "sin({age} * 3.14159)"

#: FIRE GATHERS OVER THE OPEN PALM for the half second of the wind-up. Its heart is made once and grows until it is thrown.
SOULFIRE_GATHER = {
    "Heat": {"material": "MI_FX_Glow", "burst": 1, "life": (0.6, 0.6), "wide": (130, 130), "tall": (130, 130), "at": "float3(0, 0, 14.0)",
             "follows": True, "colour": f"{DEEP} * 1.2", "alpha": "{age} * (1.0 - pow({age}, 8.0))", "grow": "0.35 + 0.65 * {age}", "behind": True},
    "Light": {"light": 260.0, "burst": 1, "life": (0.6, 0.6), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 16.0)", "follows": True,
              "colour": f"{DEEP} * 16.0", "alpha": "{age} * (1.0 - pow({age}, 8.0))", "grow": "1.0"},
    "Heart": {"material": "MI_FX_Glow", "burst": 2, "life": (0.56, 0.6), "wide": (34, 34), "tall": (34, 34), "at": "float3(0, 0, 14.0)",
              "follows": True, "colour": f"{WHITE} * 7.0", "alpha": "min(1.0, {age} * 4.0) * (1.0 - pow({age}, 10.0))", "grow": f"0.12 + 0.88 * {EASE}"},
    "Drawn": {"material": "MI_FX_Ember", "rate": 90, "life": (0.16, 0.26), "wide": (3, 6), "tall": (16, 34),
              "at": f"{AROUND} * (48.0 + rand(16.0)) + float3(0, 0, 14.0)", "speed": f"{AROUND} * -210.0", "follows": True, "along": True,
              "colour": f"{DEEP} * (7.0 + rand(8.0))", "alpha": "min(1.0, {age} * 4.0)", "grow": "1.0 - 0.6 * {age}"},
    "Flames": {"material": "MI_FX_FlameDeep", "rate": 60, "life": (0.16, 0.32), "wide": (18, 32), "tall": (32, 62),
               "at": f"{AROUND} * rand(11.0) + float3(0, 0, 12.0)", "speed": f"{OUT} * rand(24.0) + float3(0, 0, 70.0 + rand(80.0))",
               "follows": True, "drag": 1.0, "along": True, "colour": f"{DEEP} * (1.3 + rand(0.8))", "alpha": "1.0 - {age}",
               "grow": f"0.45 + 0.7 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "rate": 22, "life": (0.4, 0.8), "wide": (26, 46), "tall": (26, 46),
              "at": f"{OUT} * rand(8.0) + float3(0, 0, 34.0)", "speed": f"{OUT} * rand(16.0) + float3(0, 0, 60.0 + rand(50.0))", "drag": 0.8,
              "tilt": 180, "colour": SOOT, "alpha": "0.8 * min(1.0, {age} * 5.0) * (1.0 - {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
}
#: A FLAMING FIREBALL: a small heart that is nearly white, torn dark red flames that stream back from it, and a long tail of black smoke.
SOULFIRE_FLIGHT = {
    "Smoke": {"material": "MI_FX_Smoke", "rate": 85, "life": (0.75, 1.35), "wide": (46, 80), "tall": (46, 80),
              "at": f"{AROUND} * rand(12.0) + float3(0, 0, 6.0)", "speed": f"{AROUND} * rand(24.0) + float3(0, 0, 22.0 + rand(28.0))", "drag": 0.8,
              "tilt": 180, "colour": SOOT, "alpha": "0.92 * min(1.0, {age} * 8.0) * (1.0 - {age})", "grow": f"0.45 + 0.95 * {EASE}", "behind": True},
    # RAGS OF FIRE THAT ARE TORN OFF and go out in the smoke.
    "Rags": {"material": "MI_FX_FlameDeep", "rate": 75, "life": (0.16, 0.42), "wide": (22, 46), "tall": (46, 92),
             "at": f"{AROUND} * rand(17.0)", "speed": f"{AROUND} * (20.0 + rand(70.0)) + float3(0, 0, 40.0 + rand(60.0))",
             "drag": 1.5, "tilt": 180, "colour": f"{DEEP} * (1.1 + rand(0.9))", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    "Heat": {"material": "MI_FX_Glow", "rate": 12, "life": (0.2, 0.26), "wide": (190, 220), "tall": (190, 220), "at": "float3(-10.0, 0, 0)",
             "follows": True, "colour": f"{DEEP} * 0.9", "alpha": UP_AND_DOWN, "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Light": {"light": 420.0, "rate": 14, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -20.0)", "follows": True,
              "colour": f"{DEEP} * 15.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Torn": {"material": "MI_FX_FlameDeep", "rate": 150, "life": (0.12, 0.26), "wide": (24, 44), "tall": (60, 118),
             "at": f"{ACROSS} * rand(17.0) + float3(12.0 - rand(16.0), 0, 0)", "speed": f"float3(-260.0 - rand(260.0), 0, 0) + {ACROSS} * (20.0 + rand(70.0))",
             "follows": True, "along": True, "colour": f"{DEEP} * (1.5 + rand(1.1))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.45 * {age}"},
    "Heart": {"material": "MI_FX_Glow", "rate": 26, "life": (0.09, 0.14), "wide": (46, 58), "tall": (46, 58), "at": f"{ACROSS} * rand(3.0) + float3(7.0, 0, 0)",
              "follows": True, "colour": f"{WHITE} * 6.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Sparks": {"material": "MI_FX_Ember", "rate": 55, "life": (0.3, 0.75), "wide": (3, 6), "tall": (12, 28), "at": f"{AROUND} * rand(18.0)",
               "speed": f"{AROUND} * (40.0 + rand(120.0)) + float3(0, 0, 30.0)", "drag": 1.2, "falls": -420, "along": True,
               "colour": f"{DEEP} * (7.0 + rand(9.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: IT BURSTS where it stops: a white blink, dark red fire thrown about, and more smoke than fire.
SOULFIRE_STRIKE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (130, 130), "tall": (130, 130), "at": "float3(0, 0, 0)",
              "colour": f"{WHITE} * 10.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 380.0, "burst": 1, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10.0)", "colour": f"{DEEP} * 26.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Fire": {"material": "MI_FX_FlameDeep", "burst": 16, "life": (0.2, 0.48), "wide": (30, 54), "tall": (52, 98), "at": f"{AROUND} * rand(12.0)",
             "speed": f"{AROUND} * (110.0 + rand(130.0)) + float3(0, 0, 50.0 + rand(50.0))", "drag": 5.0, "along": True,
             "colour": f"{DEEP} * (1.5 + rand(1.0))", "alpha": "1.0 - {age}", "grow": f"0.35 + 0.75 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.05, "life": (0.7, 1.3), "wide": (52, 86), "tall": (52, 86), "at": f"{AROUND} * rand(20.0)",
              "speed": f"{AROUND} * 40.0 + float3(0, 0, 45.0 + rand(50.0))", "drag": 1.0, "tilt": 180, "colour": SOOT,
              "alpha": "0.9 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 22, "life": (0.3, 0.8), "wide": (3, 6), "tall": (16, 34), "at": f"{AROUND} * 8.0",
               "speed": f"{AROUND} * (120.0 + rand(240.0)) + float3(0, 0, 80.0 + rand(120.0))", "drag": 1.4, "falls": -800, "along": True,
               "colour": f"{DEEP} * (8.0 + rand(10.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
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
    "Smoke": {"material": "MI_FX_Dust", "burst": 10, "life": (0.6, 1.2), "wide": (40, 70), "tall": (40, 70), "at": "float3(10.0, 0, 0)",
              "speed": f"float3(60.0 + rand(120.0), 0, 0) + {ACROSS} * (50.0 + rand(60.0)) + float3(0, 0, 20.0)", "follows": True, "drag": 2.5,
              "tilt": 180, "colour": f"{ASH} * 1.1", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 16, "life": (0.25, 0.6), "wide": (3, 6), "tall": (18, 36), "at": "float3(14.0, 0, 0)",
               "speed": f"float3(220.0 + rand(300.0), 0, 0) + {ACROSS} * rand(130.0)", "follows": True, "drag": 2.0, "falls": -500, "along": True,
               "colour": f"{FIRE} * (7.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: A HEAVY LUMP OF SLAG: a dark, turning body with a white-hot front, that sheds drops of molten stone. Little smoke, and brown, where the
#: Succubus's is black: from the first moment one can tell the two.
SIEGE_FLIGHT = {
    "Haze": {"material": "MI_FX_Dust", "rate": 34, "life": (0.35, 0.65), "wide": (30, 52), "tall": (30, 52), "at": f"{AROUND} * rand(10.0) + float3(0, 0, 4.0)",
             "speed": f"{AROUND} * rand(20.0) + float3(0, 0, 20.0)", "tilt": 180, "colour": f"{ASH} * 1.0",
             "alpha": "0.45 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
    "Heat": {"material": "MI_FX_Glow", "rate": 12, "life": (0.2, 0.26), "wide": (150, 170), "tall": (150, 170), "at": "float3(6.0, 0, 0)",
             "follows": True, "colour": f"{FIRE} * 0.75", "alpha": UP_AND_DOWN, "grow": "0.9 + 0.2 * {age}", "behind": True},
    "Light": {"light": 340.0, "rate": 14, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(10.0, 0, -20.0)", "follows": True,
              "colour": f"{FIRE} * 11.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    # FIRE PRESSED FLAT AGAINST IT by the flight: short, where the Succubus's streams far behind.
    "Skin": {"material": "MI_FX_Flame", "rate": 60, "life": (0.08, 0.16), "wide": (18, 32), "tall": (38, 64),
             "at": f"{ACROSS} * (12.0 + rand(8.0)) + float3(10.0, 0, 0)", "speed": f"float3(-230.0 - rand(160.0), 0, 0) - {ACROSS} * 30.0", "follows": True,
             "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
    "Lump": {"material": "MI_FX_Chunk", "rate": 30, "life": (0.14, 0.18), "wide": (46, 56), "tall": (50, 62), "at": f"{ACROSS} * rand(5.0) - float3(4.0, 0, 0)",
             "follows": True, "tilt": 180, "spin": 300, "colour": f"{FIRE} * 0.9", "alpha": "min(1.0, " + UP_AND_DOWN + " * 3.0)", "grow": "1.0"},
    "Front": {"material": "MI_FX_Glow", "rate": 26, "life": (0.09, 0.14), "wide": (36, 46), "tall": (36, 46), "at": f"{ACROSS} * rand(6.0) + float3(20.0, 0, 0)",
              "follows": True, "colour": f"({FIRE} * 0.45 + 0.55) * 8.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Drops": {"material": "MI_FX_Ember", "rate": 42, "life": (0.35, 0.5), "wide": (7, 13), "tall": (12, 24), "at": f"{AROUND} * rand(12.0) - float3(0, 0, 8.0)",
              "speed": f"{AROUND} * rand(50.0)", "falls": -980, "along": True, "colour": f"({FIRE} * 0.85 + 0.15) * (6.0 + rand(6.0))",
              "alpha": "1.0 - pow({age}, 6.0)", "grow": "1.0 - 0.25 * {age}"},
    # AND WHERE THEY LAND, a fall later, small spots of it cool on the floor.
    "Spots": {"material": "MI_FX_Ember", "rate": 26, "life": (1.1, 1.8), "wide": (9, 20), "tall": (9, 20),
              "at": f"{OUT} * rand(24.0) + float3(0, 0, 1.5)", "floor": True, "colour": f"{FIRE} * (3.0 + rand(3.0))",
              "alpha": "({age} < 0.28 ? 0.0 : 1.0) * (1.0 - {age})", "grow": "1.0 - 0.3 * {age}"},
}
#: IT BREAKS AND SPLASHES where it stops: pieces of slag that fly on and fall, molten drops, dust. No fire stays.
SIEGE_STRIKE = {
    # WHERE THE SPLASH COMES DOWN, a fall later: spots that cool on the floor.
    "Spots": {"material": "MI_FX_Ember", "burst": 16, "after": 0.3, "life": (0.9, 1.6), "wide": (12, 34), "tall": (12, 34),
              "at": f"{OUT} * (18.0 + rand(62.0)) + float3(0, 0, 1.5)", "floor": True, "colour": f"{FIRE} * (3.0 + rand(3.0))",
              "alpha": "1.0 - {age}", "grow": "1.0 - 0.25 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)",
              "colour": f"({FIRE} * 0.6 + 0.4) * 10.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 360.0, "burst": 1, "life": (0.35, 0.35), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10.0)", "colour": f"{FIRE} * 22.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Pieces": {"material": "MI_FX_Chunk", "burst": 14, "follows": True, "life": (0.5, 0.95), "wide": (12, 26), "tall": (14, 32), "at": f"{AROUND} * 10.0",
               "speed": f"{AROUND} * (120.0 + rand(200.0)) + float3(70.0, 0, 130.0 + rand(150.0))", "drag": 0.8, "falls": -980, "tilt": 180, "spin": 620,
               "colour": f"{FIRE} * 0.9", "alpha": "1.0 - pow({age}, 4.0)", "grow": "1.0 - 0.3 * {age}"},
    "Drops": {"material": "MI_FX_Ember", "burst": 26, "follows": True, "life": (0.35, 0.8), "wide": (5, 11), "tall": (14, 30), "at": f"{AROUND} * 8.0",
              "speed": f"{AROUND} * (140.0 + rand(230.0)) + float3(40.0, 0, 90.0 + rand(150.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": f"({FIRE} * 0.85 + 0.15) * (6.0 + rand(7.0))", "alpha": "1.0 - pow({age}, 3.0)", "grow": "1.0 - 0.4 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 7, "life": (0.12, 0.26), "wide": (30, 48), "tall": (46, 78), "at": f"{AROUND} * 8.0",
             "speed": f"{AROUND} * (90.0 + rand(90.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
    "Dust": {"material": "MI_FX_Dust", "burst": 10, "life": (0.6, 1.2), "wide": (44, 76), "tall": (44, 76), "at": f"{AROUND} * rand(16.0)",
             "speed": f"{AROUND} * (50.0 + rand(50.0)) + float3(0, 0, 30.0)", "drag": 1.6, "tilt": 180, "colour": f"{ASH} * 1.1",
             "alpha": "0.6 * (1.0 - {age})", "grow": f"0.45 + 0.85 * {EASE}", "behind": True},
}
#: THE BARREL BURSTS in the Sentinel's death `Death_Backfires`: a coal swells in the mouth, and at 0.55 s of the movement slag is thrown out of it.
#: The smoke that follows comes out where the torn mouth is by then. Nothing lies on the floor, and all is gone two seconds after the burst.
BACKFIRES_AT = 0.55
SENTINEL_BACKFIRES = {
    "Coal": {"material": "MI_FX_Glow", "burst": 2, "after": 0.15, "life": (0.42, 0.42), "wide": (44, 44), "tall": (44, 44), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"({FIRE} * 0.8 + 0.2) * 8.0", "alpha": "{age} * (1.0 - pow({age}, 14.0))", "grow": "0.4 + 0.6 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": BACKFIRES_AT, "life": (0.08, 0.08), "wide": (170, 170), "tall": (170, 170), "at": "float3(0, 0, 0)",
              "colour": f"({FIRE} * 0.6 + 0.4) * 10.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 420.0, "burst": 1, "after": BACKFIRES_AT, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)",
              "colour": f"{FIRE} * 24.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Slag": {"material": "MI_FX_Chunk", "burst": 16, "after": BACKFIRES_AT, "life": (0.6, 1.1), "wide": (14, 32), "tall": (16, 38), "at": f"{AROUND} * 12.0",
             "speed": f"{AROUND} * (140.0 + rand(220.0)) + float3(0, 0, 150.0 + rand(170.0))", "drag": 0.7, "falls": -980, "tilt": 180, "spin": 560,
             "colour": f"{FIRE} * 0.9", "alpha": "1.0 - pow({age}, 4.0)", "grow": "1.0 - 0.3 * {age}"},
    "Drops": {"material": "MI_FX_Ember", "burst": 28, "after": BACKFIRES_AT, "life": (0.45, 1.0), "wide": (5, 11), "tall": (16, 34), "at": f"{AROUND} * 8.0",
              "speed": f"{AROUND} * (160.0 + rand(260.0)) + float3(0, 0, 110.0 + rand(170.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": f"({FIRE} * 0.85 + 0.15) * (6.0 + rand(7.0))", "alpha": "1.0 - pow({age}, 3.0)", "grow": "1.0 - 0.4 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 8, "after": BACKFIRES_AT, "life": (0.12, 0.28), "wide": (32, 52), "tall": (54, 92), "at": f"{AROUND} * 8.0",
             "speed": f"{AROUND} * (120.0 + rand(110.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 14, "after": BACKFIRES_AT + 0.03, "life": (0.9, 1.7), "wide": (60, 104), "tall": (60, 104), "at": f"{AROUND} * rand(20.0)",
              "speed": f"{AROUND} * (60.0 + rand(60.0)) + float3(0, 0, 60.0 + rand(60.0))", "drag": 1.4, "tilt": 180, "colour": SOOT,
              "alpha": "0.92 * (1.0 - {age})", "grow": f"0.45 + 0.85 * {EASE}", "behind": True},
    "Reek": {"material": "MI_FX_Smoke", "burst": 9, "after": BACKFIRES_AT + 0.3, "life": (0.7, 1.4), "wide": (40, 72), "tall": (40, 72), "at": f"{AROUND} * rand(12.0)",
             "speed": f"{AROUND} * rand(26.0) + float3(0, 0, 70.0 + rand(60.0))", "drag": 0.8, "tilt": 180, "colour": SOOT,
             "alpha": "0.85 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}

SYSTEMS = {"NS_Soulfire_Gather": SOULFIRE_GATHER, "NS_Soulfire_Flight": SOULFIRE_FLIGHT, "NS_Soulfire_Strike": SOULFIRE_STRIKE,
           "NS_SiegeBolt_Glow": SIEGE_GLOW, "NS_SiegeBolt_Fire": SIEGE_FIRE, "NS_SiegeBolt_Flight": SIEGE_FLIGHT,
           "NS_SiegeBolt_Strike": SIEGE_STRIKE, "NS_Sentinel_Backfires": SENTINEL_BACKFIRES}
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
