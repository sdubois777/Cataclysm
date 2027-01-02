"""Build the effects of the enemies' attacks, one for each entry of `SYSTEMS`, as `docs/Enemy_Looks.md` says they look.

    python tools/run_editor_shares.py --allow-rendering tools/generate_enemy_effects.py

`generate_skill_effects.py` says how an effect is built and what each word of an emitter means; this uses its builder and holds
the enemies' numbers only. It builds those that have no file: to build one anew, remove its `.uasset` from
`game/Content/Effects/Systems/Enemies/` and run it again.

ONLY A FEW IN ONE EDITOR, which gives no memory back before it ends. The builder of `generate_skill_effects.py` chooses them, and reads
`CATACLYSM_CLAIMS`, by which several editors share them out.

DEATH'S BOSS, The Cursed Abomination, has the last part of this file to itself and is made of Death's own dry matter (`generate_death_effects.py`).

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

import generate_death_effects as death  # noqa: E402 -- they lie beside this file, and the editor does not look there
import generate_skill_effects as skills  # noqa: E402
from generate_skill_effects import ALONG, ASH, EASE, FIRE, NUMBER, OUT, ROUND  # noqa: E402

FOLDER = "/Game/Effects/Systems/Enemies"
#: Every direction, spread evenly, where `OUT` lies flat.
HIGH = f"(2.0 * frac({NUMBER} * 0.618034) - 1.0)"
AROUND = f"float3(cos({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), sin({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), {HIGH})"
#: Across a flight, for what streams back along it.
ACROSS = f"float3(0.0, cos({ROUND}), sin({ROUND}))"
#: A SPELL'S FIRE: the type's own colour with most of its yellow taken out, so it is dark red and never orange.
DEEP = f"({FIRE} * float3(0.75, 0.26, 0.2))"
#: The thin yellow rim round Soulfire's white heart.
RIM = f"({FIRE} * float3(1.0, 1.75, 1.6))"
#: WHAT MOLTEN SLAG GLOWS IN: orange (255, 110, 25), and never yellow. Much brighter than once this colour the camera turns it yellow.
SLAG = f"({FIRE} * float3(1.0, 1.02, 0.9))"
#: `MI_FX_Slag` draws its cracks 25 times as bright as this, and the plates of crust about as bright.
CRUST = f"({SLAG} * 0.046)"
#: A drop of it in the air, orange to its edge.
MOLTEN = f"({SLAG} * (0.75 + rand(0.25)))"
#: MOLTEN STONE THAT GOES DARK: `M_FX_Spot` lets it grow dim from its edge inward. Never bright red.
COOLING = f"({SLAG} * 0.68 + float3(0.0, 0.025, 0.008))"
#: Smoke that is black without a trace of red: a machine's, and burning pitch's. Some clouds paler, so that it is round on a dark floor too.
BLACK = "(float3(0.011, 0.0106, 0.0102) * (0.5 + rand(1.6)))"
#: Nearly white, and only ever small.
WHITE = f"({FIRE} * 0.35 + float3(0.65, 0.6, 0.55))"
#: Burning pitch as it bursts: 255, 236 and 170 of 255 as a picture shows it.
PALE = "float3(1.0, 0.42, 0.12)"
#: DROPS OF IT, each 3 to 25 cm long: a third are round lumps, a third threads and a third torn blobs. `M_FX_Drop` chooses.
DROP = f"pow(frac({NUMBER} * 0.7548777 + 0.2), 1.6)"
DROPS = {"material": "M_FX_Drop", "wide": (1, 1), "tall": (1, 1), "size": f"(5.0 + 20.0 * {DROP}) * {skills.S}"}
#: SMOKE THAT IS BLACK and not grey, on any floor.
SOOT = f"({ASH} * 0.12 + 0.0025)"
#: SMOKE NEVER HIDES A PERSON, by the coordinating session's rule of 2026-12-24: it is thin and gone after half a second, and where a shot strikes
#: there is no cloud at all since 2026-12-31 (`SYSTEMS` below), so nothing a strike leaves stands above the knee.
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
    "Smoke": {"material": "MI_FX_Smoke", "rate": 34, "life": (0.3, 0.5), "wide": (30, 54), "tall": (30, 54),
              "at": f"{OUT} * rand(8.0) + float3(0, 0, 34.0)", "speed": f"{OUT} * rand(16.0) + float3(0, 0, 60.0 + rand(50.0))", "drag": 0.8,
              "tilt": 180, "colour": SOOT, "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age} * {age})", "grow": f"0.5 + 0.9 * {EASE}", "behind": True},
    "Heart": {"material": "MI_FX_Glow", "burst": 2, "life": (0.52, 0.54), "wide": (34, 34), "tall": (34, 34), "at": "float3(0, 0, 14.0)",
              "follows": True, "colour": f"{WHITE} * 7.0", "alpha": "min(1.0, {age} * 4.0) * (1.0 - pow({age}, 12.0))", "grow": f"0.12 + 0.88 * {EASE}"},
}
#: A FLAMING FIREBALL: a small heart that is nearly white, torn dark red flames that stream back from it, and a long tail of black smoke.
SOULFIRE_FLIGHT = {
    "Smoke": {"material": "MI_FX_Smoke", "rate": 90, "life": (0.35, 0.55), "wide": (56, 100), "tall": (56, 100),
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
            "follows": True, "colour": f"{RIM} * 1.6", "alpha": UP_AND_DOWN, "grow": "1.0"},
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
    # NO CLOUD WHERE A SHOT STRIKES (2026-12-31): its place is 1 m across, and a place under 1.2 m has sparks, chips and drops only. Nothing a strike
    # leaves stands above the knee (the owner, 2026-12-24).
    "Sparks": {"material": "MI_FX_Ember", "burst": 9, "life": (0.3, 0.6), "wide": (3, 6), "tall": (14, 28), "at": f"{AROUND} * 8.0",
               "speed": f"{AROUND} * (90.0 + rand(130.0)) + float3(0, 0, 60.0 + rand(100.0))", "drag": 1.6, "falls": -800, "along": True,
               "colour": f"{DEEP} * (3.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}

#: A COAL GROWS DEEP IN THE MUZZLE from 0.4 s before the shot, which comes 0.5 s after the Sentinel begins; sparks fall out of it.
SIEGE_GLOW = {
    "Heat": {"material": "MI_FX_Glow", "burst": 1, "after": 0.1, "life": (0.46, 0.46), "wide": (96, 96), "tall": (96, 96), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{FIRE} * 1.6", "alpha": "{age} * {age} * (1.0 - pow({age}, 10.0))", "grow": "0.5 + 0.5 * {age}", "behind": True},
    "Light": {"light": 220.0, "burst": 1, "after": 0.1, "life": (0.46, 0.46), "wide": (1, 1), "tall": (1, 1), "at": "float3(12.0, 0, 0)", "follows": True,
              "colour": f"{FIRE} * 5.3", "alpha": "{age} * {age} * (1.0 - pow({age}, 10.0))", "grow": "1.0"},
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
    "Light": {"light": 360.0, "burst": 1, "life": (0.18, 0.18), "wide": (1, 1), "tall": (1, 1), "at": "float3(20.0, 0, 0)", "follows": True, "colour": f"{FIRE} * 8.0",
              "alpha": "1.0 - {age}", "grow": "1.0"},
    "Tongue": {"material": "MI_FX_Flame", "burst": 6, "life": (0.09, 0.18), "wide": (24, 40), "tall": (80, 140), "at": "float3(20.0, 0, 0)",
               "speed": f"float3(420.0 + rand(260.0), 0, 0) + {ACROSS} * rand(60.0)", "follows": True, "drag": 4.0, "along": True,
               "colour": f"{FIRE} * (0.9 + rand(0.5))", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.5 * {EASE}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 10, "life": (0.4, 0.6), "wide": (40, 70), "tall": (40, 70), "at": "float3(10.0, 0, 0)",
              "speed": f"float3(60.0 + rand(120.0), 0, 0) + {ACROSS} * (50.0 + rand(60.0)) + float3(0, 0, 20.0)", "follows": True, "drag": 2.5,
              "tilt": 180, "colour": BLACK, "alpha": "1.0 - {age}", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 16, "life": (0.25, 0.6), "wide": (3, 6), "tall": (18, 36), "at": "float3(14.0, 0, 0)",
               "speed": f"float3(220.0 + rand(300.0), 0, 0) + {ACROSS} * rand(130.0)", "follows": True, "drag": 2.0, "falls": -500, "along": True,
               "colour": f"{FIRE} * (7.0 + rand(8.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: A HEAVY LUMP OF SLAG: large plates of dark crust, orange only in the cracks between them, and a small white-hot front, that sheds drops of
#: molten stone. It leaves no smoke, where the Succubus's leaves much: from the first moment one can tell the two.
SIEGE_FLIGHT = {
    "Sparks": {"material": "MI_FX_Ember", "rate": 90, "life": (0.06, 0.16), "wide": (3, 6), "tall": (18, 38), "at": f"{ACROSS} * rand(18.0) - float3(10.0, 0, 0)",
               "speed": f"float3(-180.0 - rand(420.0), 0, 0) + {ACROSS} * rand(70.0)", "follows": True, "along": True,
               "colour": f"{SLAG} * (1.2 + rand(1.2))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    "Light": {"light": 280.0, "rate": 14, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -20.0)", "follows": True,
              "colour": f"{SLAG} * 2.0", "alpha": UP_AND_DOWN, "grow": "1.0"},
    # THE LUMP: 45 cm of dark crust in large plates, and only the cracks between them glow. ONE PLACE, so that the next stands where the last did.
    "Heat": {"material": "MI_FX_Glow", "rate": 20, "life": (0.12, 0.16), "wide": (110, 124), "tall": (110, 124), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{SLAG} * 0.3", "alpha": UP_AND_DOWN, "grow": "1.0", "behind": True},
    "Lump": {"material": "MI_FX_Slag", "rate": 24, "life": (0.09, 0.09), "wide": (64, 64), "tall": (64, 64), "at": "float3(0, 0, 0)",
             "speed": "float3(1.0, 0.0, 0.0)", "follows": True, "along": True, "colour": CRUST, "alpha": "1.0 - 0.0 * {age}",
             "grow": "1.0"},
    # WHITE-HOT IN FRONT, as the page says, and no lamp: a low ragged heat on its forward side.
    "Front": {"material": "MI_FX_Flame", "rate": 40, "life": (0.07, 0.11), "wide": (8, 13), "tall": (12, 20), "at": f"{ACROSS} * rand(8.0) + float3(21.0, 0, 0)",
              "follows": True, "tilt": 180, "colour": f"{SLAG} * 1.7", "alpha": UP_AND_DOWN, "grow": "1.0"},
    "Drops": DROPS | {"rate": 30, "life": (0.5, 0.62), "at": f"{AROUND} * rand(14.0)",
              "speed": f"{AROUND} * (40.0 + rand(70.0)) + float3(0, 0, 50.0 + rand(80.0))", "falls": -980, "along": True, "colour": MOLTEN,
              "alpha": "1.0 - 0.3 * pow({age}, 6.0)", "grow": "1.0 - 0.2 * {age}"},
    # AND WHERE THEY LAND, a fall later, each is a flat splash that glows for a second and turns black.
    "Spots": {"material": "M_FX_Spot", "rate": 22, "life": (1.2, 1.5), "wide": (6, 15), "tall": (9, 22),
              "at": f"{OUT} * rand(34.0) + float3(0, 0, 1.5)", "floor": True, "tilt": 180, "colour": COOLING,
              "alpha": "({age} < 0.35 ? 0.0 : 1.0) * (1.54 - 1.54 * {age})", "grow": "1.0"},
}
#: IT BREAKS AND SPLASHES where it stops: pieces of slag that fly on and fall, molten drops, dust. No fire stays.
SIEGE_STRIKE = {
    # WHERE THE SPLASH COMES DOWN, a fall later, on away from whoever shot: drops of 4 to 25 cm, close together where the bolt hit and fewer farther
    # out. Their glow is dark within a second, and the black crust goes after that.
    "Spots": {"material": "M_FX_Spot", "burst": 24, "after": 0.2, "life": (1.2, 1.4), "follows": True, "floor": True, "tilt": 180, "wide": (1, 1), "tall": (1, 1),
              "size": f"(4.0 + 21.0 * rand(1.0) * rand(1.0)) * {skills.S}",
              "at": "float3(rand(125.0) * rand(1.0) - 10.0, (rand(130.0) - 65.0) * rand(1.0), 1.5)", "colour": COOLING, "alpha": "1.0 - {age}", "grow": "1.0 - 0.0 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (120, 120), "tall": (120, 120), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 4.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 300.0, "burst": 1, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 10.0)", "colour": f"{SLAG} * 3.7",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Pieces": {"material": "MI_FX_Slag", "burst": 7, "follows": True, "life": (0.45, 0.8), "wide": (10, 22), "tall": (12, 26), "at": f"{AROUND} * rand(14.0)",
               "speed": f"{AROUND} * (40.0 + rand(200.0)) + float3(30.0, 0, 110.0 + rand(160.0))", "drag": 0.8, "falls": -980, "tilt": 180, "spin": 620,
               "colour": CRUST, "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.8 * pow({age}, 5.0)"},
    "Drops": DROPS | {"burst": 34, "follows": True, "life": (0.35, 0.7), "at": f"{AROUND} * rand(16.0)",
              "speed": f"{AROUND} * (15.0 + rand(250.0)) + float3(20.0, 0, 50.0 + rand(210.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": MOLTEN, "alpha": "1.0 - 0.4 * pow({age}, 4.0)", "grow": "1.0 - 0.5 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 9, "life": (0.12, 0.26), "wide": (34, 56), "tall": (50, 86), "at": f"{AROUND} * 8.0",
             "speed": f"{AROUND} * (110.0 + rand(110.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
}
#: PITCH: black, with a dull shine where the light falls on it.
PITCH = "float3(0.21, 0.19, 0.175)"
#: THE MORTAR IS FIRED UPWARD with a short dull flash and a thick ball of black smoke, where Siege Bolt's shot is bright and flat.
MORTAR_FIRE = {
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (110, 110), "tall": (110, 110), "at": "float3(10, 0, 10)", "follows": True,
              "colour": f"{RIM} * 3.5", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Light": {"light": 260.0, "burst": 1, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": "float3(10, 0, 20)", "colour": f"{RIM} * 2.0",
              "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 16, "follows": True, "life": (0.4, 0.6), "wide": (46, 84), "tall": (46, 84), "at": f"{AROUND} * rand(12.0)",
              "speed": f"{AROUND} * (50.0 + rand(60.0)) + float3(50.0 + rand(60.0), 0, 90.0 + rand(140.0))", "drag": 2.2, "tilt": 180, "colour": BLACK,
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
    "Smoke": {"material": "MI_FX_Smoke", "rate": 90, "life": (0.4, 0.6), "wide": (56, 100), "tall": (56, 100), "at": f"{AROUND} * rand(14.0)",
              "speed": f"{AROUND} * rand(26.0) + float3(0, 0, 14.0 + rand(26.0))", "drag": 0.8, "tilt": 180, "colour": BLACK,
              "alpha": "min(1.0, {age} * 10.0) * (1.0 - {age} * {age})", "grow": f"0.45 + 0.75 * {EASE}", "behind": True},
    "Licks": {"material": "MI_FX_FlameDeep", "rate": 80, "life": (0.1, 0.24), "wide": (14, 30), "tall": (30, 66), "at": f"{ACROSS} * rand(20.0) - float3(6.0, 0, 0)",
              "speed": f"float3(-90.0 - rand(260.0), 0, 0) + {ACROSS} * rand(40.0)", "follows": True, "along": True,
              "colour": f"{DEEP} * (0.35 + rand(0.45))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
    # ONE LUMP, made anew 48 times a second: `MI_FX_Lump` is always the same stone, where a chip takes another of sixteen at each birth and would flicker.
    "Pitch": {"material": "MI_FX_Lump", "rate": 48, "life": (0.16, 0.16), "wide": (34, 34), "tall": (36, 36), "at": f"{LUMP} * 13.0",
              "speed": f"{LUMP}", "follows": True, "along": True, "colour": PITCH, "alpha": "1.0 - 0.0 * {age}", "grow": f"0.85 + 0.25 * frac({PIECE} * 0.37) + 0.0 * {{age}}"},
    "Seams": {"material": "MI_FX_FlameDeep", "rate": 34, "life": (0.1, 0.18), "wide": (12, 22), "tall": (16, 32), "at": f"{ACROSS} * rand(17.0) - float3(rand(14.0), 0, 0)",
              "follows": True, "tilt": 180, "colour": f"{DEEP} * 1.1", "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0"},
}
#: LUMPS OF CRUST OUT OF THE PITCH, ten at most, 6 to 25 cm. All of a lump follows from its number: `Lumps` flies until it lands, `Hops` is the
#: same lump from there on, and `Cracks` the glow in it for its first 0.3 seconds.
FATE = f"frac({NUMBER} * 0.7548777 + 0.15)"
UP = f"(190.0 + 150.0 * frac({NUMBER} * 0.5698403 + 0.6))"
OUTWARD = f"(70.0 + 210.0 * frac({NUMBER} * 0.618034 + 0.25))"
FALLS = -980.0
#: When it lands: gravity is the same at every size, and a larger mortar throws higher.
LANDS = f"({UP} * {skills.S} / 490.0)"
ON_FLOOR = skills.on_the_floor("7.0")
LUMP_SIZE = f"float2(5.5 + 15.0 * {FATE}, 7.0 + 18.0 * {FATE}) * {skills.S}"
THROWN = {"burst": 10, "wide": (1, 1), "tall": (1, 1), "size": LUMP_SIZE, "at": f"{OUT} * 14.0 + {ON_FLOOR}", "speed": f"{OUT} * {OUTWARD} + float3(0, 0, {UP})",
          "falls": FALLS, "spin": 420}
#: The stone of a crust in the light of the room, in the colour it is told since 2026-12-30 (`MI_FX_Lump` is a broken stone lit from four sides; before,
#: its picture never reached its own colour and it was told up to 0.48, which is nearly white now). No part above about 0.22.
LIT = "(float3(0.185, 0.167, 0.153) * (0.8 + rand(0.4)))"
#: SIX LARGE PUFFS, the farther ones first, so that the nearer are drawn over them. Where each stands when the ball has its size, from its middle.
PUFF = f"float3(45.0 - 18.0 * {NUMBER}, 44.0 * cos(2.5 * {NUMBER} + 0.5), 10.0 * sin(1.9 * {NUMBER}))"
#: The fourth stands in the middle and goes last: the ball thins from outside inward.
ENDS = f"(1.2 - 0.2 * min(1.0, abs({NUMBER} - 3.0)))"
#: ONE FILLED FLASH, pale yellow with its folds seen and white only in its middle third, 2.75 m wide; it goes out from 0.05 to 0.1 s, by the approved
#: page ("One pale yellow flash, thick smoke; nothing stays burning."). Under it from the first moment ONE DENSE BALL OF BLACK SMOKE nearly as wide:
#: a flash twice as wide as its smoke was seen to jump (2026-12-24). 2.7 m when the flash ends, 3 m after 0.6 s, not seen through; it thins from then on and is gone after 1.2. Its middle comes to 80 to 100 cm above the floor, so that it hides the legs of whoever stands in it. Made for
#: a radius of 300 cm.
MORTAR_STRIKE = {
    "Flash": {"material": "M_FX_Puff", "burst": 2, "life": (0.1, 0.1), "wide": (415, 415), "tall": (400, 400), "at": f"{OUT} * 14.0 * {NUMBER} + float3(0, 0, 14)",
              "size": f"{skills.S} * (1.0 - 0.45 * {NUMBER})", "colour": f"{PALE} * (2.4 + 2.6 * {NUMBER})",
              "alpha": f"(1.0 - 0.42 * {NUMBER}) * saturate((1.0 - {{age}}) / 0.5)", "grow": "0.92 + 0.08 * {age}"},
    "Light": {"light": 230.0, "burst": 1, "life": (0.08, 0.08), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 50)", "colour": f"{PALE} * 5.0",
              "alpha": "1.0 - 0.5 * {age}", "grow": "1.0"},
    "Smoke": {"material": "M_FX_Puff", "burst": 6, "life": (1.2, 1.2), "wide": (255, 285), "tall": (255, 285), "at": f"{PUFF} * 0.75 + {skills.on_the_floor('46.0')}",
              "speed": f"{PUFF} * 1.75 + float3(0, 0, 186.0)", "drag": 3.0, "colour": "float3(0.062, 0.0605, 0.059) * (0.85 + rand(0.3))",
              "alpha": f"saturate(({ENDS} - Particles.Age) / 0.4) + 0.0 * {{age}}",
              "grow": "0.86 + 0.14 * (1.0 - pow(1.0 - {age}, 12.0))", "behind": True},
    "Lumps": THROWN | {"material": "MI_FX_Lump", "life": (0.8, 0.8), "colour": LIT, "alpha": "1.0 - 0.0 * {age}", "grow": f"step(Particles.Age, {LANDS})"},
    # ONE BOUNCE. IT IS THERE FROM THE START AND NOT SEEN before the lump has landed: a particle can only begin at one time for all of them.
    "Hops": THROWN | {"material": "MI_FX_Lump", "life": (1.1, 1.1), "colour": LIT, "at": f"{OUT} * (14.0 + {OUTWARD} * 0.6 * {LANDS}) + {ON_FLOOR} - float3(0, 0, 1.3 * {UP} * {LANDS})",
                      "speed": f"{OUT} * {OUTWARD} * 0.4 + float3(0, 0, 2.3 * {UP})", "alpha": f"step({LANDS}, Particles.Age) * (1.0 - 0.0 * {{age}})",
                      "grow": f"saturate(({LANDS} * 1.45 - Particles.Age) / 0.12) + 0.0 * {{age}}"},
    "Cracks": THROWN | {"material": "MI_FX_Slag", "life": (0.3, 0.3), "colour": CRUST, "alpha": "1.0 - 0.0 * {age}", "grow": "1.0"},
}
#: THE BARREL BURSTS in the Sentinel's death `Death_Backfires`: a coal swells in the mouth, and at 0.55 s of the movement slag is thrown out of it.
#: The smoke that follows comes out where the torn mouth is by then. Nothing lies on the floor, and all is gone two seconds after the burst.
BACKFIRES_AT = 0.55
SENTINEL_BACKFIRES = {
    "Coal": {"material": "MI_FX_Glow", "burst": 2, "after": 0.15, "life": (0.42, 0.42), "wide": (44, 44), "tall": (44, 44), "at": "float3(0, 0, 0)", "follows": True,
             "colour": f"{SLAG} * 6.0", "alpha": "{age} * (1.0 - pow({age}, 14.0))", "grow": "0.4 + 0.6 * {age}"},
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "after": BACKFIRES_AT, "life": (0.08, 0.08), "wide": (255, 255), "tall": (255, 255), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 5.0", "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Light": {"light": 630.0, "burst": 1, "after": BACKFIRES_AT, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)",
              "colour": f"{SLAG} * 6.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    "Slag": {"material": "MI_FX_Slag", "burst": 9, "after": BACKFIRES_AT, "life": (0.6, 1.1), "wide": (21, 48), "tall": (24, 57), "at": f"{AROUND} * 18.0",
             "speed": f"{AROUND} * (210.0 + rand(330.0)) + float3(0, 0, 190.0 + rand(210.0))", "drag": 0.7, "falls": -980, "tilt": 180, "spin": 560,
             "colour": CRUST, "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.8 * pow({age}, 5.0)"},
    "Drops": DROPS | {"burst": 36, "after": BACKFIRES_AT, "life": (0.45, 1.0), "at": f"{AROUND} * 12.0",
              "speed": f"{AROUND} * (60.0 + rand(510.0)) + float3(0, 0, 140.0 + rand(210.0))", "drag": 0.8, "falls": -980, "along": True,
              "colour": MOLTEN, "alpha": "1.0 - 0.7 * pow({age}, 3.0)", "grow": "1.0 - 0.4 * {age}"},
    "Fire": {"material": "MI_FX_Flame", "burst": 8, "after": BACKFIRES_AT, "life": (0.12, 0.28), "wide": (48, 78), "tall": (81, 138), "at": f"{AROUND} * 12.0",
             "speed": f"{AROUND} * (180.0 + rand(165.0))", "drag": 4.0, "along": True, "colour": f"{FIRE} * (0.8 + rand(0.4))", "alpha": "1.0 - {age}",
             "grow": f"0.5 + 0.6 * {EASE}"},
    # SOFT GREY, one body: fourteen that flew apart at one speed, nearly black, were a black star (the coordinating session, 2026-12-31).
    "Smoke": {"material": "MI_FX_Smoke", "burst": 8, "after": BACKFIRES_AT + 0.03, "life": (0.6, 0.8), "wide": (130, 200), "tall": (120, 180), "at": f"{AROUND} * rand(34.0)",
              "speed": f"{AROUND} * (12.0 + rand(120.0)) + float3(0, 0, 50.0 + rand(70.0))", "drag": 1.4, "tilt": 180, "colour": "float3(0.030, 0.028, 0.027) * (0.9 + rand(0.2))",
              "alpha": "0.5 * (1.0 - {age} * {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    "Reek": {"material": "MI_FX_Smoke", "burst": 9, "after": BACKFIRES_AT + 0.3, "life": (0.4, 0.6), "wide": (40, 72), "tall": (40, 72), "at": f"{AROUND} * rand(12.0)",
             "speed": f"{AROUND} * rand(26.0) + float3(0, 0, 70.0 + rand(60.0))", "drag": 0.8, "tilt": 180, "colour": BLACK,
             "alpha": "0.85 * min(1.0, {age} * 6.0) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}

#: ---------------------------------------------------------------------------------------------------------------------------- THE SIEGE COMMANDER, WAR
#: A MAN'S WEAPONS: powder that flashes pale for five frames, iron, mud, and smoke dyed the red-brown of dried blood so that his signal is never taken for a
#: shell's own. Nothing glows after the flash. What is wider than three metres is thin after 0.35 s and gone at 0.9 (`skills.thins`), and no strike leaves
#: anything above 50 cm after 0.3 s.
EARTH = "lerp(float3(0.040, 0.029, 0.019), float3(0.135, 0.100, 0.066), rand(1.0))"
#: Mud with water in it is darker and has a light side: the shared earth was black on this floor.
MUD = "lerp(float3(0.060, 0.044, 0.030), float3(0.165, 0.124, 0.084), rand(1.0))"
MUD_DUST = "lerp(float3(0.070, 0.055, 0.041), float3(0.190, 0.152, 0.112), rand(1.0))"
POWDER = "float3(1.0, 0.86, 0.62)"
POWDER_SMOKE = "lerp(float3(0.070, 0.067, 0.064), float3(0.200, 0.192, 0.180), rand(1.0))"
SIGNAL = "lerp(float3(0.075, 0.020, 0.012), float3(0.185, 0.056, 0.034), rand(1.0))"
IRON = "float3(0.050, 0.049, 0.050)"
PAPER = "lerp(float3(0.250, 0.205, 0.140), float3(0.420, 0.360, 0.260), rand(1.0))"
FADES = "1.0 - {age} * {age} * {age} * {age}"


def powder_flash(wide: float, at: str, late: float = 0.0) -> dict:
    """Five frames, pale and not orange."""
    return {"material": "MI_FX_Glow", "burst": 1, "after": late, "life": (0.08, 0.08), "wide": (wide, wide), "tall": (wide * 0.7, wide * 0.7), "at": at, "front": True,
            "colour": f"{POWDER} * 6.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"}


def powder_light(far: float, at: str, late: float = 0.0) -> dict:
    return {"light": far, "burst": 1, "after": late, "life": (0.1, 0.1), "wide": (1, 1), "tall": (1, 1), "at": at, "colour": f"{POWDER} * 14.0", "alpha": "1.0 - {age}", "grow": "1.0"}


def clods(burst: int, at: str, speed: str, wide: tuple = (7, 20), **more) -> dict:
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.45, 0.85), "wide": wide, "tall": (wide[0] * 1.2, wide[1] * 1.3), "at": at, "speed": speed, "falls": FALLS, "drag": 0.25,
            "tilt": 180, "spin": 420, "colour": MUD, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"} | more


#: SPLASHES OF WET EARTH: long drops that fly and fall, which is what tells mud from dust.
def splashes(burst: int, at: str, speed: str, **more) -> dict:
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.3, 0.6), "wide": (5, 11), "tall": (26, 64), "at": at, "speed": speed, "falls": FALLS, "drag": 0.4, "along": True,
            "colour": MUD, "alpha": FADES, "grow": "1.0 - 0.3 * {age}"} | more


#: HE FIRES UPWARD: a small flash, and the dyed smoke is driven out of the barrel straight up.
COMMANDER_SIGNAL_FIRE = {
    "Flash": powder_flash(85.0, "float3(0, 0, 10.0)"),
    "Light": powder_light(260.0, "float3(0, 0, 20.0)"),
    "Driven": {"material": "MI_FX_Smoke", "burst": 7, "life": (0.5, 0.8), "wide": (46, 78), "tall": (56, 92), "at": f"{OUT} * rand(6.0) + float3(0, 0, 12.0)",
               "speed": f"{OUT} * rand(34.0) + float3(0.0, 0.0, 70.0 + 420.0 * frac({NUMBER} * 0.618034))", "drag": 3.2, "tilt": 180, "colour": SIGNAL,
               "alpha": "0.55 * (1.0 - {age}) * (1.0 - {age})", "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
    "Sparks": {"material": "MI_FX_Ember", "burst": 9, "life": (0.12, 0.3), "wide": (3, 5), "tall": (16, 34), "at": "float3(0, 0, 14.0)", "speed": f"{OUT} * rand(90.0) + float3(0, 0, 240.0 + rand(380.0))",
               "drag": 1.5, "falls": -900, "along": True, "colour": f"{POWDER} * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
#: THE SMOKING BALL, which the game carries up and down: one dark lump and a rope of the dyed smoke that stays where it was made and drifts.
COMMANDER_SIGNAL_FLIGHT = {
    "Ball": {"material": "MI_FX_Lump", "rate": 48, "life": (0.06, 0.06), "wide": (20, 20), "tall": (20, 20), "at": "float3(0, 0, 0)", "follows": True, "speed": "float3(0, 0, 0)",
             "colour": IRON, "alpha": "1.0 - 0.0 * {age}", "grow": "1.0 + 0.0 * {age}"},
    "Rope": {"material": "MI_FX_Smoke", "rate": 85, "life": (0.55, 0.9), "wide": (34, 62), "tall": (34, 62), "at": f"{AROUND} * rand(7.0)", "speed": f"{AROUND} * rand(18.0) + float3(14.0, 20.0, 10.0)",
             "drag": 0.8, "tilt": 180, "colour": SIGNAL, "alpha": "0.55 * min(1.0, {age} * 9.0) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
    "Fuse": {"material": "MI_FX_Ember", "rate": 40, "life": (0.06, 0.14), "wide": (3, 5), "tall": (8, 18), "at": "float3(0, 0, 0)", "speed": f"{AROUND} * (60.0 + rand(90.0))", "along": True,
             "colour": f"{POWDER} * 5.0", "alpha": "1.0 - {age}", "grow": "1.0"},
}
#: IT OPENS AT THE FIRST CIRCLE, 300 cm: the dyed smoke runs outward over the ground to the circle's edge and drifts off. Never so thick that the player is not seen in it.
COMMANDER_SIGNAL_OPENS = {
    "Flash": powder_flash(70.0, skills.on_the_floor("20.0")),
    "Runs": skills.thrown_dust(290.0, SIGNAL, 0.34),
    "Rises": {"material": "MI_FX_Smoke", "burst": 5, "life": (0.7, 0.9), "wide": (150, 210), "tall": (110, 150), "at": f"{OUT} * 55.0 + " + skills.on_the_floor("40.0"),
              "speed": f"{OUT} * 40.0 + float3(30.0, 42.0, 24.0)", "drag": 1.0, "tilt": 180, "colour": SIGNAL, "alpha": skills.thins(0.8, 0.4, 0.28), "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
}
#: A SHELL COMES DOWN: a black ball with a thin grey streak behind it, seen for a third of a second.
COMMANDER_SHELL_FALLS = {
    "Ball": COMMANDER_SIGNAL_FLIGHT["Ball"] | {"wide": (34, 34), "tall": (34, 34)},
    "Streak": {"material": "MI_FX_Smoke", "rate": 120, "life": (0.14, 0.24), "wide": (20, 32), "tall": (60, 90), "at": f"{AROUND} * rand(4.0)", "speed": "float3(0, 0, 40.0)", "along": True,
               "colour": POWDER_SMOKE, "alpha": "0.4 * (1.0 - {age})", "grow": "0.7 + 0.5 * {age}", "behind": True},
}
#: IT STRIKES, 300 cm: mud goes up in a crown and out to the circle's edge. The crown has fallen below 50 cm after 0.3 s; clods roll on.
COMMANDER_SHELL_STRIKE = {
    "Flash": powder_flash(210.0, skills.on_the_floor("30.0")),
    "Light": powder_light(420.0, skills.on_the_floor("60.0")),
    "Crown": splashes(34, f"{OUT} * (20.0 + rand(60.0)) + " + skills.on_the_floor("10.0"), f"{OUT} * (150.0 + rand(520.0)) + float3(0.0, 0.0, 110.0 + rand(150.0))", life=(0.28, 0.46)),
    "Clods": clods(22, f"{OUT} * rand(50.0) + " + skills.on_the_floor("8.0"), f"{OUT} * (170.0 + rand(430.0)) + float3(0.0, 0.0, 90.0 + rand(130.0))"),
    "Thrown": skills.thrown_dust(300.0, MUD_DUST, 0.36),
    "Edge": clods(20, f"{OUT} * (250.0 + rand(40.0)) + " + skills.on_the_floor("4.0"), f"{OUT} * (20.0 + rand(70.0)) + float3(0.0, 0.0, 60.0 + rand(90.0))", (4, 10), after=0.07, life=(0.25, 0.45)),
}
#: BEFORE THE LINE OF SHIELDS, 1200 cm across its own Y: a low roll of mud it presses along, for as long as it walks. It goes with the line.
ROW_AT = f"(frac({NUMBER} * 0.618034) - 0.5) * 1160.0"
COMMANDER_LINE = {
    "Roll": {"material": "MI_FX_Dust", "rate": 30, "life": (0.45, 0.7), "wide": (150, 220), "tall": (80, 120), "at": f"float3(64.0 + rand(20.0), {ROW_AT}, 0.0) + " + skills.on_the_floor("24.0"),
             "speed": "float3(70.0, (rand(2.0) - 1.0) * 30.0, 12.0)", "follows": True, "drag": 1.5, "tilt": 180, "colour": MUD_DUST, "alpha": "0.3 * sin({age} * 3.14159)",
             "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
    "Kicked": clods(1, f"float3(50.0 + rand(24.0), {ROW_AT}, 0.0) + " + skills.on_the_floor("5.0"), "float3(90.0 + rand(160.0), (rand(2.0) - 1.0) * 60.0, 70.0 + rand(120.0))", (4, 12),
                    life=(0.25, 0.45), follows=True) | {"rate": 60},
    "Pressed": splashes(1, f"float3(46.0, {ROW_AT}, 0.0) + " + skills.on_the_floor("4.0"), "float3(140.0 + rand(150.0), (rand(2.0) - 1.0) * 40.0, 50.0 + rand(70.0))", life=(0.18, 0.3),
                        follows=True) | {"rate": 46},
}
for _part in ("Kicked", "Pressed"):
    del COMMANDER_LINE[_part]["burst"]
#: A SHIELD STRIKES SOMEBODY: dull and broad, chips of its paint and mud off the one struck, no fire.
COMMANDER_LINE_HITS = {
    "Ring": {"material": "MI_FX_Ring", "burst": 1, "life": (0.14, 0.14), "wide": (105, 105), "tall": (150, 150), "at": "float3(0, 0, 0)", "speed": "float3(0, 0, 0)", "colour": POWDER_SMOKE,
             "alpha": "0.5 * (1.0 - {age})", "grow": f"0.4 + 0.6 * {EASE}"},
    "Chips": clods(16, f"{AROUND} * 18.0", f"{AROUND} * (120.0 + rand(210.0)) + float3(120.0, 0.0, 60.0)", (4, 10), life=(0.3, 0.55), colour=IRON),
    "Mud": splashes(12, f"{AROUND} * 22.0", f"{AROUND} * (110.0 + rand(200.0)) + float3(150.0, 0.0, 30.0)"),
}
#: THE PISTOL: a flash at the mouth, smoke that is driven flat along the lane, and a ball one can follow with its thin grey thread.
COMMANDER_PISTOL_FIRE = {
    "Flash": powder_flash(120.0, "float3(16.0, 0, 0)"),
    "Light": powder_light(320.0, "float3(30.0, 0, 10.0)"),
    "Tongue": {"material": "MI_FX_FlameDeep", "burst": 3, "life": (0.05, 0.09), "wide": (20, 30), "tall": (70, 110), "at": "float3(30.0, 0, 0)", "speed": "float3(300.0, 0, 0)", "along": True,
               "colour": f"{POWDER} * 2.4", "alpha": "1.0 - {age}", "grow": "0.7 + 0.3 * {age}"},
    "Flat": {"material": "MI_FX_Smoke", "burst": 8, "life": (0.4, 0.75), "wide": (60, 100), "tall": (40, 62), "at": f"float3(20.0, 0, 0) + {ACROSS} * rand(5.0)",
             "speed": f"float3(90.0 + 620.0 * frac({NUMBER} * 0.618034), 0, 8.0) + {ACROSS} * rand(26.0)", "drag": 3.4, "tilt": 180, "colour": POWDER_SMOKE,
             "alpha": "0.5 * (1.0 - {age}) * (1.0 - {age})", "grow": f"0.45 + 0.9 * {EASE}", "behind": True},
}
COMMANDER_PISTOL_FLIGHT = {
    "Ball": COMMANDER_SIGNAL_FLIGHT["Ball"] | {"wide": (18, 18), "tall": (18, 18)},
    "Hot": {"material": "MI_FX_Glow", "rate": 48, "life": (0.05, 0.05), "wide": (44, 44), "tall": (30, 30), "at": "float3(-8.0, 0, 0)", "follows": True, "speed": "float3(0, 0, 0)",
            "colour": f"{POWDER} * 0.9", "alpha": "1.0 - 0.3 * {age}", "grow": "1.0", "behind": True},
    "Thread": {"material": "MI_FX_Smoke", "rate": 190, "life": (0.2, 0.34), "wide": (11, 19), "tall": (11, 19), "at": f"{AROUND} * 1.5", "speed": f"{AROUND} * rand(9.0)", "tilt": 180,
               "colour": POWDER_SMOKE, "alpha": "0.5 * (1.0 - {age})", "grow": "0.7 + 0.7 * {age}", "behind": True},
}
#: Made for a radius of 50 cm.
COMMANDER_PISTOL_STRIKE = {
    "Sparks": {"material": "MI_FX_Ember", "burst": 16, "life": (0.12, 0.32), "wide": (3, 6), "tall": (18, 40), "at": f"{AROUND} * 4.0", "speed": f"{AROUND} * (160.0 + rand(300.0)) + float3(-120.0, 0, 60.0)",
               "drag": 1.6, "falls": -900, "along": True, "colour": f"{POWDER} * (3.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    "Chips": clods(14, f"{AROUND} * 6.0", f"{AROUND} * (90.0 + rand(210.0)) + float3(-90.0, 0, 90.0)", (4, 10), life=(0.3, 0.6)),
}
#: HIS KICK, 300 cm: a fan of mud off his boot, and the ground round him jumps as far as the blow reaches.
COMMANDER_KICK = {
    "Fan": splashes(26, "float3(40.0, (rand(2.0) - 1.0) * 26.0, 0.0) + " + skills.on_the_floor("8.0"), "float3(330.0 + rand(430.0), (rand(2.0) - 1.0) * 330.0, 60.0 + rand(130.0))", life=(0.28, 0.5)),
    "Clods": clods(14, "float3(50.0, (rand(2.0) - 1.0) * 30.0, 0.0) + " + skills.on_the_floor("6.0"), "float3(260.0 + rand(330.0), (rand(2.0) - 1.0) * 240.0, 80.0 + rand(130.0))"),
    "Round": clods(24, f"{OUT} * (90.0 + rand(190.0)) + " + skills.on_the_floor("3.0"), f"{OUT} * (40.0 + rand(90.0)) + float3(0.0, 0.0, 50.0 + rand(80.0))", (4, 10), life=(0.25, 0.4)),
    "Thrown": skills.thrown_dust(290.0, MUD_DUST, 0.3),
}
#: THE MAP TEARS: scraps of old paper that turn over as they sink, and the dust of the paper.
COMMANDER_MAP_TORN = {
    "Scraps": {"material": "MI_FX_Chunk", "burst": 18, "life": (0.9, 1.6), "wide": (5, 13), "tall": (6, 17), "at": f"{AROUND} * (6.0 + rand(18.0))", "speed": f"{AROUND} * (30.0 + rand(90.0)) + float3(0, 0, 50.0)",
               "drag": 2.6, "falls": -150, "tilt": 180, "spin": 320, "colour": PAPER, "alpha": FADES, "grow": "1.0 - 0.1 * {age}"},
    "Fibres": {"material": "MI_FX_Chunk", "burst": 14, "life": (0.3, 0.6), "wide": (1.5, 3), "tall": (5, 11), "at": f"{AROUND} * rand(10.0)", "speed": f"{AROUND} * (60.0 + rand(110.0))", "drag": 3.0, "falls": -90,
               "tilt": 180, "spin": 500, "colour": PAPER, "alpha": "1.0 - {age}", "grow": "1.0"},
}
#: THE GREAT WEAPON GOES OFF behind the hill, its mouth 2.5 m wide: the largest flash of the game on this field, and smoke driven out over the hill. It stands
#: outside the field, where it hides nobody.
COMMANDER_WEAPON_FIRES = {
    "Flash": powder_flash(900.0, "float3(90.0, 0, 20.0)"),
    "Light": powder_light(2600.0, "float3(200.0, 0, 120.0)"),
    "Tongue": {"material": "MI_FX_FlameDeep", "burst": 6, "life": (0.08, 0.14), "wide": (150, 230), "tall": (360, 560), "at": "float3(140.0, 0, 20.0)", "speed": "float3(900.0, 0, 120.0)", "along": True,
               "colour": f"{POWDER} * 2.0", "alpha": "1.0 - {age}", "grow": "0.6 + 0.5 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 14, "life": (1.0, 1.7), "wide": (280, 430), "tall": (240, 360), "at": f"float3(110.0, 0, 20.0) + {ACROSS} * rand(60.0)",
              "speed": f"float3(120.0 + 980.0 * frac({NUMBER} * 0.618034), 0, 40.0 + rand(60.0)) + {ACROSS} * rand(110.0)", "drag": 2.4, "tilt": 180, "colour": POWDER_SMOKE,
              "alpha": "0.55 * (1.0 - {age}) * (1.0 - {age})", "grow": f"0.4 + 0.8 * {EASE}", "behind": True},
}
#: PALER THAN THE GROUND IT LIES OVER (War's soil is 0.09 to 0.10), and mud thrown up under a grey sky: half of it nearly black, half wet and pale. In the soil's own colour
#: neither a siege weapon's strike nor this strip was seen in its first film, 2027-01-01.
SPRAY = "float3(0.205, 0.180, 0.142)"
THROWN_MUD = "lerp(float3(0.006, 0.005, 0.004), float3(0.235, 0.205, 0.165), step(0.5, rand(1.0)) * (0.55 + rand(0.45)))"
#: A STRIP GOES UP IN MUD, one quarter of it: 1300 cm along its X and 1200 across, and the game plays four of them one after another down the strip, away from the weapon.
#: NINE HEAVY SHOTS strike each quarter: particle k of every emitter belongs to shot k mod 9, so each place has its own torn ground, its own body of spray, and mud that flies
#: on away from the weapon (-X). What is thrown has fallen below the knee after 0.3 s; the torn ground stays for two seconds and tells where it was struck.
SHOTS = 9
SHOT = f"fmod({NUMBER}, {SHOTS}.0)"
FIELD_AT = f"float3((frac({NUMBER} * 0.7548777 + 0.5) - 0.5) * 1260.0, (frac({NUMBER} * 0.5698403 + 0.5) - 0.5) * 1160.0, 0.0)"
SHOT_AT = FIELD_AT.replace(NUMBER, SHOT)
COMMANDER_STRIP_STRUCK = {
    "Light": powder_light(1100.0, skills.on_the_floor("90.0")),
    "Torn": {"material": "MI_FX_Scorch", "burst": SHOTS, "life": (1.9, 2.4), "wide": (75, 130), "tall": (210, 360), "at": f"{SHOT_AT} + float3(-60.0, 0.0, 1.0)", "follows": True, "floor": True,
             "colour": "float3(0.014, 0.011, 0.009)", "alpha": "0.88 * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.0 * {age}", "behind": True},
    "Body": {"material": "MI_FX_Burst", "burst": SHOTS, "life": (0.7, 0.85), "wide": (230, 295), "tall": (230, 295), "at": f"{SHOT_AT} + " + skills.on_the_floor("30.0"), "flat": True, "tilt": 180,
             "colour": SPRAY, "alpha": skills.thins(0.85), "grow": "0.7 + 0.3 * {age}", "behind": True},
    "Fan": splashes(SHOTS * 13, f"{SHOT_AT} + {OUT} * rand(30.0) + " + skills.on_the_floor("6.0"), f"{OUT} * (60.0 + rand(190.0)) + float3(-130.0 - rand(360.0), 0.0, 80.0 + rand(195.0))",
                    life=(0.28, 0.5), wide=(9, 21), tall=(30, 74), colour=THROWN_MUD),
    "Clods": clods(SHOTS * 6, f"{SHOT_AT} + {OUT} * rand(40.0) + " + skills.on_the_floor("6.0"), f"{OUT} * (50.0 + rand(200.0)) + float3(-90.0 - rand(260.0), 0.0, 90.0 + rand(165.0))", (14, 42), colour=THROWN_MUD),
    "Mud": {"material": "MI_FX_Dust", "burst": 9, "life": (0.75, 0.88), "wide": (330, 430), "tall": (150, 200), "at": f"{FIELD_AT} + " + skills.on_the_floor("34.0"),
            "speed": "float3((rand(2.0) - 1.0) * 120.0, (rand(2.0) - 1.0) * 120.0, 20.0)", "drag": 3.0, "tilt": 30, "spin": 10, "colour": SPRAY, "alpha": skills.thins(0.82, 0.4, 0.2),
            "grow": f"0.55 + 0.55 * {EASE}", "behind": True},
}
#: A POLE WITH ITS BLACK CLOTHS SHOOTS UP out of the dyed smoke: a small puff at its foot and the earth it breaks.
COMMANDER_CLOTHS_RISE = {
    "Puff": {"material": "MI_FX_Smoke", "burst": 4, "life": (0.5, 0.8), "wide": (95, 135), "tall": (75, 105), "at": f"{OUT} * 16.0 + " + skills.on_the_floor("26.0"), "speed": f"{OUT} * 50.0 + float3(12.0, 18.0, 44.0)",
             "drag": 1.6, "tilt": 180, "colour": SIGNAL, "alpha": "0.5 * (1.0 - {age}) * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
    "Broken": clods(12, f"{OUT} * 8.0 + " + skills.on_the_floor("3.0"), f"{OUT} * (50.0 + rand(90.0)) + float3(0.0, 0.0, 120.0 + rand(130.0))", (4, 12), life=(0.3, 0.55)),
}
COMMANDER = {"NS_Commander_Signal_Fire": COMMANDER_SIGNAL_FIRE, "NS_Commander_Signal_Flight": COMMANDER_SIGNAL_FLIGHT, "NS_Commander_Signal_Opens": COMMANDER_SIGNAL_OPENS,
             "NS_Commander_Shell_Falls": COMMANDER_SHELL_FALLS, "NS_Commander_Shell_Strike": COMMANDER_SHELL_STRIKE, "NS_Commander_Line": COMMANDER_LINE,
             "NS_Commander_Line_Hits": COMMANDER_LINE_HITS, "NS_Commander_Pistol_Fire": COMMANDER_PISTOL_FIRE, "NS_Commander_Pistol_Flight": COMMANDER_PISTOL_FLIGHT,
             "NS_Commander_Pistol_Strike": COMMANDER_PISTOL_STRIKE, "NS_Commander_Kick": COMMANDER_KICK, "NS_Commander_Map_Torn": COMMANDER_MAP_TORN,
             "NS_Commander_Weapon_Fires": COMMANDER_WEAPON_FIRES, "NS_Commander_Strip_Struck": COMMANDER_STRIP_STRUCK, "NS_Commander_Cloths_Rise": COMMANDER_CLOTHS_RISE}


# DEATH'S BOSS, THE CURSED ABOMINATION (`docs/Enemy_Looks.md`, "Death's boss and its graveyard"). Grave earth, grey dust, old dark blood, and pale green only
# for its light. Each attack has an effect of its own. All but the threads and the two streams are played once, on the floor under the place they are for.
#: DUST OF THE FLOOR'S HUE, grey as all of Death's is.
GRAVE_DUST = f"{death.GREY_DUST} * (0.92 + rand(0.16))"
#: OLD BLOOD: brown and nearly black. NEVER RED, which is the warnings'.
OLD_BLOOD = "lerp(float3(0.022, 0.009, 0.007), float3(0.075, 0.026, 0.019), rand(1.0))"
#: Dead flesh, and the rags it was buried in.
FLESH = "lerp(float3(0.040, 0.021, 0.017), float3(0.120, 0.072, 0.058), rand(1.0))"
RAGS = "lerp(float3(0.040, 0.036, 0.031), float3(0.150, 0.136, 0.115), rand(1.0))"
#: The light in its chest, weak. It covers and does not shine, as every light of Death.
SOUL = "float3(0.235, 0.415, 0.310)"
STAYS = "1.0 - {age} * {age} * {age} * {age}"


def blood(burst: int, life: tuple, at: str, speed: str, **more) -> dict:
    """Drops of old blood, thrown and falling."""
    return {"material": death.DROP, "burst": burst, "life": life, "wide": (6, 13), "tall": (15, 36), "at": at, "speed": speed, "falls": -980, "drag": 0.3, "along": True,
            "colour": OLD_BLOOD, "alpha": STAYS, "grow": "1.0 - 0.3 * {age}"} | more


def pieces(burst: int, life: tuple, wide: tuple, tall: tuple, colour: str, at: str, speed: str, **more) -> dict:
    """What is torn off it and tumbles: flesh, rags, and with `MI_Death_Chip` bone or stone."""
    return death.earth(burst, life, at, speed, wide=wide, tall=tall, colour=colour, spin=520) | more


def bone(burst: int, life: tuple, at: str, speed: str, **more) -> dict:
    return pieces(burst, life, (4, 10), (10, 26), death.BONE, at, speed, material=death.CHIP) | more


def outward(slowest: float, more: float, up: float, up_more: float) -> str:
    return f"{OUT} * ({slowest} + rand({more})) + float3(0.0, 0.0, {up} + rand({up_more}))"


def round_it(nearest: float, more: float, high: str) -> str:
    return f"{OUT} * ({nearest} + rand({more})) + {skills.on_the_floor(high)}"


def staggered(spec: dict, over: float) -> dict:
    """Each of them only from its own moment within so many seconds."""
    return spec | {"alpha": f"(Particles.Age < {ALONG} * {over} ? 0.0 : 1.0) * ({spec['alpha']})"}


def comes_loose(spec: dict, over: float) -> dict:
    """What hangs on a body and lets go one after another within so many seconds. ALL OF THEM BEGIN AT ONCE, so each rises unseen to where it hangs and is there, at rest,
    at its own moment. It needs `falls` and may have no drag."""
    waits, pulls = f"({ALONG} * {over})", -spec["falls"]
    return staggered({key: value for key, value in spec.items() if key != "drag"} | {
        "at": f"{spec['at']} - float3(0.0, 0.0, {pulls / 2} * {waits} * {waits} / {skills.S})", "speed": f"{spec['speed']} + float3(0.0, 0.0, {pulls}.0 * {waits} / {skills.S})"}, over)


def from_the_left(emitters: dict) -> dict:
    """The same blow with the other arm: what went from its right to its left goes from its left to its right."""
    return {name: spec | {word: f"({spec[word]}) * float3(1.0, -1.0, 1.0)" for word in ("at", "speed")} for name, spec in emitters.items()}


#: THE SWEEP, made for 400 cm: the arm drags through half a circle from its right to its left in `SWEEP_RUN` seconds. Dust is torn up along it, and earth, rags and
#: bone are dragged on the way the arm goes. The scars in the floor are the game's (`ACataclysmGroundLook::TearARing`).
SWEEP_HALF, SWEEP_RUN = 1.45, 0.2
ABOMINATION_SWEEP = {
    "Dust": skills.rising(skills.torn(44, 320.0, SWEEP_HALF, SWEEP_RUN, 40.0, 250.0, material=death.DUSTY, life=(0.4, 0.6), wide=(50, 86), tall=(40, 68), drag=2.6,
                                      colour=GRAVE_DUST, alpha="0.5 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True), "rand(20.0)"),
    "Clods": death.swath(80, SWEEP_HALF, SWEEP_RUN, 110.0, 370.0, "8.0", "WAY * (150.0 + rand(300.0)) + float3(0.0, 0.0, 110.0 + rand(200.0))", material="MI_FX_Chunk",
                         life=(0.45, 0.8), wide=(7, 20), tall=(8, 24), falls=-980, drag=0.4, tilt=180, spin=420, colour=death.EARTH, alpha=STAYS, grow="1.0 - 0.2 * {age}"),
    "Rags": death.swath(16, SWEEP_HALF, SWEEP_RUN, 220.0, 380.0, "14.0", "WAY * (220.0 + rand(260.0)) + float3(0.0, 0.0, 60.0 + rand(130.0))", material="MI_FX_Chunk",
                        life=(0.5, 0.8), wide=(5, 13), tall=(16, 40), falls=-620, drag=0.9, tilt=180, spin=300, colour=RAGS, alpha=STAYS, grow="1.0 - 0.2 * {age}"),
    "Bones": death.swath(14, SWEEP_HALF, SWEEP_RUN, 180.0, 380.0, "10.0", "WAY * (260.0 + rand(320.0)) + float3(0.0, 0.0, 80.0 + rand(150.0))", material=death.CHIP,
                         life=(0.45, 0.75), wide=(4, 9), tall=(10, 24), falls=-980, drag=0.4, tilt=180, spin=520, colour=death.BONE, alpha=STAYS, grow="1.0 - 0.1 * {age}"),
}
#: THE FALL, made for 550 cm: its whole weight comes down. Grave earth flies outward, and A SOUL BREATH is pressed out of its chest and runs forward along the floor
#: under the knee. The slabs of the floor are the game's.
ABOMINATION_FALL = {
    "Thrown": skills.thrown_dust(550.0, GRAVE_DUST),
    "Clods": death.earth(110, (0.5, 0.95), round_it(70.0, 190.0, "8.0"), outward(180.0, 640.0, 90.0, 190.0), wide=(8, 27), tall=(9, 32), drag=0.9),
    "Chips": pieces(46, (0.5, 0.9), (5, 15), (7, 22), death.STONE, round_it(60.0, 160.0, "10.0"), outward(160.0, 560.0, 100.0, 220.0), material=death.CHIP, drag=0.6),
    "Breath": {"material": death.BREATH, "burst": 16, "after": 0.06, "life": (0.6, 0.85), "wide": (34, 58), "tall": (110, 180),
               "at": f"float3(90.0 + 60.0 * {ALONG}, (rand(2.0) - 1.0) * 80.0, 0.0) + {skills.on_the_floor('24.0')}",
               "speed": "float3(300.0 + rand(260.0), (rand(2.0) - 1.0) * 130.0, 4.0)", "drag": 1.5, "follows": True, "along": True, "colour": SOUL,
               "alpha": "0.45 * sin({age} * 3.14159)", "grow": f"0.6 + 0.7 * {EASE}"},
}
#: THE HARVEST'S FALL, made for 1000 cm: the same weight on the stone bier, WITH ALL THAT WAS DRAWN THERE crushed under it: bones, rags and old blood leap up out of the
#: middle. Its dust lies farther out.
ABOMINATION_HARVEST = {
    "Thrown": skills.thrown_dust(1000.0, GRAVE_DUST),
    "Clods": death.earth(130, (0.6, 1.0), round_it(80.0, 260.0, "8.0"), outward(220.0, 980.0, 110.0, 230.0), wide=(9, 28), tall=(10, 34), drag=0.8),
    "Bones": bone(80, (0.7, 1.15), round_it(40.0, 200.0, "30.0"), outward(90.0, 330.0, 260.0, 330.0), wide=(5, 13), tall=(14, 40)),
    "Rags": pieces(34, (0.7, 1.1), (7, 18), (18, 48), RAGS, round_it(40.0, 190.0, "30.0"), outward(80.0, 280.0, 220.0, 280.0), falls=-720, drag=0.8),
    "Blood": blood(50, (0.5, 0.9), round_it(30.0, 190.0, "20.0"), outward(120.0, 380.0, 160.0, 260.0)),
}
#: WHILE IT WAITS ON THE BIER WITH ITS CHEST OPEN, dust and grit slide inward over ten metres of floor. Thin: the one who is drawn there must see his feet.
ABOMINATION_PULLS = {
    "Dust": {"material": death.DUSTY, "rate": 30, "life": (0.7, 0.9), "wide": (80, 110), "tall": (60, 80), "at": round_it(330.0, 620.0, "14.0"), "speed": f"{OUT} * -380.0",
             "colour": GRAVE_DUST, "alpha": "0.3 * sin({age} * 3.14159)", "grow": f"0.6 + 0.5 * {EASE}", "behind": True},
    "Grit": {"material": "MI_FX_Chunk", "rate": 90, "life": (0.5, 0.8), "wide": (4, 10), "tall": (5, 12), "at": round_it(300.0, 680.0, "3.0"),
             "speed": f"{OUT} * (-340.0 - rand(260.0))", "tilt": 180, "spin": 260, "colour": death.EARTH, "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"},
}
#: A THREAD, made for 400 cm along X: from the hole in its chest to one that it eats from, and as long as that is far. What it is made of runs TO THE HOLE.
#: Three strands that wind round each other, thinnest at both ends.
WINDS = f"(sin({ALONG} * 3.14159) * 17.0 * {skills.BESIDE})"
STRAND = f"({ALONG} * 8.0 + 2.0944 * fmod({NUMBER}, 3.0))"
ABOMINATION_THREAD = {
    "Strands": {"material": death.BREATH, "rate": 84, "life": (0.45, 0.6), "wide": (10, 17), "tall": (84, 130), "size": f"float2({skills.THICK}, {skills.S})",
                "at": f"float3(20.0 + 370.0 * {ALONG}, {WINDS} * sin({STRAND}), {WINDS} * cos({STRAND}))", "speed": "float3(-150.0, 0.0, 0.0)", "follows": True, "along": True,
                "colour": f"{SOUL} * (0.8 + rand(0.4))", "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0 - 0.3 * {age}"},
    "Motes": {"material": death.CHIP, "rate": 26, "life": (0.5, 0.7), "wide": (3, 6), "tall": (5, 10), "size": skills.THICK,
              "at": f"float3(150.0 + 240.0 * {ALONG}, {WINDS} * sin({STRAND}), {WINDS} * cos({STRAND}))", "speed": "float3(-230.0, 0.0, 0.0)", "follows": True, "tilt": 180,
              "spin": 300, "colour": "float3(0.300, 0.330, 0.290) * (0.7 + rand(0.5))", "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.5 * {age}"},
}
#: ONE OF THE DEAD HAS ARRIVED AND GOES INTO THE HOLE. Made for a body 180 cm high, played at its middle, and turned AWAY from the one who eats, so -X is the way in.
ABOMINATION_EATEN = {
    "Flakes": staggered(pieces(64, (0.5, 0.75), (5, 13), (8, 22), FLESH, f"{OUT} * rand(26.0) + float3(0.0, 0.0, -75.0 + rand(150.0))",
                               "float3(-300.0 - rand(190.0), (rand(2.0) - 1.0) * 50.0, 70.0 + rand(150.0))", falls=0, drag=0.1, follows=True), 0.12),
    "Bones": staggered(bone(16, (0.5, 0.7), f"{OUT} * rand(22.0) + float3(0.0, 0.0, -65.0 + rand(130.0))",
                            "float3(-320.0 - rand(150.0), (rand(2.0) - 1.0) * 40.0, 80.0 + rand(130.0))", falls=0, drag=0.1, follows=True), 0.12),
    "Breath": {"material": death.BREATH, "burst": 14, "life": (0.4, 0.6), "wide": (16, 28), "tall": (90, 150), "at": f"{OUT} * rand(20.0) + float3(0.0, 0.0, -50.0 + rand(120.0))",
               "speed": "float3(-330.0 - rand(120.0), 0.0, 90.0 + rand(60.0))", "follows": True, "along": True, "colour": SOUL, "alpha": "0.6 * sin({age} * 3.14159)",
               "grow": "1.0 - 0.5 * {age}"},
    "Falls": death.earth(26, (0.4, 0.7), f"{OUT} * rand(30.0) + float3(0.0, 0.0, -70.0 + rand(120.0))", f"{OUT} * rand(50.0)"),
}
#: THE THROW: the tear at its shoulder, what runs off the corpse as it flies, and the burst where it lands, made for 250 cm.
ABOMINATION_TEAR = {
    "Blood": blood(40, (0.5, 0.95), f"{OUT} * rand(22.0) + float3(0.0, 0.0, rand(30.0))", outward(50.0, 190.0, 20.0, 190.0)),
    "Rags": pieces(18, (0.6, 1.0), (7, 17), (18, 46), RAGS, f"{OUT} * rand(26.0)", outward(40.0, 150.0, 20.0, 160.0), falls=-620, drag=0.8),
    "Flesh": pieces(16, (0.5, 0.9), (7, 18), (9, 24), FLESH, f"{OUT} * rand(20.0)", outward(50.0, 160.0, 10.0, 160.0)),
}
ABOMINATION_FLIES = {
    "Drips": {key: value for key, value in blood(1, (0.35, 0.7), f"{OUT} * rand(34.0)", f"{OUT} * rand(70.0)").items() if key != "burst"} | {"rate": 120},
    "Rags": {key: value for key, value in pieces(1, (0.4, 0.7), (6, 14), (14, 34), RAGS, f"{OUT} * rand(36.0)", f"{OUT} * rand(60.0)", falls=-420, drag=0.8).items()
             if key != "burst"} | {"rate": 36},
}
ABOMINATION_BURST = {
    "Thrown": skills.thrown_dust(250.0, GRAVE_DUST),
    "Blood": blood(70, (0.4, 0.75), round_it(10.0, 40.0, "22.0"), outward(110.0, 400.0, 90.0, 220.0)),
    "Flesh": pieces(34, (0.5, 0.85), (8, 22), (10, 30), FLESH, round_it(10.0, 40.0, "20.0"), outward(90.0, 320.0, 110.0, 220.0)),
    "Bones": bone(30, (0.5, 0.9), round_it(10.0, 40.0, "20.0"), outward(100.0, 360.0, 110.0, 230.0)),
    # SINGLE DROPS ON THE FLOOR, close together in the middle and fewer farther out. No pool: a floor of its own colour would be taken for one that hurts.
    "Spots": {"material": death.DROP, "burst": 34, "after": 0.12, "life": (1.6, 2.6), "wide": (7, 22), "tall": (8, 26), "at": f"{OUT} * (20.0 + rand(210.0) * rand(1.0)) + float3(0.0, 0.0, 1.0)",
              "floor": True, "tilt": 180, "colour": OLD_BLOOD, "alpha": STAYS, "grow": f"0.7 + 0.3 * {EASE}", "behind": True},
}
#: GRAVE GRASP: where its arm goes into the floor, made for 150 cm; and what runs under the floor to the wall, 1,500 cm a second and 110 cm to either side, out of
#: which the hands come (`FCataclysmDeathBelow::ArmsPassOn`).
ABOMINATION_ARM_IN = {
    "Thrown": skills.thrown_dust(150.0, GRAVE_DUST),
    "Column": death.earth(64, (0.5, 0.9), round_it(10.0, 60.0, "8.0"), outward(60.0, 190.0, 200.0, 250.0), wide=(7, 20), tall=(8, 25)),
    "Chips": pieces(26, (0.5, 0.85), (5, 14), (7, 21), death.STONE, round_it(20.0, 60.0, "10.0"), outward(120.0, 260.0, 120.0, 220.0), material=death.CHIP),
}
ABOMINATION_RUNS = {
    "Clods": {"material": "MI_FX_Chunk", "rate": 190, "life": (0.4, 0.7), "wide": (6, 18), "tall": (7, 22), "at": round_it(0.0, 110.0, "8.0"), "speed": outward(20.0, 110.0, 150.0, 200.0),
              "falls": -980, "drag": 0.3, "tilt": 180, "spin": 420, "colour": death.EARTH, "alpha": STAYS, "grow": "1.0 - 0.2 * {age}"},
    "Dust": {"material": death.DUSTY, "rate": 40, "life": (0.4, 0.5), "wide": (80, 110), "tall": (64, 88), "at": round_it(0.0, 80.0, "18.0"), "speed": f"{OUT} * rand(60.0)", "drag": 2.0,
             "colour": GRAVE_DUST, "alpha": "0.3 * (1.0 - {age})", "grow": f"0.6 + 0.5 * {EASE}", "behind": True},
}
#: IT RISES, or gets up out of the heap, made for its 540 cm: what lay on it runs off it for a second, and it stands in the dust of that.
ABOMINATION_SHEDS = {
    "Clods": comes_loose(death.earth(130, (1.5, 1.8), f"{OUT} * (40.0 + rand(110.0)) + {skills.on_the_floor('(80.0 + rand(400.0))')}", f"{OUT} * rand(60.0)", wide=(8, 26), tall=(9, 31),
                                   falls=-760), 0.7),
    "Rags": comes_loose(pieces(24, (1.9, 2.3), (8, 18), (20, 52), RAGS, f"{OUT} * (50.0 + rand(100.0)) + {skills.on_the_floor('(120.0 + rand(360.0))')}", f"{OUT} * rand(70.0)", falls=-320), 0.7),
    "Thrown": skills.thrown_dust(260.0, GRAVE_DUST, after=0.5),
}
#: IT ROARS at the third phase, made for its 540 cm: one low torn front of dust runs outward from its feet. No stones: nothing heavy lands.
ABOMINATION_ROARS = {
    "Front": death.dust(40, (0.45, 0.6), (70, 110), f"{OUT} * 110.0 + {skills.on_the_floor('20.0')}", f"{OUT} * (1180.0 + rand(200.0))", "0.3 * (1.0 - {age})", after=0.8, drag=2.4,
                        colour=GRAVE_DUST),
}
#: THE REAPING'S BLOWS on the crypt's steps, made for 300 cm. The cracks that run from them over the yard are the game's (`ACataclysmGroundLook::OpenALine`).
ABOMINATION_STEPS = {
    "Thrown": skills.thrown_dust(300.0, f"{death.STONE} * 0.75"),
    "Chips": pieces(84, (0.5, 0.95), (6, 20), (8, 29), death.STONE, round_it(40.0, 130.0, "20.0"), outward(140.0, 480.0, 130.0, 260.0), material=death.CHIP, drag=0.5),
    "Splinters": bone(14, (0.5, 0.8), round_it(30.0, 90.0, "30.0"), outward(90.0, 260.0, 150.0, 220.0)),
}
#: IT DIES, made for its 540 cm: what held it together runs out of it for as long as it breaks down, the breath goes out of its chest, and it is heavy to the last. The
#: single corpses that fall off it are models of the game's.
ABOMINATION_DIES = {
    "Clods": comes_loose(death.earth(150, (2.6, 2.9), f"{OUT} * (30.0 + rand(130.0)) + {skills.on_the_floor('(60.0 + 380.0 * (1.0 - ' + ALONG + ') + rand(60.0))')}", f"{OUT} * rand(70.0)",
                                   wide=(8, 24), tall=(9, 29), falls=-560), 1.5),
    "Flesh": comes_loose(pieces(50, (2.6, 2.9), (8, 22), (10, 30), FLESH, f"{OUT} * (30.0 + rand(110.0)) + {skills.on_the_floor('(80.0 + 340.0 * (1.0 - ' + ALONG + ') + rand(60.0))')}",
                              f"{OUT} * rand(90.0)", falls=-560), 1.5),
    "Breath": staggered({"material": death.BREATH, "burst": 26, "life": (2.4, 2.8), "wide": (30, 50), "tall": (90, 150), "at": f"{OUT} * rand(50.0) + {skills.on_the_floor('(150.0 + rand(120.0))')}",
                         "speed": f"{OUT} * (14.0 + rand(40.0)) + float3(0.0, 0.0, -16.0 - rand(30.0))", "along": True, "colour": SOUL, "alpha": "0.4 * sin({age} * 3.14159)",
                         "grow": "1.0 - 0.4 * {age}"}, 1.2),
    "Thrown": skills.thrown_dust(420.0, GRAVE_DUST, after=1.5),
}

# ----------------------------------------------------------------------------------------------------------------------
# THE VOID'S LAST BOSS, the Void Nexus: one effect for each line of its looks that sprites draw ("The Void Nexus" in `docs/Enemy_Looks.md`). Its
# mouths, eyes, threads, the arm and the tear are the Void's own forms, which are models (`FCataclysmVoidNexusLooks`).
#
# IT IS MADE OF THE VOID'S SLIME (`generate_void_effects.py`, whose three materials these wear): heavy, wet and black, torn off in strings. Violet only
# as thin threads, and a wet glint is a small pale spark of its own. NO SMOKE AND NO FLAT BRIGHT DISC. What is wider than 3 m is at most 0.55 opaque and
# lies on the floor under every warning; all of it is gone 0.9 seconds after its blow, but for what its line says stays (the drag's two seconds, what
# chews in a peeled wedge, and its death).
# ----------------------------------------------------------------------------------------------------------------------
VOID_DROP, VOID_CLOT, VOID_FILM = "MI_Void_Drop", "MI_Void_Clot", "MI_Void_Film"
VOID_SLIME = "lerp(float3(0.003, 0.0025, 0.005), float3(0.020, 0.016, 0.028), rand(1.0))"
VOID_GLINT = "float3(0.55, 0.50, 0.66)"
VOID_VIOLET = "float3(0.30, 0.13, 0.72)"
#: The floor's own skin, where it is torn off: dark stone and no slime.
VOID_SKIN = "lerp(float3(0.016, 0.015, 0.018), float3(0.040, 0.037, 0.044), rand(1.0))"
#: Across Smash's wedge of 120 degrees, evenly, along its own X.
FAN = f"float3(cos(({ALONG} - 0.5) * 2.0), sin(({ALONG} - 0.5) * 2.0), 0.0)"
#: A place in Erase's wedge of 36 degrees, made for 1,800 cm along X: as far out as its number says, and anywhere across it there.
IN_THE_WEDGE = f"float3(40.0 + {ALONG} * 1710.0, (rand(2.0) - 1.0) * (12.0 + {ALONG} * 540.0), 0.0)"
#: And its two edges, one for every other number.
ITS_EDGE = f"float3(40.0 + {ALONG} * 1710.0, (fmod({NUMBER}, 2.0) * 2.0 - 1.0) * (14.0 + {ALONG} * 556.0), 0.0)"

#: THE THREADS OF ITS PULL SNAP on a lit seal, at the player's feet: along its X, which points to its mouth, the ends whip back and fall.
NEXUS_SNAP = {
    "Ends": {"material": VOID_DROP, "burst": 9, "life": (0.18, 0.32), "wide": (2, 4), "tall": (40, 90), "at": "float3(rand(30.0), 0.0, 12.0 + rand(40.0))",
             "speed": "float3(260.0 + rand(320.0), rand(120.0) - 60.0, 60.0 + rand(200.0))", "drag": 3.2, "falls": -420, "along": True, "colour": VOID_SLIME,
             "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.55 * {age}"},
    "Sparks": {"material": "MI_FX_Ember", "burst": 7, "life": (0.12, 0.24), "wide": (2, 3), "tall": (6, 13), "at": "float3(0.0, 0.0, 10.0 + rand(30.0))",
               "speed": f"{OUT} * (60.0 + rand(160.0)) + float3(0.0, 0.0, 60.0 + rand(120.0))", "drag": 1.6, "falls": -700, "along": True,
               "colour": f"{VOID_VIOLET} * 1.4", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Spots": {"material": VOID_FILM, "burst": 4, "after": 0.2, "life": (0.45, 0.65), "wide": (10, 22), "tall": (8, 18), "at": f"{OUT} * (10.0 + rand(50.0)) + float3(0, 0, 1)",
              "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
}
#: SMASH, made for its reach of 600 cm along X from the floor below the boss: slime flies from where the great arm came down to the edge of the marking.
NEXUS_SMASH = {
    "Clap": {"material": VOID_CLOT, "burst": 3, "life": (0.09, 0.12), "wide": (150, 200), "tall": (80, 110), "at": f"{FAN} * 280.0 + {skills.on_the_floor('40.0')}",
             "tilt": 180, "colour": VOID_SLIME, "alpha": "1.0 - 0.8 * {age}", "grow": f"0.4 + 0.8 * {EASE}"},
    "Crown": {"material": VOID_CLOT, "burst": 34, "life": (0.3, 0.5), "wide": (26, 44), "tall": (34, 60), "at": f"{FAN} * (200.0 + rand(120.0)) + {skills.on_the_floor('14.0')}",
              "speed": f"{FAN} * (900.0 + rand(350.0)) + float3(0.0, 0.0, 60.0 + rand(140.0))", "drag": 2.6, "falls": -600, "along": True, "colour": VOID_SLIME,
              "alpha": "1.0 - {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}"},
    "Strings": {"material": VOID_DROP, "burst": 24, "life": (0.22, 0.4), "wide": (6, 11), "tall": (60, 130), "at": f"{FAN} * (180.0 + rand(120.0)) + {skills.on_the_floor('16.0')}",
                "speed": f"{FAN} * (1000.0 + rand(420.0)) + float3(0.0, 0.0, 80.0 + rand(200.0))", "drag": 2.6, "falls": -700, "along": True, "colour": VOID_SLIME,
                "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Glints": {"material": "MI_FX_Ember", "burst": 16, "life": (0.16, 0.34), "wide": (2, 4), "tall": (7, 15), "at": f"{FAN} * (220.0 + rand(100.0)) + {skills.on_the_floor('16.0')}",
               "speed": f"{FAN} * (600.0 + rand(500.0)) + float3(0.0, 0.0, 80.0 + rand(160.0))", "drag": 2.0, "falls": -800, "along": True,
               "colour": f"{VOID_GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Threads": {"material": "MI_FX_Ember", "burst": 9, "life": (0.14, 0.26), "wide": (3, 5), "tall": (60, 120), "at": f"{FAN} * 240.0 + {skills.on_the_floor('18.0')}",
                "speed": f"{FAN} * (800.0 + rand(400.0)) + float3(0.0, 0.0, rand(160.0))", "drag": 3.0, "falls": -300, "along": True,
                "colour": f"{VOID_VIOLET} * 1.5", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Film": {"material": VOID_FILM, "burst": 14, "life": (0.6, 0.85), "wide": (60, 130), "tall": (44, 90), "at": f"{FAN} * (150.0 + rand(400.0)) + float3(0, 0, 1)",
             "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "0.55 * (1.0 - {age} * {age})", "grow": f"0.3 + 0.7 * {EASE}", "behind": True},
    "Spots": {"material": VOID_FILM, "burst": 16, "after": 0.25, "life": (0.45, 0.6), "wide": (12, 30), "tall": (10, 24), "at": f"{FAN} * (470.0 + rand(130.0)) + float3(0, 0, 1)",
              "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
}
#: EVERY THIRD SMASH, all round it and as far: both arms fall, and the slime is pressed outward low over the floor. The small mouths that bite are models.
NEXUS_ROUND = {
    "Edge": {"material": "MI_FX_Ring", "burst": 1, "life": (0.3, 0.3), "wide": (1230, 1230), "tall": (1230, 1230), "at": "float3(0, 0, 2)", "floor": True,
             "colour": f"{VOID_VIOLET} * 0.3", "alpha": "0.5 * (1.0 - {age})", "grow": f"0.25 + 0.75 * {EASE}", "behind": True},
    "Crown": {"material": VOID_CLOT, "burst": 54, "life": (0.3, 0.5), "wide": (26, 44), "tall": (34, 60), "at": round_it(220.0, 120.0, "14.0"),
              "speed": outward(800.0, 350.0, 40.0, 120.0), "drag": 2.6, "falls": -600, "along": True, "colour": VOID_SLIME,
              "alpha": "1.0 - {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}"},
    "Strings": {"material": VOID_DROP, "burst": 40, "life": (0.22, 0.4), "wide": (6, 11), "tall": (60, 130), "at": round_it(200.0, 120.0, "16.0"),
                "speed": outward(900.0, 420.0, 60.0, 200.0), "drag": 2.6, "falls": -700, "along": True, "colour": VOID_SLIME,
                "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Glints": {"material": "MI_FX_Ember", "burst": 26, "life": (0.16, 0.34), "wide": (2, 4), "tall": (7, 15), "at": round_it(240.0, 100.0, "16.0"),
               "speed": outward(500.0, 500.0, 80.0, 160.0), "drag": 2.0, "falls": -800, "along": True,
               "colour": f"{VOID_GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Threads": {"material": "MI_FX_Ember", "burst": 14, "life": (0.14, 0.26), "wide": (3, 5), "tall": (60, 120), "at": round_it(240.0, 40.0, "18.0"),
                "speed": outward(700.0, 400.0, 0.0, 160.0), "drag": 3.0, "falls": -300, "along": True,
                "colour": f"{VOID_VIOLET} * 1.5", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Film": {"material": VOID_FILM, "burst": 26, "life": (0.6, 0.85), "wide": (60, 130), "tall": (44, 90), "at": f"{OUT} * (220.0 + rand(340.0)) + float3(0, 0, 1)",
             "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "0.55 * (1.0 - {age} * {age})", "grow": f"0.3 + 0.7 * {EASE}", "behind": True},
}
#: THE BLACK SHOT AS IT ROLLS DOWN ITS LANE. The ball and its eye are models; this is what it leaves: the floor is dark behind it for a moment, and
#: slime runs off it. Nothing of it follows the ball, so all of it is the tail.
NEXUS_SHOT = {
    "Dark": {"material": VOID_FILM, "rate": 16, "life": (0.5, 0.7), "wide": (180, 230), "tall": (150, 190), "at": "float3(0, 0, 1.0)", "floor": True, "tilt": 180,
             "colour": "float3(0.004, 0.003, 0.006)", "alpha": "0.6 * (1.0 - {age} * {age})", "grow": "1.0 - 0.25 * {age}", "behind": True},
    "Drips": {"material": VOID_DROP, "rate": 34, "life": (0.25, 0.4), "wide": (5, 9), "tall": (30, 70), "at": f"{AROUND} * (60.0 + rand(30.0))",
              "speed": f"{AROUND} * rand(50.0) + float3(0.0, 0.0, -60.0)", "falls": -700, "along": True, "colour": VOID_SLIME,
              "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Wake": {"material": "MI_FX_Ember", "rate": 20, "life": (0.2, 0.36), "wide": (3, 5), "tall": (50, 110), "at": f"{AROUND} * (70.0 + rand(25.0))",
             "speed": f"{AROUND} * rand(40.0)", "drag": 1.2, "along": True, "colour": f"{VOID_VIOLET} * 1.3", "alpha": "0.8 * (1.0 - {age})", "grow": "1.0 - 0.6 * {age}"},
}
#: IT BURSTS AT THE WALL, made for a ball 2 m wide: a lump that tears apart at once, strings and lumps all round, and spots below it.
NEXUS_BURSTS = {
    "Clap": {"material": VOID_CLOT, "burst": 3, "life": (0.09, 0.12), "wide": (170, 210), "tall": (160, 200), "at": "float3(0.0, 0.0, 0.0)", "tilt": 180,
             "colour": VOID_SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": f"0.35 + 0.8 * {EASE}"},
    "Edge": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (260, 260), "tall": (240, 240), "at": "float3(0.0, 0.0, 0.0)",
             "colour": f"{VOID_VIOLET} * 1.2", "alpha": "0.8 * (1.0 - {age})", "grow": "1.0 - 0.4 * {age}", "behind": True},
    "Strings": {"material": VOID_DROP, "burst": 24, "life": (0.18, 0.34), "wide": (7, 13), "tall": (60, 130), "at": f"{AROUND} * 40.0",
                "speed": f"{AROUND} * (300.0 + rand(340.0)) + float3(0.0, 0.0, 80.0)", "drag": 3.2, "falls": -500, "along": True,
                "colour": VOID_SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.55 * {age}"},
    "Lumps": {"material": VOID_CLOT, "burst": 18, "life": (0.3, 0.55), "wide": (16, 30), "tall": (16, 30), "at": f"{AROUND} * 50.0",
              "speed": f"{AROUND} * (120.0 + rand(260.0)) + float3(0.0, 0.0, 120.0 + rand(160.0))", "drag": 0.8, "falls": -980, "tilt": 180, "spin": 360,
              "colour": VOID_SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": "1.0 - 0.45 * {age}"},
    "Glints": {"material": "MI_FX_Ember", "burst": 12, "life": (0.12, 0.28), "wide": (2, 4), "tall": (7, 15), "at": f"{AROUND} * 50.0",
               "speed": f"{AROUND} * (180.0 + rand(260.0)) + float3(0.0, 0.0, 90.0)", "drag": 1.4, "falls": -900, "along": True,
               "colour": f"{VOID_GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Threads": {"material": "MI_FX_Ember", "burst": 8, "life": (0.14, 0.24), "wide": (3, 5), "tall": (60, 110), "at": f"{AROUND} * 40.0",
                "speed": f"{AROUND} * (280.0 + rand(280.0))", "drag": 3.4, "falls": -300, "along": True,
                "colour": f"{VOID_VIOLET} * 1.5", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    "Spots": {"material": VOID_FILM, "burst": 10, "after": 0.25, "life": (0.45, 0.6), "wide": (16, 40), "tall": (14, 32), "at": f"{OUT} * (30.0 + rand(150.0)) + float3(0, 0, 1)",
              "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
}
#: ERASE LANDS, made for a wedge of 1,800 cm along X: the floor peels off like skin, from the boss outward within three tenths of a second. Rags of the
#: floor's own skin are thrown up and turn over, slime is drawn out in strings under them, and a thin violet line runs down both edges.
NEXUS_PEELS = {
    "Rags": staggered({"material": VOID_CLOT, "burst": 44, "life": (0.35, 0.58), "wide": (70, 130), "tall": (40, 70), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('16.0')}",
                       "speed": "float3(rand(60.0), rand(240.0) - 120.0, 120.0 + rand(140.0))", "falls": -700, "tilt": 180, "spin": 200, "colour": VOID_SKIN,
                       "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.3 * {age}"}, 0.3),
    "Strings": staggered({"material": VOID_DROP, "burst": 50, "life": (0.24, 0.42), "wide": (6, 10), "tall": (60, 130), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('10.0')}",
                          "speed": "float3(rand(80.0) - 40.0, rand(80.0) - 40.0, 160.0 + rand(200.0))", "falls": -900, "along": True, "colour": VOID_SLIME,
                          "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"}, 0.3),
    "Glints": staggered({"material": "MI_FX_Ember", "burst": 26, "life": (0.16, 0.32), "wide": (2, 4), "tall": (7, 15), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('12.0')}",
                         "speed": "float3(rand(160.0) - 80.0, rand(160.0) - 80.0, 120.0 + rand(200.0))", "falls": -900, "along": True,
                         "colour": f"{VOID_GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"}, 0.3),
    "Edges": staggered({"material": "MI_FX_Ember", "burst": 28, "life": (0.3, 0.45), "wide": (3, 5), "tall": (90, 170), "at": f"{ITS_EDGE} + {skills.on_the_floor('4.0')}",
                        "speed": "float3(140.0 + rand(120.0), 0.0, 0.0)", "drag": 2.0, "along": True, "colour": f"{VOID_VIOLET} * 1.4",
                        "alpha": "0.9 * (1.0 - {age} * {age})", "grow": "1.0 - 0.3 * {age}"}, 0.3),
}
#: WHAT LIES IN A PEELED WEDGE WHILE ITS TEETH CHEW, the same wedge, for as long as the game lets it play: slaver is thrown up in strings, and low lumps are
#: bitten flat. The mouths are models. All of it under the knee.
NEXUS_CHEWS = {
    "Slaver": {"material": VOID_DROP, "rate": 26, "life": (0.3, 0.5), "wide": (4, 8), "tall": (30, 70), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('8.0')}",
               "speed": "float3(rand(100.0) - 50.0, rand(100.0) - 50.0, 120.0 + rand(140.0))", "falls": -900, "along": True, "colour": VOID_SLIME,
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
    "Bitten": {"material": VOID_CLOT, "rate": 9, "life": (0.25, 0.36), "wide": (60, 110), "tall": (24, 40), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('14.0')}",
               "tilt": 180, "colour": VOID_SLIME, "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.5 * {age}"},
    "Glints": {"material": "MI_FX_Ember", "rate": 14, "life": (0.14, 0.28), "wide": (2, 4), "tall": (6, 12), "at": f"{IN_THE_WEDGE} + {skills.on_the_floor('12.0')}",
               "speed": "float3(rand(120.0) - 60.0, rand(120.0) - 60.0, 90.0 + rand(120.0))", "falls": -900, "along": True,
               "colour": f"{VOID_GLINT} * 0.8", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
}
#: DEVOUR DRAGS, made for its room of 1,800 cm and for the two seconds the drag lasts: slime, stones and dust flow over the floor to the middle, one
#: after the other. Low, so that the warning over the whole floor is read through it.
NEXUS_FLOWS = {
    "Slime": staggered({"material": VOID_CLOT, "burst": 70, "life": (0.7, 0.9), "wide": (30, 60), "tall": (50, 110), "at": round_it(600.0, 1100.0, "8.0"),
                        "speed": f"{OUT} * (-560.0 - rand(300.0))", "drag": 0.6, "along": True, "colour": VOID_SLIME,
                        "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.3 * {age}"}, 1.1),
    "Strings": staggered({"material": VOID_DROP, "burst": 60, "life": (0.6, 0.9), "wide": (5, 9), "tall": (80, 170), "at": round_it(600.0, 1100.0, "5.0"),
                          "speed": f"{OUT} * (-640.0 - rand(340.0))", "drag": 0.6, "along": True, "colour": VOID_SLIME,
                          "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.3 * {age}"}, 1.1),
    "Stones": staggered({"material": "MI_FX_Chunk", "burst": 64, "life": (0.6, 0.9), "wide": (6, 16), "tall": (7, 18), "at": round_it(500.0, 1200.0, "4.0"),
                         "speed": f"{OUT} * (-520.0 - rand(300.0))", "drag": 0.5, "tilt": 180, "spin": 300, "colour": VOID_SKIN,
                         "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"}, 1.1),
    "Glints": staggered({"material": "MI_FX_Ember", "burst": 30, "life": (0.5, 0.8), "wide": (3, 5), "tall": (60, 130), "at": round_it(600.0, 1100.0, "6.0"),
                         "speed": f"{OUT} * (-700.0 - rand(300.0))", "drag": 0.6, "along": True, "colour": f"{VOID_VIOLET} * 1.2",
                         "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"}, 1.1),
}
#: DEVOUR HITS, the same room: as the teeth close, slime is thrown up from the whole floor as high as a person and falls at once; then everything sinks,
#: and what lay on the floor draws together and is gone.
NEXUS_SINKS = {
    "Shock": {"material": "MI_FX_Ring", "burst": 1, "life": (0.35, 0.35), "wide": (3500, 3500), "tall": (3500, 3500), "at": "float3(0, 0, 2)", "floor": True,
              "colour": f"{VOID_VIOLET} * 0.22", "alpha": "0.45 * (1.0 - {age})", "grow": f"0.1 + 0.9 * {EASE}", "behind": True},
    "Spray": {"material": VOID_CLOT, "burst": 80, "after": 0.4, "life": (0.3, 0.45), "wide": (20, 40), "tall": (40, 80), "at": round_it(300.0, 1400.0, "10.0"),
              "speed": f"{OUT} * rand(80.0) + float3(0.0, 0.0, 240.0 + rand(240.0))", "falls": -1400, "along": True, "colour": VOID_SLIME,
              "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
    "Strings": {"material": VOID_DROP, "burst": 70, "after": 0.4, "life": (0.26, 0.42), "wide": (6, 10), "tall": (70, 150), "at": round_it(300.0, 1400.0, "10.0"),
                "speed": f"{OUT} * rand(60.0) + float3(0.0, 0.0, 300.0 + rand(260.0))", "falls": -1500, "along": True, "colour": VOID_SLIME,
                "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Glints": {"material": "MI_FX_Ember", "burst": 40, "after": 0.4, "life": (0.16, 0.34), "wide": (2, 4), "tall": (7, 15), "at": round_it(300.0, 1400.0, "14.0"),
               "speed": f"{OUT} * rand(120.0) + float3(0.0, 0.0, 260.0 + rand(240.0))", "falls": -1400, "along": True,
               "colour": f"{VOID_GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    "Pools": {"material": VOID_FILM, "burst": 40, "after": 0.45, "life": (0.3, 0.42), "wide": (120, 260), "tall": (100, 200), "at": f"{OUT} * (300.0 + rand(1400.0)) + float3(0, 0, 1)",
              "floor": True, "tilt": 180, "colour": VOID_SLIME, "alpha": "0.5 * (1.0 - {age})", "grow": "1.0 - 0.6 * {age}", "behind": True},
}
#: A ROAR, made for its body of 720 cm: it rises first, so the ring of dark air leaves it eight tenths of a second in, low over the floor, with what it
#: tears along.
NEXUS_ROARS = {
    "Ring": {"material": "MI_FX_Ring", "burst": 1, "after": 0.8, "life": (0.5, 0.5), "wide": (2600, 2600), "tall": (2600, 2600), "at": "float3(0, 0, 1)", "floor": True,
             "colour": "float3(0.010, 0.008, 0.016)", "alpha": "0.55 * (1.0 - {age} * {age})", "grow": f"0.12 + 0.88 * {EASE}"},
    "Edge": {"material": "MI_FX_Ring", "burst": 1, "after": 0.8, "life": (0.5, 0.5), "wide": (2680, 2680), "tall": (2680, 2680), "at": "float3(0, 0, 2)", "floor": True,
             "colour": f"{VOID_VIOLET} * 0.3", "alpha": "0.4 * (1.0 - {age})", "grow": f"0.12 + 0.88 * {EASE}", "behind": True},
    "Torn": {"material": VOID_CLOT, "burst": 44, "after": 0.8, "life": (0.3, 0.5), "wide": (30, 50), "tall": (50, 90), "at": round_it(300.0, 80.0, "20.0"),
             "speed": outward(1500.0, 400.0, 0.0, 60.0), "drag": 2.6, "falls": -200, "along": True, "colour": VOID_SLIME,
             "alpha": "0.8 * (1.0 - {age})", "grow": f"0.6 + 0.4 * {EASE}"},
    "Glints": {"material": "MI_FX_Ember", "burst": 24, "after": 0.8, "life": (0.2, 0.4), "wide": (3, 5), "tall": (50, 110), "at": round_it(300.0, 80.0, "24.0"),
               "speed": outward(1600.0, 500.0, 0.0, 80.0), "drag": 2.8, "along": True, "colour": f"{VOID_VIOLET} * 1.3",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
}
#: ITS DEATH, the same body: what hangs in the air round it is drawn into its mouth, which is 2.5 m over the floor, for as long as the body falls in on
#: itself; a short violet light where the tear opens, three and a half seconds in.
NEXUS_MOUTH = "float3(0.0, 0.0, 250.0)"
NEXUS_DIES = {
    "Slime": staggered({"material": VOID_CLOT, "burst": 60, "life": (0.9, 1.1), "wide": (30, 60), "tall": (60, 120), "at": f"{AROUND} * (520.0 + rand(380.0)) + {NEXUS_MOUTH}",
                        "speed": f"{AROUND} * (-520.0 - rand(300.0))", "along": True, "colour": VOID_SLIME,
                        "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.6 * {age}"}, 2.4),
    "Strings": staggered({"material": VOID_DROP, "burst": 70, "life": (0.8, 1.0), "wide": (5, 9), "tall": (90, 190), "at": f"{AROUND} * (520.0 + rand(380.0)) + {NEXUS_MOUTH}",
                          "speed": f"{AROUND} * (-560.0 - rand(340.0))", "along": True, "colour": VOID_SLIME,
                          "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.6 * {age}"}, 2.4),
    "Glints": staggered({"material": "MI_FX_Ember", "burst": 40, "life": (0.7, 0.9), "wide": (3, 5), "tall": (60, 130), "at": f"{AROUND} * (480.0 + rand(380.0)) + {NEXUS_MOUTH}",
                         "speed": f"{AROUND} * (-560.0 - rand(300.0))", "along": True, "colour": f"{VOID_VIOLET} * 1.2",
                         "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.5 * {age}"}, 2.4),
    "Opens": {"material": "MI_FX_Glow", "burst": 1, "after": 3.5, "life": (0.14, 0.14), "wide": (220, 220), "tall": (260, 260), "at": NEXUS_MOUTH,
              "colour": f"{VOID_VIOLET} * 0.8", "alpha": "0.8 * (1.0 - {age})", "grow": "1.0 - 0.4 * {age}", "behind": True},
}
VOID_NEXUS = {"NS_VoidNexus_Snap": NEXUS_SNAP, "NS_VoidNexus_Smash": NEXUS_SMASH, "NS_VoidNexus_Round": NEXUS_ROUND, "NS_VoidNexus_Shot": NEXUS_SHOT,
              "NS_VoidNexus_Bursts": NEXUS_BURSTS, "NS_VoidNexus_Peels": NEXUS_PEELS, "NS_VoidNexus_Chews": NEXUS_CHEWS, "NS_VoidNexus_Flows": NEXUS_FLOWS,
              "NS_VoidNexus_Sinks": NEXUS_SINKS, "NS_VoidNexus_Roars": NEXUS_ROARS, "NS_VoidNexus_Dies": NEXUS_DIES}

SYSTEMS = {"NS_Soulfire_Gather": SOULFIRE_GATHER, "NS_Soulfire_Flight": SOULFIRE_FLIGHT, "NS_Soulfire_Strike": SOULFIRE_STRIKE,
           "NS_SiegeBolt_Glow": SIEGE_GLOW, "NS_SiegeBolt_Fire": SIEGE_FIRE, "NS_SiegeBolt_Flight": SIEGE_FLIGHT,
           "NS_SiegeBolt_Strike": SIEGE_STRIKE, "NS_Mortar_Fire": MORTAR_FIRE, "NS_Mortar_Flight": MORTAR_FLIGHT, "NS_Mortar_Strike": MORTAR_STRIKE,
           "NS_Sentinel_Backfires": SENTINEL_BACKFIRES,
           "NS_Abomination_Sweep": ABOMINATION_SWEEP, "NS_Abomination_Fall": ABOMINATION_FALL, "NS_Abomination_Harvest": ABOMINATION_HARVEST, "NS_Abomination_Pulls": ABOMINATION_PULLS,
           "NS_Abomination_Thread": ABOMINATION_THREAD, "NS_Abomination_Eaten": ABOMINATION_EATEN, "NS_Abomination_Tear": ABOMINATION_TEAR, "NS_Abomination_Flies": ABOMINATION_FLIES,
           "NS_Abomination_Burst": ABOMINATION_BURST, "NS_Abomination_ArmIn": ABOMINATION_ARM_IN, "NS_Abomination_Runs": ABOMINATION_RUNS, "NS_Abomination_Sheds": ABOMINATION_SHEDS,
           "NS_Abomination_Roars": ABOMINATION_ROARS, "NS_Abomination_Steps": ABOMINATION_STEPS, "NS_Abomination_Dies": ABOMINATION_DIES} | COMMANDER | VOID_NEXUS
#: THE SAME MATTER AND THE SAME RULES AS THE PLAYER'S (the coordinating session, 2026-12-31: "the player sees the enemies' blows as often as their
#: own"): smoke and dust are the simulated clouds (`MI_FX_Smoke`, `MI_FX_Dust`) and no longer the drawn billow, and there is no small cloud
#: (`generate_skill_effects.without_leaves`). A mark on the floor that warns stays as it is; only the matter changed. THE MORTAR'S BALL STAYS TOO: it is
#: no small cloud (2.7 m), and its line "thick smoke" was approved as it is drawn (`M_FX_Puff`).
SYSTEMS = skills.without_leaves(SYSTEMS)
#: TURNED OVER AFTER THE RULES, which read the way an arc goes.
SYSTEMS["NS_Abomination_Sweep_Left"] = from_the_left(SYSTEMS["NS_Abomination_Sweep"])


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


def build() -> None:
    skills.FOLDER, skills.SYSTEMS, skills.System = FOLDER, SYSTEMS, EnemySystem
    skills.EFFECT_TYPE = "/Game/Effects/EffectTypes/FXT_Enemy.FXT_Enemy"
    skills.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the enemies' effects raised {type(error).__name__}: {error}")
        sys.exit(1)
