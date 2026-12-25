"""Build the five general effects: what every skill and every enemy blow without a look of its own shows.

    python tools/run_editor_python.py --allow-rendering tools/generate_general_effects.py

`generate_skill_effects.py` says how an effect is built and what each word of an emitter means; this uses its builder and holds the numbers
only. It builds those that have no file: to build one anew, remove its `.uasset` and run it again. ONE FOLDER IN ONE EDITOR, which gives
no memory back before it ends: start it again until its last line says that none is left.

FROM OUR OWN MATERIALS ONLY, since 2026-12-23. Until then they drew with parts of four bought packs that are not in git, two of whose
sellers forbid use with AI. `tools/tests/test_no_file_names_a_bought_pack.py` keeps them out.

MATTER FIRST: dust, chips and smoke, and the damage type's colour only thin and in the heart, because one effect serves all eight types.
The smoke, the dust and the cracks are `generate_matter_materials.py`'s, which has to have run.

HOW LARGE. The game starts them unscaled and says the size in `User.Scale`, a radius in metres, so every place, size and speed here is
for a radius of 100 cm. What must not grow with it says so in `size`.

The game fills them in `CataclysmImpactEffect`, `CataclysmGroundEffect`, `CataclysmProjectileEffect`, `CataclysmCastEffect` and
`CataclysmStrikeEffect`.
"""
from __future__ import annotations

import pathlib
import sys
import time

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import generate_skill_effects as skills  # noqa: E402 -- it lies beside this file, and the editor does not look there
from generate_matter_materials import CRACK_LASTS, DUST, REACHES  # noqa: E402
from generate_skill_effects import ASH, EASE, FIRE, FLOAT, NUMBER, OUT, ROUND  # noqa: E402

IMPACTS, SKILLS = "/Game/Effects/Systems/Impacts", "/Game/Effects/Systems/Skills"
SIZE = "User.Scale"
#: A swing of 15 metres is not fifteen times as thick as one of a metre.
THICK = f"pow({SIZE}, 0.4)"
HIGH = f"(2.0 * frac({NUMBER} * 0.618034) - 1.0)"
AROUND = f"float3(cos({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), sin({ROUND}) * sqrt(1.0 - {HIGH} * {HIGH}), {HIGH})"
ACROSS = f"float3(0.0, cos({ROUND}), sin({ROUND}))"
#: ON ALONG THE BLOW: away from the side it struck. Nought when the game does not know that side and says "up", and then all goes round.
ON = "float3(-User.ImpactNormal.x, -User.ImpactNormal.y, 0.0)"
#: Smoke that is black and not grey, with a breath of the type's dark colour.
SOOT = f"({ASH} * 0.15 + 0.003)"
#: BROKEN STONE as `MI_FX_Chunk` draws it: nearly black, with one side that catches the light. At `DARK_STONE` it was black all over.
STONE = "(float3(0.46, 0.43, 0.4) * (0.7 + rand(0.5)))"

#: WHAT A BLOW KNOCKS OFF A BODY is dark: charred black-brown where the type is a warm one, otherwise grey-brown. Paler, the pieces were petals.
WARM = "step(User.ElementColour.b * 1.5, User.ElementColour.r)"
SHARD = f"(lerp(float3(0.235, 0.22, 0.2), float3(0.235, 0.18, 0.14), {WARM}) * (0.75 + rand(0.35)))"
#: A BLOW LANDS ON A BODY: 90 cm wide at the most, a star of light for 0.15 seconds, and pieces that fly away from whoever struck. The dust
#: stays for 0.4. Seventy of these were counted at once. DRAWN `toward` THE CAMERA, because most blows are placed in the middle of the body,
#: where it would hide them, and the heart before the chips, which hid it.
IMPACT_POINT = {
    "Dust": {"material": "MI_FX_Billow", "burst": 3, "life": (0.34, 0.42), "wide": (34, 44), "tall": (30, 40), "at": f"{AROUND} * 6.0",
             "speed": f"{ON} * 50.0 + {AROUND} * 20.0 + float3(0, 0, 14.0)", "drag": 3.0, "tilt": 180, "colour": DUST,
             "alpha": "1.0 - {age}", "grow": f"0.6 + 0.4 * {EASE}", "behind": True, "toward": 50.0},
    "Chips": {"material": "MI_FX_Chunk", "burst": 11, "life": (0.3, 0.42), "wide": (6, 7), "tall": (9, 10), "at": f"{AROUND} * rand(6.0)",
              "size": f"{SIZE} * float2(0.6 + 0.9 * frac({NUMBER} * 0.618034), 0.7 + 1.0 * frac({NUMBER} * 0.7548777 + 0.3))",
              "speed": f"{ON} * (210.0 + rand(170.0)) + {AROUND} * (70.0 + rand(110.0)) + float3(0, 0, 40.0 + rand(60.0))", "drag": 2.4, "falls": -620,
              "tilt": 180, "spin": 420, "colour": SHARD, "alpha": "1.0 - 0.1 * {age}",
              "grow": "1.0 - 0.7 * pow({age}, 3.0)", "toward": 55.0},
    "Sparks": {"material": "MI_FX_Ember", "burst": 7, "life": (0.1, 0.17), "wide": (4, 7), "tall": (24, 44), "at": f"{AROUND} * 8.0",
               "speed": f"{ON} * (260.0 + rand(200.0)) + {AROUND} * (170.0 + rand(130.0))", "drag": 5.0, "along": True, "colour": f"{FIRE} * 5.0 + 0.5",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}", "toward": 70.0},
    # THREE NARROW STREAKS OF LIGHT ACROSS EACH OTHER: a star with points of its own each time, where one round spot looked like a lamp.
    "Heart": {"material": "MI_FX_Glow", "burst": 3, "life": (0.15, 0.15), "wide": (30, 38), "tall": (72, 90), "at": "float3(0, 0, 0)", "tilt": 180,
              "colour": f"{FIRE} * 7.0 + 0.8", "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.45 * {age}", "toward": 80.0},
}
#: LOW DUST IN SIX BANKS of three or four clouds that touch, each bank as far out as it likes: twenty equal ones stood round the circle like beads.
BANK = f"floor(({NUMBER} + 0.5) * 0.3)"
IN_BANK = f"({BANK} * 1.047 + 0.7 * frac({BANK} * 0.618034) + 0.66 * frac(({NUMBER} + 0.5) * 0.3))"
OUT_OF_BANK = f"float3(cos({IN_BANK}), sin({IN_BANK}), 0.0)"
#: AN AREA LANDS ON THE FLOOR. Broken cracks and low dust run out from the middle and reach the edge of what was struck within a quarter of a
#: second; that is where both stop. `M_FX_Crack`: the alpha is the time that is left, and all else is in the shader, its turn too. It starts ON the floor.
IMPACT_GROUND = {
    "Cracks": {"material": "M_FX_Crack", "burst": 1, "life": (CRACK_LASTS, CRACK_LASTS), "wide": (200.0 / REACHES, 200.0 / REACHES), "tall": (200.0 / REACHES, 200.0 / REACHES),
               "at": f"float3(0, 0, (User.Floor + 2.0) / {SIZE})", "floor": True, "colour": f"{FIRE} * 1.5",
               "alpha": "1.0 - {age}", "grow": "1.0 - 0.0 * {age}", "behind": True},
    "Dust": {"material": "MI_FX_Billow", "burst": 20, "life": (0.4, 0.55), "wide": (38, 46), "tall": (27, 33), "size": f"{SIZE} * (0.6 + rand(1.0))",
             "at": f"{OUT_OF_BANK} * (12.0 + rand(8.0)) + float3(0, 0, 9.0)",
             "speed": f"{OUT_OF_BANK} * (490.0 + 260.0 * frac({BANK} * 0.7548777 + 0.4) + rand(60.0)) + float3(0, 0, 14.0 + rand(26.0))", "drag": 9.0,
             "tilt": 180, "colour": DUST, "alpha": "1.0 - {age}", "grow": f"0.45 + 0.65 * {EASE}"},
    "Stones": {"material": "MI_FX_Chunk", "burst": 12, "life": (0.35, 0.55), "wide": (6, 12), "tall": (8, 15), "size": THICK,
               "at": f"{OUT} * (12.0 + rand(55.0)) + float3(0, 0, 6.0)", "speed": f"({OUT} * (30.0 + rand(60.0)) + float3(0, 0, 120.0 + rand(110.0))) / {THICK}",
               "falls": -560, "tilt": 180, "spin": 300, "colour": STONE, "alpha": "1.0 - 0.1 * {age}",
               "grow": "1.0 - 0.8 * pow({age}, 4.0)"},
}
#: A SHOT IN THE AIR flies along its own X: a dark core with a small hot heart, and rags that stream back from it. A quick cast's trail is
#: `User.Intensity` times as dense, and its colour brighter.
PROJ_BODY = {
    "Smoke": {"material": "MI_FX_Billow", "rate": 45, "denser": True, "life": (0.14, 0.26), "wide": (90, 150), "tall": (90, 150), "at": f"{AROUND} * rand(30.0)",
              "speed": f"{AROUND} * rand(40.0) + float3(0, 0, 30.0)", "drag": 1.0, "tilt": 180, "colour": SOOT, "alpha": "0.9 * (1.0 - {age})",
              "grow": f"0.6 + 0.5 * {EASE}", "behind": True},
    "Frayed": {"material": "MI_FX_FlameDeep", "rate": 45, "denser": True, "life": (0.08, 0.24), "wide": (36, 72), "tall": (90, 210),
               "at": f"({ACROSS} * rand(46.0) + float3(-20.0 - rand(40.0), 0, 0)) * {SIZE}",
               "speed": f"(float3(-150.0 - rand(520.0), 0, 0) + {ACROSS} * rand(90.0)) * {THICK}", "follows": True, "along": True,
               "colour": f"{FIRE} * (0.08 + rand(0.22)) + {ASH} * 0.5", "alpha": "1.0 - {age}", "grow": "1.0 - 0.65 * {age}", "behind": True},
    "Core": {"material": "MI_FX_Billow", "rate": 40, "life": (0.1, 0.16), "wide": (150, 190), "tall": (150, 190), "at": f"{ACROSS} * rand(14.0) * {SIZE}",
             "follows": True, "tilt": 180, "colour": SOOT, "alpha": "sin({age} * 3.14159)", "grow": "0.85 + 0.3 * {age}"},
    "Heart": {"material": "MI_FX_Glow", "rate": 30, "life": (0.08, 0.12), "tilt": 180, "wide": (46, 60), "tall": (90, 116), "at": f"({ACROSS} * rand(8.0) + float3(12.0, 0, 0)) * {SIZE}",
              "follows": True, "colour": f"{FIRE} * 6.0 + 0.2", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
}
#: A SKILL OR A SHOT BEGINS. It starts in the middle of the body and says nothing of the hand, so all of it gathers half an arm before the chest.
#: SEEN FROM THE FIRST MOMENT: all of it stands widest then. THE CORE IS NO LARGER THAN A FIST, or it is a plain ball of light. What is drawn
#: INTO the hand says the damage type as far as a colour can: a warm one's are tongues of flame, a cold one's splinters.
HAND = f"float3(46.0 + 6.0 * {SIZE}, 0.0, 22.0)"
#: TWELVE TONGUES AND NO FLOWER: each comes from a side of its own, is 8 to 40 cm long, and starts when it likes in the first 0.16 seconds.
#: All of it follows from the number of the tongue, because a `rand` in its place would be another one than the `rand` in its speed.
SIDE = f"({ROUND} + 2.3 * frac({NUMBER} * 0.7548777))"
RISES = f"(1.7 * frac({NUMBER} * 0.5698403 + 0.31) - 0.85)"
FROM = f"float3(cos({SIDE}) * sqrt(1.0 - {RISES} * {RISES}), sin({SIDE}) * sqrt(1.0 - {RISES} * {RISES}), {RISES})"
STARTS = f"(0.16 * frac({NUMBER} * 0.4142136))"
AWAY = f"(30.0 + 24.0 * frac({NUMBER} * 0.7320508 + 0.4))"
LONG = f"(8.0 + 32.0 * frac({NUMBER} * 0.6457513 + 0.55))"
INWARD = 170.0
#: How far it still is from the hand.
STILL = f"({AWAY} - {INWARD} * (Particles.Age - {STARTS}))"
TONGUE = {"burst": 12, "life": (0.44, 0.44), "at": f"{HAND} + {FROM} * ({AWAY} + {INWARD} * {STARTS}) * {THICK}", "speed": f"{FROM} * -{INWARD} * {THICK}",
          "follows": True, "along": True, "grow": f"saturate(0.35 + {STILL} / 40.0) + 0.0 * {{age}}"}
SEEN = f"step({STARTS}, Particles.Age) * saturate(({STILL} - 3.0) / 9.0)"
CAST_WINDUP = {
    "Smoke": {"material": "MI_FX_Billow", "burst": 9, "life": (0.3, 0.44), "wide": (30, 48), "tall": (30, 48), "size": THICK,
              "at": f"{HAND} + {AROUND} * (34.0 + rand(16.0)) * {THICK}", "speed": f"{AROUND} * (-86.0 - rand(24.0)) * {THICK}", "follows": True, "tilt": 180,
              "colour": SOOT, "alpha": "min(1.0, 0.5 + {age} * 2.0) * (1.0 - pow({age}, 8.0))", "grow": "1.0 - 0.7 * {age}", "behind": True},
    "Flames": TONGUE | {"material": "MI_FX_FlameDeep", "wide": (1, 1), "tall": (1, 1), "size": f"float2(3.0 + 0.34 * {LONG}, {LONG}) * {THICK}",
                        "colour": f"{FIRE} * (0.8 + rand(0.7))", "alpha": f"{WARM} * {SEEN} * (1.0 - 0.1 * {{age}})"},
    "Splinters": TONGUE | {"material": "MI_FX_Chunk", "wide": (1, 1), "tall": (1, 1), "size": f"float2(2.0 + 0.16 * {LONG}, {LONG}) * {THICK}",
                           "colour": f"{FIRE} * 1.8 + 0.12", "alpha": f"(1.0 - {WARM}) * {SEEN} * (1.0 - 0.1 * {{age}})"},
    "Drawn": {"material": "MI_FX_Ember", "burst": 9, "life": (0.18, 0.4), "wide": (3, 5), "tall": (14, 26), "size": THICK,
              "at": f"{HAND} + {FROM} * -(46.0 + rand(14.0)) * {THICK}", "speed": f"{FROM} * (118.0 + rand(20.0)) * {THICK}", "follows": True, "along": True,
              "colour": f"{FIRE} * (1.6 + rand(2.0))", "alpha": "min(1.0, 0.4 + {age} * 3.0) * (1.0 - pow({age}, 6.0))", "grow": "1.0 - 0.6 * {age}"},
    "Heart": {"material": "MI_FX_Glow", "burst": 1, "life": (0.44, 0.44), "wide": (24, 24), "tall": (24, 24), "size": THICK, "at": HAND, "follows": True,
              "colour": f"{FIRE} * 6.0 + 0.3", "alpha": "1.0 - pow({age}, 10.0)", "grow": f"0.35 + 0.65 * {EASE}"},
}

#: A CREATURE OF THE VOID, OF DEATH OR OF WAR BEGINS A QUICK CAST, 2026-12-24. Until then theirs was the one above in another colour: violet
#: sparks, pale blue ones as the player's own, and glowing ones for War, where nothing glows. Colours of `docs/Enemy_Looks.md` and written out,
#: because the colour of a damage type is the player's too.
SLIME = "lerp(float3(0.003, 0.0025, 0.005), float3(0.020, 0.016, 0.028), rand(1.0))"
VIOLET = "float3(0.235, 0.036, 0.83)"
#: Every fourth is wet with violet light.
LIT = f"step(0.7, frac({NUMBER} * 0.25))"
#: THE VOID: black strings run into a black lump before the chest, which drips. BLACK FIRST, `docs/Enemy_Looks.md`: a wide light behind the lump
#: made a violet ball of it (2026-12-24, the second pictures). `MI_Void_Clot` lets through what is behind it, because its noise eats holes into it
#: and its shape is solid in its middle only; `M_FX_Drop` is solid to its edge. The light is an edge round it and goes before it does. NEARER TO
#: THE CAMERA than the creature's own head, which hid it. A SMALL SHOT'S IS NO SMALLER: most are 40 to 50 cm wide.
WIDE = f"max(1.0, {THICK})"
FAR, FAST = f"(2.0 * {AWAY} * (1.0 - 0.4 * {LIT}))", 340.0
FAR_STILL = f"({FAR} - {FAST} * (Particles.Age - {STARTS}))"
FAR_SEEN = f"step({STARTS}, Particles.Age) * saturate(({FAR_STILL} - 3.0) / 9.0)"
CAST_VOID = {
    "Edge": {"material": "MI_FX_Glow", "burst": 1, "life": (0.33, 0.33), "wide": (185, 185), "tall": (180, 180), "size": WIDE, "at": HAND, "follows": True, "toward": 120.0,
             "colour": f"{VIOLET} * 0.8", "alpha": "1.0 - pow({age}, 3.0)", "grow": f"0.4 + 0.6 * {EASE}", "behind": True},
    "Lump": {"material": "M_FX_Drop", "burst": 9, "life": (0.42, 0.44), "wide": (90, 108), "tall": (86, 104), "size": WIDE, "at": f"{HAND} + {AROUND} * rand(9.0) * {WIDE}",
             "follows": True, "toward": 120.0, "tilt": 180, "spin": 60, "colour": SLIME, "alpha": "1.0 - 0.0 * {age}",
             "grow": f"(0.5 + 0.5 * {EASE}) * (1.0 - pow({{age}}, 10.0))"},
    "Wet": {"material": "MI_Void_Drop", "burst": 6, "life": (0.38, 0.42), "wide": (13, 20), "tall": (24, 40), "size": WIDE, "at": f"{HAND} + {AROUND} * 20.0 * {WIDE}",
            "follows": True, "toward": 124.0, "tilt": 70, "colour": "float3(0.55, 0.50, 0.66) * 0.16", "alpha": "1.0 - pow({age}, 4.0)", "grow": f"0.4 + 0.6 * {EASE}"},
    "Strings": TONGUE | {"material": "MI_Void_Drop", "burst": 16, "wide": (1, 1), "tall": (1, 1), "size": f"float2(24.0 + 0.9 * {LONG}, 2.2 * {LONG}) * {WIDE}",
                         "at": f"{HAND} + {FROM} * ({FAR} + {FAST} * {STARTS}) * {WIDE}", "speed": f"{FROM} * -{FAST} * {WIDE}", "toward": 120.0,
                         "grow": f"saturate(0.35 + {FAR_STILL} / 40.0) + 0.0 * {{age}}",
                         "colour": f"lerp({SLIME}, {VIOLET} * 0.4, {LIT})", "alpha": f"{FAR_SEEN} * (1.0 - 0.1 * {{age}})"},
    "Drips": {"material": "MI_Void_Drop", "burst": 12, "after": 0.06, "life": (0.3, 0.55), "wide": (26, 40), "tall": (26, 42), "size": WIDE, "toward": 120.0,
              "at": f"{HAND} + {AROUND} * float3(34.0, 34.0, 8.0) * {WIDE}", "speed": f"{OUT} * rand(60.0) + float3(0.0, 0.0, rand(130.0) - 60.0)", "falls": f"-620.0 / {SIZE}",
              "along": True, "follows": True, "colour": SLIME, "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - pow({age}, 4.0)"},
}
#: DEATH: cold breath, drawn in, and dry dust that sinks out of it.
GRAVE = "float3(0.42, 0.72, 0.52)"
CAST_DEATH = {
    "Dust": {"material": "MI_FX_Billow", "burst": 9, "life": (0.45, 0.7), "wide": (34, 54), "tall": (30, 48), "size": THICK, "at": f"{HAND} + {AROUND} * (10.0 + rand(18.0)) * {THICK}",
             "speed": f"{AROUND} * 14.0 + float3(0.0, 0.0, -46.0 - rand(40.0))", "tilt": 180, "colour": "lerp(float3(0.022, 0.022, 0.019), float3(0.046, 0.046, 0.039), rand(1.0))",
             "alpha": "0.9 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    "Breath": TONGUE | {"material": "MI_Death_Breath", "burst": 14, "wide": (1, 1), "tall": (1, 1), "size": f"float2(9.0 + 0.34 * {LONG}, 1.7 * {LONG}) * {THICK}",
                        "colour": f"{GRAVE} * (0.18 + rand(0.25)) + 0.04", "alpha": f"0.9 * {SEEN} * (1.0 - 0.1 * {{age}})"},
    "Mist": {"material": "MI_Death_Breath", "burst": 6, "life": (0.4, 0.55), "wide": (26, 42), "tall": (26, 42), "size": THICK, "at": f"{HAND} + {AROUND} * rand(8.0) * {THICK}",
             "speed": f"{AROUND} * 8.0", "follows": True, "tilt": 180, "colour": f"{GRAVE} * (0.18 + rand(0.22)) + 0.04", "alpha": "0.9 - 0.1 * {age}", "grow": f"(0.45 + 0.55 * {EASE}) * (1.0 - pow({{age}}, 6.0))"},
    "Flakes": {"material": "MI_Death_Chip", "burst": 9, "life": (0.4, 0.65), "wide": (5, 9), "tall": (6, 12), "size": THICK, "at": f"{HAND} + {AROUND} * (8.0 + rand(16.0)) * {THICK}",
               "speed": f"{AROUND} * 24.0", "falls": -260, "tilt": 180, "spin": 200, "colour": "lerp(float3(0.130, 0.128, 0.118), float3(0.360, 0.365, 0.350), rand(1.0))",
               "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - pow({age}, 5.0)"},
}
#: WAR: a man sets his foot. Eleven clouds of dry grey-brown dust roll out from under him, most of them the way he will shoot, and earth and a few
#: chips of dull iron fly over them. NO RING, 2026-12-24: thirty even clouds that ran alike were a white circle drawn on the floor. So each has a
#: side, a speed and a size of its own, and together they never lie on more than a third of the way round (`test_general_effects.py`). ALL OF IT
#: IN CENTIMETRES, `follows`: a man's foot is no smaller before a small shot, and the builder would lift the floor with the size. DRAWN A LITTLE
#: TOWARD THE CAMERA, or it fades where it lies on the floor.
FOOT = f"{OUT} * (14.0 + rand(12.0)) + float3(0.0, 0.0, 14.0 - User.Floor)"
DUST_SIDE = f"(0.9 * (frac({NUMBER} * 0.618034 + 0.35) - 0.55) + 3.0 * step(0.8, frac({NUMBER} * 0.4142136 + 0.22)))"
DUST_WAY = f"float3(cos({DUST_SIDE}), sin({DUST_SIDE}), 0.0)"
DUST_FAST = f"(110.0 + 260.0 * frac({NUMBER} * 0.7320508 + 0.35))"
DUST_LARGE = f"(0.24 + 0.76 * frac({NUMBER} * 0.6457513 + 0.48))"
CAST_WAR = {
    "Dust": {"material": "MI_FX_Billow", "burst": 11, "life": (0.55, 0.75), "wide": (1, 1), "tall": (1, 1), "size": f"float2(110.0, 62.0) * {DUST_LARGE}",
             "at": f"{DUST_WAY} * 20.0 + float3(0.0, 0.0, 14.0 - User.Floor)", "follows": True, "toward": 35.0,
             "speed": f"{DUST_WAY} * {DUST_FAST} + float3(0.0, 0.0, 6.0 + rand(26.0))", "drag": 3.8, "tilt": 30,
             "colour": "lerp(float3(0.080, 0.066, 0.049), float3(0.145, 0.122, 0.093), rand(1.0))", "alpha": "0.75 * (1.0 - {age})", "grow": f"0.35 + 0.65 * {EASE}", "behind": True},
    "Earth": {"material": "MI_FX_Chunk", "burst": 26, "life": (0.4, 0.62), "wide": (7, 16), "tall": (8, 19), "size": "1.0", "at": FOOT, "follows": True, "toward": 35.0,
              "speed": f"{OUT} * (60.0 + rand(170.0)) + float3(0.0, 0.0, 150.0 + rand(190.0))", "falls": f"-980.0 / {SIZE}", "drag": 0.3, "tilt": 180, "spin": 420,
              "colour": "lerp(float3(0.20, 0.145, 0.095), float3(0.50, 0.37, 0.25), rand(1.0))", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - pow({age}, 5.0)"},
    "Iron": {"material": "MI_FX_Chunk", "burst": 9, "life": (0.4, 0.6), "wide": (8, 13), "tall": (18, 28), "size": "1.0", "at": FOOT, "follows": True, "toward": 35.0,
             "speed": f"{OUT} * (70.0 + rand(150.0)) + float3(0.0, 0.0, 200.0 + rand(170.0))", "falls": f"-980.0 / {SIZE}", "tilt": 180, "spin": 540,
             "colour": "lerp(float3(0.34, 0.35, 0.37), float3(0.58, 0.60, 0.63), rand(1.0))", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - pow({age}, 5.0)"},
}
#: A WEAPON SWEEPS. 120 degrees, as wide as one of the three turns in which `DirectionOfSwing` draws a blow all round.
STROKES, HALF, RUN = 36, 1.05, 0.04
SHARE = f"({NUMBER} / {STROKES - 1}.0)"
TURN = f"((0.5 - {SHARE}) * {2 * HALF})"
#: What is spread along the swing at random places, each seen once the edge has passed it.
LATER = f"((0.5 - frac({NUMBER} * 0.618034)) * {2 * HALF})"
PASSED = f"step(frac({NUMBER} * 0.618034) * {RUN}, Particles.Age)"


def out_at(turn: str) -> str:
    return f"float3(cos({turn}), sin({turn}), 0.0)"


def on_at(turn: str) -> str:
    return f"float3(sin({turn}), -cos({turn}), 0.0)"


#: How much is left of a place on the edge once the weapon has passed it.
LEFT = f"saturate(1.0 - (Particles.Age - {SHARE} * {RUN}) / 0.12)"
#: THE LIGHT IS ONLY THE EDGE: a thin line in the outer 15 cm, gone a tenth of a second after the weapon. Dust is all that comes behind it.
#: IT ENDS THINNER AND DARKER FROM ITS TAIL: its strokes shrink, and lie so close that they still touch at a third of their size, where they go out.
#: When their alpha alone went down, each was eaten from its two ends, and the tail was a dotted line.
STRIKE_ARC = {
    "Dust": {"material": "MI_FX_Billow", "burst": 11, "life": (0.24, 0.4), "wide": (26, 40), "tall": (48, 76), "at": f"{out_at(LATER)} * (62.0 + rand(26.0)) * {SIZE}",
             "speed": f"{on_at(LATER)} * (60.0 + rand(60.0)) * {SIZE}", "follows": True, "along": True, "drag": 3.0, "colour": DUST,
             "alpha": f"{PASSED} * (0.9 - 0.9 * {{age}})", "grow": f"0.6 + 0.4 * {EASE}", "behind": True},
    # ITS OUTER SIDE IS WHERE THE BLOW STOPS REACHING.
    "Edge": {"material": "MI_FX_Ember", "burst": STROKES, "life": (0.14, 0.14), "wide": (15, 15), "tall": (48, 48),
             "size": f"float2({THICK} * (0.3 + 0.7 * sin({SHARE} * 2.9 + 0.12)), {SIZE})", "at": f"{out_at(TURN)} * (100.0 * {SIZE} - 7.5 * {THICK})",
             "speed": f"{on_at(TURN)} * 5.0", "follows": True, "along": True, "colour": f"{FIRE} * 2.4 + 0.5",
             "alpha": f"step({SHARE} * {RUN}, Particles.Age) * step(0.3, {LEFT}) * (0.6 + 0.4 * {LEFT}) * (1.0 - 0.02 * {{age}})",
             "grow": f"{LEFT} + 0.0 * {{age}}"},
}

#: Each effect by its folder and name, with the effect type that says when it is left out. `FXT_Ambient` comes back when the player does.
SYSTEMS = {
    IMPACTS: {"NS_Impact_Point": ("FXT_Enemy", IMPACT_POINT), "NS_Impact_Ground": ("FXT_Ambient", IMPACT_GROUND)},
    SKILLS: {"NS_Proj_Body": ("FXT_Enemy", PROJ_BODY), "NS_Cast_Windup": ("FXT_PlayerSkill", CAST_WINDUP), "NS_Strike_Arc": ("FXT_Enemy", STRIKE_ARC),
             "NS_Cast_Void": ("FXT_Enemy", CAST_VOID), "NS_Cast_Death": ("FXT_Enemy", CAST_DEATH), "NS_Cast_War": ("FXT_Enemy", CAST_WAR)},
}
#: The rest of the block that `docs/Niagara_Conventions.md`, section 2, asks of every effect the game starts by its damage type.
POSITION = "/Script/Niagara.NiagaraPosition"
BLOCK = (("Scale", FLOAT, {"value": 1.0}, "The radius in metres."),
         ("Intensity", FLOAT, {"value": 1.0}, "How dense the trail of a shot is. A quick cast's is three times this default."),
         ("Duration", FLOAT, {"value": 1.0}, "How long the area lasts, in seconds."),
         ("ImpactNormal", skills.VECTOR, {"x": 0.0, "y": 0.0, "z": 1.0}, "Away from what was struck. Up: the game does not know."),
         ("TargetPosition", POSITION, {"x": 0.0, "y": 0.0, "z": 0.0}, "Where the blow landed."))


class GeneralSystem(skills.System):
    def __init__(self, name: str):
        super().__init__(name)
        skills.tool("AddUserVariables", system=skills.asset(self.path), variablesToAdd=[
            {"name": f"User.{user}", "type": {"classStructOrEnum": skills.asset(kind)}, "description": why,
             "defaultValue": {"struct": skills.asset(kind), "value": value}} for user, kind, value, why in BLOCK])

    def emitter(self, name: str, spec: dict) -> None:
        super().emitter(name, spec)
        if "toward" in spec:
            self.parameters(name, {"Particles.CameraOffset": (FLOAT, {"value": spec["toward"]})})
        if spec.get("denser"):
            self.set(name, skills.EMITTER, "SpawnRate", SpawnRate=f"={float(spec['rate'])} * User.Intensity")

    def save(self) -> None:
        summary = str(skills.tool("GetSystemSummary", system=skills.asset(self.path)))
        lacking = [emitter for emitter in skills.SYSTEMS[self.name] if emitter not in summary]
        if lacking:
            skills.stop(f"{self.name} has no emitter {lacking}")
        if not unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False):
            skills.stop(f"Could not save {self.path}")
        content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
        file = content / skills.FOLDER.removeprefix("/Game/") / f"{self.name}.uasset"
        if not file.is_file() or time.time() - file.stat().st_mtime > 120:
            skills.stop(f"{file} was not written")
        unreal.log(f"Built {self.path}: {len(skills.SYSTEMS[self.name])} emitters, {file.stat().st_size} bytes.")


def build() -> None:
    lacking = {folder: [name for name in systems if not unreal.EditorAssetLibrary.does_asset_exist(f"{folder}/{name}")]
               for folder, systems in SYSTEMS.items()}
    lacking = {folder: names for folder, names in lacking.items() if names}
    if lacking:
        folder, names = next(iter(lacking.items()))
        skills.FOLDER, skills.System, skills.S = folder, GeneralSystem, SIZE
        # ONE AT A TIME, because each has an effect type of its own.
        for name in names:
            kind, emitters = SYSTEMS[folder][name]
            skills.EFFECT_TYPE, skills.SYSTEMS = f"/Game/Effects/EffectTypes/{kind}.{kind}", {name: emitters}
            skills.build()
        del lacking[folder]
    later = [name for names in lacking.values() for name in names]
    unreal.log(f"STILL TO BUILD, START IT AGAIN: {', '.join(later)}" if later else "None is left to build.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the general effects raised {type(error).__name__}: {error}")
        sys.exit(1)
