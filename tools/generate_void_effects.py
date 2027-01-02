"""Build the parts of the Void's looks that are sprites: thrown black slime, the stain on the floor, the ripple. Inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_void_effects.py

NOT RUN YET (2026-12-23). It runs after `tools/generate_effect_materials.py` and builds with the class of `tools/generate_skill_effects.py`, which says
what each word of an emitter means. It builds what has no file: to build one anew, remove its `.uasset` and run it again.

SLIME IS HEAVY, WET AND BLACK. It is torn off in strings, falls, and lies for a moment. The rules of the approved page (`docs/Skill_Looks.md`, "Void"):
violet only as thin edges, no blood, no flesh and no red, which is for warnings. A sprite has no light on it, so a wet glint is a small pale spark of
its own. Black alone is lost on a dark floor (seen on the pictures of the first forms' plan), so every splash has a few violet threads in it.

ALL OF IT STAYS LOW OR IS GONE IN 0.6 SECONDS, but for spots on the floor, so that no warning is hidden.

NS_Void_Splash is made for a body 180 cm high, has its middle at the body's middle, and flies off along its own -X: back toward whoever struck.
NS_Void_Spit is the same thrown along +X, from a device. NS_Void_Burst reaches 100 cm from its middle on the floor. NS_Void_Stain runs 400 cm along its own X on the floor. NS_Void_Ripple reaches 1,500 cm.
NS_Void_Holds is a circle of 800 cm that lies for as long as a gadget holds a skill round itself.
NS_Void_Climb is made for a body 180 cm high: it runs up the legs and sinks in.
NS_Void_Thud presses dust along the floor, a metre far. NS_Void_Creases runs 400 cm along its own X on the floor, most of it near the far end.
NS_Void_TurnsOut reaches 400 cm from its middle on the floor and NS_Void_EyesBreak 600. NS_Void_DropTail runs 260 cm back along its own -X from a body 180 cm high.
NS_Void_FallsIn throws a violet light 150 cm far from its middle, and dust and crumbs a metre along the floor. NS_Void_GoesOut is the same with a light of 330 cm.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402

ALONG, EASE, NUMBER, OUT, PASSED, S, THICK, VIOLET = (
    effects.ALONG, effects.EASE, effects.NUMBER, effects.OUT, effects.PASSED, effects.S, effects.THICK, effects.FIRE)

#: OUR OWN INSTANCES of `M_FX_Sprite`: the shape, the noise, and what differs from its defaults. The slime covers what is behind it.
DROP, CLOT, FILM = "MI_Void_Drop", "MI_Void_Clot", "MI_Void_Film"
INSTANCES = {
    # A DROP, drawn out along its way. A hard edge, or it would be smoke.
    DROP: ("T_FX_Ember", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 0.2, "Heat": 1.2, "Cover": 1.0, "FadeNear": 1.0}),
    # A TORN LUMP of it: the noise eats holes into it as it flies.
    CLOT: ("T_FX_Soft", "T_FX_Noise", {"NoiseScale": 0.8, "NoiseSpeed": 0.4, "NoiseAmount": 0.9, "Wobble": 0.4, "Softness": 0.12, "Heat": 1.0, "Cover": 1.0,
                                       "FadeNear": 3.0}),
    # AND WHAT LIES ON THE FLOOR.
    FILM: ("T_FX_Scorch", "T_FX_Noise", {"NoiseAmount": 0.35, "NoiseSpeed": 0.12, "Wobble": 0.2, "Softness": 0.12, "Heat": 1.0, "Cover": 1.0,
                                         "FadeNear": 0.5}),
}

SLIME = "lerp(float3(0.003, 0.0025, 0.005), float3(0.020, 0.016, 0.028), rand(1.0))"
GLINT = "float3(0.55, 0.50, 0.66)"
#: Half round to the side of -X, evenly spread, and how that side is thrown up.
BACK = f"float3(-cos(({ALONG} - 0.5) * 2.6), sin(({ALONG} - 0.5) * 2.6), 0.0)"

#: And to the side of +X, for what is spat at an enemy.
AHEAD = BACK.replace("-cos", "cos")

SYSTEMS = {
    "NS_Void_Splash": {
        # THE BLOW: a lump at once, larger than a fist, that tears apart within a tenth of a second.
        "Clap": {"material": CLOT, "burst": 2, "life": (0.09, 0.12), "wide": (60, 78), "tall": (55, 72), "at": "float3(-16.0, 0.0, 18.0)", "tilt": 180,
                 "colour": SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": f"0.35 + 0.8 * {EASE}"},
        "Edge": {"material": "MI_FX_Glow", "burst": 1, "life": (0.07, 0.07), "wide": (120, 120), "tall": (105, 105), "at": "float3(-14.0, 0.0, 18.0)",
                 "colour": f"{VIOLET} * 1.6", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}", "behind": True},
        # STRINGS: what is torn off, long and thin.
        "Strings": {"material": DROP, "burst": 11, "life": (0.16, 0.30), "wide": (7, 13), "tall": (55, 115), "at": f"{BACK} * 12.0 + float3(0.0, 0.0, 16.0)",
                    "speed": f"({BACK} + float3(0.0, 0.0, 0.15 + rand(0.7))) * (260.0 + rand(260.0))", "drag": 3.4, "falls": -420, "along": True,
                    "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.55 * {age}"},
        "Lumps": {"material": CLOT, "burst": 9, "life": (0.3, 0.55), "wide": (14, 26), "tall": (14, 26), "at": f"{BACK} * 14.0 + float3(0.0, 0.0, 14.0)",
                  "speed": f"{BACK} * (90.0 + rand(200.0)) + float3(0.0, 0.0, 90.0 + rand(170.0))", "drag": 0.8, "falls": -980, "tilt": 180, "spin": 360,
                  "colour": SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": "1.0 - 0.45 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "burst": 7, "life": (0.12, 0.28), "wide": (2, 4), "tall": (7, 15), "at": f"{BACK} * 16.0 + float3(0.0, 0.0, 18.0)",
                   "speed": f"{BACK} * (150.0 + rand(220.0)) + float3(0.0, 0.0, 70.0 + rand(150.0))", "drag": 1.4, "falls": -900, "along": True,
                   "colour": f"{GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Threads": {"material": "MI_FX_Ember", "burst": 5, "life": (0.14, 0.24), "wide": (3, 5), "tall": (45, 85), "at": f"{BACK} * 10.0 + float3(0.0, 0.0, 16.0)",
                    "speed": f"({BACK} + float3(0.0, 0.0, rand(0.6))) * (240.0 + rand(240.0))", "drag": 3.4, "falls": -300, "along": True,
                    "colour": f"{VIOLET} * 1.5", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Spots": {"material": FILM, "burst": 6, "after": 0.28, "life": (0.6, 1.1), "wide": (14, 34), "tall": (12, 28), "at": f"{BACK} * (35.0 + rand(65.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    "NS_Void_Burst": {
        # A CROWN OF SLIME, pressed outward along the floor as far as the blow reaches. Below the waist.
        "Film": {"material": FILM, "burst": 1, "life": (0.8, 0.8), "wide": (190, 190), "tall": (190, 190), "at": "float3(0, 0, 1)", "floor": True, "tilt": 180,
                 "colour": SLIME, "alpha": "1.0 - {age} * {age}", "grow": f"0.15 + 0.85 * {EASE}", "behind": True},
        "Edge": {"material": "MI_FX_Ring", "burst": 1, "life": (0.24, 0.24), "wide": (205, 205), "tall": (205, 205), "at": "float3(0, 0, 1)", "floor": True,
                 "colour": f"{VIOLET} * 0.8", "alpha": "0.8 * (1.0 - {age})", "grow": f"0.12 + 0.88 * {EASE}"},
        "Clap": {"material": CLOT, "burst": 3, "life": (0.09, 0.12), "wide": (70, 95), "tall": (40, 55), "at": f"{OUT} * 14.0 + " + effects.on_the_floor("18.0"),
                 "tilt": 180, "colour": SLIME, "alpha": "1.0 - 0.8 * {age}", "grow": f"0.4 + 0.8 * {EASE}"},
        "Crown": {"material": CLOT, "burst": 26, "life": (0.24, 0.42), "wide": (20, 34), "tall": (28, 48), "at": f"{OUT} * 10.0 + " + effects.on_the_floor("12.0"),
                  "speed": f"{OUT} * (250.0 + rand(60.0)) + float3(0.0, 0.0, 30.0 + rand(80.0))", "drag": 2.6, "falls": -420, "along": True, "colour": SLIME,
                  "alpha": "1.0 - {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}"},
        "Strings": {"material": DROP, "burst": 18, "life": (0.2, 0.34), "wide": (6, 11), "tall": (45, 90), "at": f"{OUT} * 14.0 + " + effects.on_the_floor("14.0"),
                    "speed": f"{OUT} * (270.0 + rand(90.0)) + float3(0.0, 0.0, 40.0 + rand(120.0))", "drag": 2.6, "falls": -500, "along": True, "colour": SLIME,
                    "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "burst": 14, "life": (0.16, 0.34), "wide": (2, 4), "tall": (6, 13), "at": f"{OUT} * 18.0 + " + effects.on_the_floor("14.0"),
                   "speed": f"{OUT} * (160.0 + rand(200.0)) + float3(0.0, 0.0, 60.0 + rand(120.0))", "drag": 2.0, "falls": -700, "along": True,
                   "colour": f"{GLINT} * 0.9", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Spots": {"material": FILM, "burst": 12, "after": 0.24, "life": (0.6, 1.2), "wide": (10, 24), "tall": (9, 20), "at": f"{OUT} * (62.0 + rand(38.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    "NS_Void_Stain": {
        # FROM THE DEVICE TO THE USER over the floor: patch after patch as it passes, and the last one gone within a second.
        "Head": {"material": CLOT, "burst": 3, "life": (0.12, 0.12), "wide": (34, 46), "tall": (26, 34), "at": effects.on_the_floor("8.0"),
                 "speed": "float3(3300.0, 0.0, 0.0)", "follows": True, "along": True, "size": f"float2({THICK}, {THICK})", "colour": SLIME,
                 "alpha": "1.0 - 0.3 * {age}", "grow": "0.8 + 0.2 * {age}"},
        "Patches": {"material": FILM, "burst": 34, "life": (0.45, 0.85), "wide": (40, 66), "tall": (30, 48),
                    "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 9.0 * {effects.BESIDE}, 1.0)", "follows": True, "floor": True,
                    "size": f"float2({THICK}, {THICK})", "colour": SLIME, "alpha": f"{PASSED} * (1.0 - {{age}} * {{age}})",
                    "grow": f"0.35 + 0.65 * {EASE}", "behind": True},
        "Glints": {"material": "MI_FX_Ember", "burst": 12, "life": (0.3, 0.5), "wide": (2, 4), "tall": (8, 16),
                   "at": f"float3({ALONG} * 400.0, (rand(2.0) - 1.0) * 14.0 * {effects.BESIDE}, 0.0) + " + effects.on_the_floor("5.0"), "follows": True,
                   "speed": "float3(rand(60.0), 0.0, 20.0 + rand(40.0))", "drag": 1.5, "along": True, "size": f"float2({THICK}, {THICK})",
                   "colour": f"{VIOLET} * 1.2", "alpha": f"{PASSED} * (1.0 - {{age}})", "grow": "1.0 - 0.5 * {age}"},
    },
    "NS_Void_Ripple": {
        # LOW AND FAST over the floor as far as the wave arms traps, out of one lump that bursts where it begins.
        "Clap": {"material": CLOT, "burst": 3, "life": (0.09, 0.12), "wide": (130, 170), "tall": (70, 95), "at": f"{OUT} * 25.0 + " + effects.on_the_floor("30.0"),
                 "tilt": 180, "colour": SLIME, "alpha": "1.0 - 0.8 * {age}", "grow": f"0.4 + 0.8 * {EASE}"},
        "First": {"material": "MI_FX_Ring", "burst": 1, "life": (0.45, 0.45), "wide": (3060, 3060), "tall": (3060, 3060), "at": "float3(0, 0, 1)", "floor": True,
                  "colour": "float3(0.010, 0.008, 0.014)", "alpha": "1.0 - 0.9 * {age} * {age}", "grow": f"0.03 + 0.97 * {EASE}"},
        "Edge": {"material": "MI_FX_Ring", "burst": 1, "life": (0.45, 0.45), "wide": (3120, 3120), "tall": (3120, 3120), "at": "float3(0, 0, 2)", "floor": True,
                 "colour": f"{VIOLET} * 0.35", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.03 + 0.97 * {EASE}", "behind": True},
        "Lumps": {"material": CLOT, "burst": 60, "life": (0.3, 0.45), "wide": (22, 40), "tall": (26, 44), "at": f"{OUT} * 40.0 + " + effects.on_the_floor("8.0"),
                  "speed": f"{OUT} * (5200.0 + rand(900.0)) + float3(0.0, 0.0, 20.0 + rand(40.0))", "drag": 3.6, "falls": -120, "along": True, "colour": SLIME,
                  "alpha": "1.0 - {age}", "grow": f"0.6 + 0.4 * {EASE}"},
    },
    "NS_Void_Holds": {
        # A SKILL HELD ROUND A GADGET: a wet black line in the floor where it ends, with a thin violet edge, because black alone is lost on a dark floor.
        # LOW AND QUIET, for it may lie there for a whole fight. NO MOUTHS IN IT: those belong to what eats.
        "Edge": {"material": "MI_FX_Ring", "rate": 1.4, "life": (1.6, 1.6), "wide": (1600, 1600), "tall": (1600, 1600), "at": "float3(0, 0, 1)", "floor": True,
                 "follows": True, "colour": f"{VIOLET} * 0.3", "alpha": "sin({age} * 3.14159)", "grow": "0.99 + 0.01 * {age}"},
        "Line": {"material": FILM, "rate": 60, "life": (1.6, 2.4), "wide": (44, 84), "tall": (18, 30), "at": f"{OUT} * (780.0 + rand(18.0)) + float3(0.0, 0.0, 1.0)",
                 "floor": True, "follows": True, "tilt": 180, "size": THICK, "colour": SLIME, "alpha": "sin({age} * 3.14159)", "grow": f"0.6 + 0.4 * {EASE}", "behind": True},
        "Beat": {"material": "MI_FX_Ring", "rate": 0.5, "life": (0.9, 0.9), "wide": (1600, 1600), "tall": (1600, 1600), "at": "float3(0, 0, 1)", "floor": True,
                 "follows": True, "colour": f"{VIOLET} * 0.2", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.05 + 0.95 * {EASE}"},
        # BUBBLES that rise out of it and burst.
        "Bubbles": {"material": CLOT, "rate": 14, "life": (0.3, 0.6), "wide": (9, 18), "tall": (9, 18), "at": f"{OUT} * (774.0 + rand(26.0)) + " + effects.on_the_floor("4.0"),
                    "speed": "float3(0.0, 0.0, 14.0 + rand(22.0))", "drag": 0.8, "follows": True, "size": THICK, "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}",
                    "grow": "0.4 + 0.8 * {age}"},
        "Glints": {"material": "MI_FX_Ember", "rate": 18, "life": (0.25, 0.5), "wide": (2, 4), "tall": (7, 14), "at": f"{OUT} * (772.0 + rand(26.0)) + " + effects.on_the_floor("5.0"),
                   "speed": "float3(0.0, 0.0, 40.0 + rand(70.0))", "drag": 1.2, "falls": -260, "follows": True, "along": True, "size": THICK, "colour": f"{GLINT} * 0.6",
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    },
    "NS_Void_Climb": {
        # UP THE LEGS AND INTO THE BODY, and nothing is left on it: the horror stays on hands and weapon.
        "Runs": {"material": CLOT, "burst": 16, "life": (0.3, 0.5), "wide": (13, 22), "tall": (30, 52), "at": f"{OUT} * 21.0 + float3(0.0, 0.0, -82.0)",
                 "speed": f"{OUT} * -22.0 + float3(0.0, 0.0, 210.0 + rand(150.0))", "drag": 1.2, "follows": True, "along": True, "size": "1.0", "colour": SLIME,
                 "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Pool": {"material": FILM, "burst": 1, "life": (0.45, 0.45), "wide": (120, 120), "tall": (105, 105), "at": "float3(0, 0, 1)", "floor": True, "tilt": 180,
                 "colour": SLIME, "alpha": "1.0 - 0.5 * {age}", "grow": "1.0 - 0.85 * {age} * {age}", "behind": True},
        "Sinks": {"material": "MI_FX_Ember", "burst": 8, "after": 0.18, "life": (0.16, 0.3), "wide": (3, 5), "tall": (22, 40), "at": f"{OUT} * 17.0 + float3(0.0, 0.0, -30.0 + rand(60.0))",
                  "speed": f"{OUT} * -40.0 + float3(0.0, 0.0, 60.0)", "drag": 1.0, "follows": True, "along": True, "size": "1.0", "colour": f"{VIOLET} * 1.1",
                  "alpha": "1.0 - {age}", "grow": "1.0 - 0.7 * {age}"},
        "Beat": {"material": "MI_FX_Glow", "burst": 1, "after": 0.3, "life": (0.12, 0.12), "wide": (110, 110), "tall": (150, 150), "at": "float3(0.0, 0.0, 5.0)",
                 "follows": True, "colour": f"{VIOLET} * 0.7", "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}", "behind": True},
    },
}

#: FROM A TRAP OR A GADGET TOWARD THE ENEMY: the same slime, thrown the other way, and nothing on the floor so far from it.
#: DUST OF THE VOID'S FLOOR, grey-violet. ITS LIT SIDE IS SEEN AT 110 TO 130 of 255 (the coordinating session, 2026-12-31: `NS_Void_Thud` was "hardly
#: seen: the Void's dust is as dark as the floor"; it was told 0.045 to 0.095, which the lit material shows at 60 to 85 over a floor of 72).
DUST = "(float3(0.105, 0.099, 0.120) * (0.92 + rand(0.16)))"
#: THE VOID'S TWO BLOWS ARE 2 TO 3 m WIDE IN PLAY (the coordinating session, 2026-12-31; in the pictures their dust was a clump of 0.9 m): the recipe's
#: thrown dust (`effects.thrown_dust`) for a blow that reaches 1.3 m, six balls of 1.4 to 2.0 m. ITS DUST IS THE DARKEST OF THE FOUR KINDS, so it covers
#: a half at first where the others cover three tenths.
VOID_REACH, VOID_COVERS = 130.0, 0.5
STONE = "lerp(float3(0.030, 0.029, 0.028), float3(0.110, 0.105, 0.100), rand(1.0))"
#: WHERE THE CREASES ARE HIGHEST: more and more toward the far end, where the player stands.
FAR_ALONG = f"(1.0 - (1.0 - {ALONG}) * (1.0 - {ALONG})) * 400.0"
SYSTEMS |= {
    "NS_Void_Thud": {
        # WHAT WAS HANGING FALLS IN, and the floor under it answers: low dust pressed outward, uneven, a metre far, and a few stones that jump. No light and no ring.
        # THE DUST IS THE RECIPE'S (`effects.thrown_dust`): 18 single clouds of the floor's own darkness were "hardly seen", and one
        # small wave of simulated clouds was a clump. IT BEGINS 0.15 s AFTER THE EFFECT: so long the form takes to fall in, and the game shows that.
        "Dust": effects.thrown_dust(VOID_REACH, DUST, VOID_COVERS, after=0.15, life=(0.55, 0.65)),
        "Stones": {"material": "MI_FX_Chunk", "burst": 12, "after": 0.15, "life": (0.3, 0.5), "wide": (4, 10), "tall": (5, 12), "at": f"{OUT} * (15.0 + rand(40.0)) + " + effects.on_the_floor("4.0"),
                   "speed": f"{OUT} * (60.0 + rand(150.0)) + float3(0.0, 0.0, 90.0 + rand(120.0))", "drag": 0.4, "falls": -980, "tilt": 180, "spin": 420, "colour": STONE,
                   "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    "NS_Void_Creases": {
        # DUST THAT IS PRESSED OUT OF THE FLOOR WHERE IT FOLDS, and nothing else: the small stones that rolled down its slopes were drawn as round black dots that lay
        # about the folds like errors (the coordinating session, 2026-12-30).
        "Dust": {"material": "MI_FX_Dust", "burst": 24, "life": (0.35, 0.75), "wide": (44, 80), "tall": (26, 44), "at": f"float3({FAR_ALONG}, (rand(2.0) - 1.0) * 85.0 * {effects.BESIDE}, 0.0) + " + effects.on_the_floor("10.0"),
                 "follows": True, "speed": "float3(rand(80.0) - 40.0, (rand(2.0) - 1.0) * 90.0, 14.0 + rand(34.0))", "drag": 2.6, "tilt": 180, "size": f"float2({THICK}, {THICK})",
                 # LIGHTER THAN THE FLOOR IT IS PRESSED OUT OF: in the floor's own darkness it was not seen at all.
                 "colour": f"{DUST} * 1.7", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
    },
    "NS_Void_FallsIn": {
        # WHERE CRUSH'S BALL HAS FALLEN INTO ITSELF (`BallEnds` in `CataclysmSkillVisualsVoid.cpp`): as its point shines, 0.18 seconds after it began
        # to end, a violet light without a shadow falls on the enemy and the floor for a tenth of a second (the coordinating session, 2026-12-30: the hit was weaker
        # than the old one). Then, with the ripple, low dust of the floor and crumbs of 2 to 4 cm jump a metre outward and are gone after half a second:
        # the dust is the recipe's (`effects.thrown_dust`). No sprite of light: the point itself is the lens's (`LENS_LIGHT` in `tools/void_staff_texts.py`),
        # and so is its torn moment, five rays unlike each other.
        "Light": {"light": 150.0, "burst": 1, "after": 0.18, "life": (0.10, 0.10), "wide": (1, 1), "tall": (1, 1), "at": "float3(0.0, 0.0, 0.0)",
                  "colour": f"{VIOLET} * 12.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0"},
        "Dust": effects.thrown_dust(VOID_REACH, DUST, VOID_COVERS, after=0.20, life=(0.5, 0.6)),
        "Crumbs": {"material": "MI_FX_Chunk", "burst": 26, "after": 0.20, "life": (0.25, 0.4), "wide": (2, 4), "tall": (2, 4), "at": f"{OUT} * (8.0 + rand(22.0)) + " + effects.on_the_floor("3.0"),
                   "speed": f"{OUT} * (170.0 + rand(200.0)) + float3(0.0, 0.0, 60.0 + rand(90.0))", "drag": 0.6, "falls": -980, "tilt": 180, "spin": 420, "colour": STONE,
                   "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
}
# WHERE THE STAFF'S SHOT HAS (`BallFallsIntoItself`): between the struck body and the camera, about 180 cm over the floor and 110 from a man's middle, where Crush's
# light would not reach the floor. One light is as short as a flash and the other is seen in four pictures of thirty a second at the least, 0.13 seconds; both begin
# with the point and stand where it does. Dust and crumbs are Crush's, on the floor under it.
SYSTEMS["NS_Void_GoesOut"] = {
    "Flash": SYSTEMS["NS_Void_FallsIn"]["Light"] | {"light": 330.0, "colour": f"{VIOLET} * 5.0"},
    "Light": SYSTEMS["NS_Void_FallsIn"]["Light"] | {"light": 330.0, "life": (0.17, 0.17), "colour": f"{VIOLET} * 9.0"},
    **{name: spec for name, spec in SYSTEMS["NS_Void_FallsIn"].items() if name != "Light"},
}
SYSTEMS["NS_Void_Spit"] = {
    name: {word: said.replace(BACK, AHEAD).replace("float3(-1", "float3(1") if isinstance(said, str) else said for word, said in spec.items()}
    for name, spec in SYSTEMS["NS_Void_Splash"].items() if name != "Spots"}


# ---------------------------------------------------------------- THE GREATSWORD'S (the coordinating session's order of 2027-01-01)
#: So long after the blow a Dark Star's skin has opened (`CLOT` in `tools/void_staff_texts.py` swells it for 0.16 seconds).
OPENS = 0.14
#: ONE SIDE OF THE LIGHT STAYS DARK: a fifth of the way round nothing breaks out, the same fifth that `effects.one_wave` leaves open for this name.
BROKEN = OUT.replace(effects.ROUND, f"({ALONG} * {5.02} + {sum(map(ord, 'NS_Void_EyesBreak')) % 63 / 10.0})")
SYSTEMS |= {
    "NS_Void_TurnsOut": {
        # DARK STAR TURNS INSIDE OUT. Its violet inside shines once, and what it was made of is thrown flat over the floor as far as it strikes: torn lumps and strings,
        # some with the violet of the inside on them, in several sizes. NO RING AND NO ROUND STAIN: lumps, patches and dust, no two alike.
        "Light": {"light": 320.0, "burst": 1, "after": OPENS, "life": (0.12, 0.12), "wide": (1, 1), "tall": (1, 1), "at": effects.on_the_floor("60.0"),
                  "colour": f"{VIOLET} * 14.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0"},
        "Clap": {"material": CLOT, "burst": 5, "after": OPENS, "life": (0.09, 0.12), "wide": (90, 140), "tall": (60, 95), "at": f"{OUT} * 30.0 + " + effects.on_the_floor("45.0"),
                 "tilt": 180, "colour": SLIME, "alpha": "1.0 - 0.8 * {age} * {age}", "grow": f"0.5 + 0.8 * {EASE}"},
        "Lumps": {"material": CLOT, "burst": 24, "after": OPENS, "life": (0.34, 0.62), "wide": (18, 52), "tall": (24, 70), "at": f"{OUT} * 34.0 + " + effects.on_the_floor("40.0"),
                  "speed": f"{OUT} * (520.0 + rand(620.0)) + float3(0.0, 0.0, 60.0 + rand(190.0))", "drag": 2.4, "falls": -760, "along": True, "colour": SLIME,
                  "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.6 + 0.4 * {EASE}"},
        "Strings": {"material": DROP, "burst": 26, "after": OPENS, "life": (0.26, 0.46), "wide": (6, 13), "tall": (70, 190), "at": f"{OUT} * 40.0 + " + effects.on_the_floor("42.0"),
                    "speed": f"{OUT} * (760.0 + rand(640.0)) + float3(0.0, 0.0, 40.0 + rand(170.0))", "drag": 2.8, "falls": -620, "along": True, "colour": SLIME,
                    "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Inside": {"material": DROP, "burst": 15, "after": OPENS, "life": (0.16, 0.34), "wide": (4, 9), "tall": (50, 150), "at": f"{OUT} * 36.0 + " + effects.on_the_floor("44.0"),
                   "speed": f"{OUT} * (700.0 + rand(700.0)) + float3(0.0, 0.0, 60.0 + rand(200.0))", "drag": 3.0, "falls": -500, "along": True, "colour": f"{VIOLET} * (1.6 + rand(1.8))",
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}", "front": True},
        "Dust": effects.thrown_dust(400.0, DUST, 0.34, after=OPENS, life=(0.62, 0.74)),
        "Spots": {"material": FILM, "burst": 22, "after": OPENS + 0.16, "life": (0.34, 0.6), "wide": (20, 62), "tall": (16, 44), "at": f"{OUT} * (90.0 + rand(290.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": SLIME, "alpha": "0.8 * (1.0 - {age} * {age})", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
        "Glints": {"material": "MI_FX_Ember", "burst": 20, "after": OPENS, "life": (0.2, 0.44), "wide": (2, 5), "tall": (8, 18), "at": f"{OUT} * 30.0 + " + effects.on_the_floor("40.0"),
                   "speed": f"{OUT} * (260.0 + rand(700.0)) + float3(0.0, 0.0, 120.0 + rand(240.0))", "drag": 2.0, "falls": -900, "along": True, "colour": f"{GLINT} * 0.9",
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    },
    "NS_Void_DropTail": {
        # BEHIND THE DROP FALL INWARD'S USER FALLS AS: one violet streak that is rooted in its point, a black string beside it, and drops that stay behind in the air and fall. WITH
        # THE BODY: a leap is over in a third of a second, and what stands in the air behind it would lie in steps.
        "Root": {"material": "MI_FX_Ember", "rate": 26, "life": (0.09, 0.12), "wide": (13, 19), "tall": (110, 150), "at": "float3(-62.0 - rand(10.0), (rand(2.0) - 1.0) * 3.0, 62.0 + rand(8.0))",
                 "speed": "float3(-420.0, 0.0, 300.0)", "follows": True, "along": True, "colour": f"{VIOLET} * 5.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
        "Streak": {"material": "MI_FX_Ember", "rate": 34, "life": (0.16, 0.24), "wide": (5, 9), "tall": (130, 200), "at": "float3(-110.0 - rand(26.0), (rand(2.0) - 1.0) * 7.0, 96.0 + rand(16.0))",
                   "speed": "float3(-620.0 - rand(160.0), (rand(2.0) - 1.0) * 26.0, 380.0 + rand(90.0))", "drag": 2.0, "follows": True, "along": True, "colour": f"{VIOLET} * 2.6",
                   "alpha": "0.8 * (1.0 - {age})", "grow": "1.0 - 0.7 * {age}"},
        "String": {"material": DROP, "rate": 24, "life": (0.14, 0.22), "wide": (8, 15), "tall": (90, 150), "at": "float3(-78.0 - rand(20.0), (rand(2.0) - 1.0) * 14.0, 66.0 + rand(18.0))",
                   "speed": "float3(-460.0 - rand(200.0), (rand(2.0) - 1.0) * 40.0, 250.0 + rand(120.0))", "drag": 2.0, "follows": True, "along": True, "colour": SLIME,
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}", "behind": True},
        "Drops": {"material": DROP, "rate": 60, "life": (0.3, 0.5), "wide": (5, 11), "tall": (12, 30), "at": f"{OUT} * rand(34.0) + float3(-30.0, 0.0, 10.0 + rand(50.0))",
                  "speed": f"{OUT} * rand(70.0)", "drag": 0.6, "falls": -900, "along": True, "colour": SLIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
    },
    "NS_Void_EyesBreak": {
        # THE VIOLET LIGHT OF THE FOUR EYES BREAKS OUT as far as it strikes: low, along the floor, torn into rays of several lengths, and a low violet mist that runs out with
        # them. NEVER A CLOSED BAND: one side stays dark, and the fastest rays are far ahead of the slowest.
        "Light": {"light": 520.0, "burst": 1, "life": (0.16, 0.16), "wide": (1, 1), "tall": (1, 1), "at": effects.on_the_floor("90.0"),
                  "colour": f"{VIOLET} * 16.0", "alpha": "1.0 - {age} * {age}", "grow": "1.0"},
        "Lances": {"material": "MI_FX_Ember", "burst": 9, "life": (0.09, 0.12), "wide": (10, 18), "tall": (150, 330), "at": f"{BROKEN} * (60.0 + rand(50.0)) + " + effects.on_the_floor("48.0"),
                   "speed": f"{BROKEN} * (900.0 + rand(900.0))", "along": True, "colour": f"{VIOLET} * 7.0", "alpha": "1.0 - {age} * {age}", "grow": f"0.6 + 0.6 * {EASE}", "front": True},
        "Rays": {"material": "MI_FX_Ember", "burst": 46, "life": (0.3, 0.52), "wide": (6, 15), "tall": (60, 210), "at": f"{BROKEN} * (50.0 + rand(40.0)) + " + effects.on_the_floor("26.0"),
                 "speed": f"{BROKEN} * (1100.0 + rand(1500.0)) + float3(0.0, 0.0, rand(40.0))", "drag": 3.2, "along": True, "colour": f"{VIOLET} * (2.2 + rand(3.4))",
                 "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Mist": {"material": "MI_FX_Dust", "burst": 40, "life": (0.45, 0.6), "wide": (60, 90), "tall": (40, 56), "at": f"{OUT} * 70.0 + " + effects.on_the_floor("16.0"),
                 "speed": f"{OUT} * 1950.0", "drag": 3.4, "colour": f"{VIOLET} * 0.42", "alpha": "0.3 * (1.0 - {age})", "grow": f"0.6 + 0.6 * {EASE}"},
        "Lumps": {"material": CLOT, "burst": 16, "life": (0.3, 0.6), "wide": (12, 30), "tall": (16, 40), "at": f"{BROKEN} * 50.0 + " + effects.on_the_floor("50.0"),
                  "speed": f"{BROKEN} * (420.0 + rand(900.0)) + float3(0.0, 0.0, 90.0 + rand(200.0))", "drag": 2.0, "falls": -900, "along": True, "colour": SLIME,
                  "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.6 + 0.4 * {EASE}"},
        "Embers": {"material": "MI_FX_Ember", "burst": 26, "life": (0.45, 0.85), "wide": (2, 5), "tall": (6, 14), "at": f"{BROKEN} * (90.0 + rand(360.0)) + " + effects.on_the_floor("14.0"),
                   "speed": f"{BROKEN} * (120.0 + rand(160.0)) + float3(0.0, 0.0, 60.0 + rand(90.0))", "drag": 1.2, "falls": -170, "along": True, "colour": f"{VIOLET} * 2.4",
                   "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    },
}


def instances() -> None:
    parent = unreal.EditorAssetLibrary.load_asset(f"{fx.MATERIALS}/M_FX_Sprite") or fx.stop("M_FX_Sprite is not there")
    for name, (shape, noise, numbers) in INSTANCES.items():
        if unreal.EditorAssetLibrary.does_asset_exist(f"{fx.MATERIALS}/{name}"):
            unreal.log(f"{name} is there already.")
            continue
        made = fx.create(name, fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(made, parent)
        for parameter, picture in (("Shape", shape), ("Noise", noise)):
            texture = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{picture}") or fx.stop(f"{picture} is not there")
            fx.LIBRARY.set_material_instance_texture_parameter_value(made, parameter, texture)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(made, parameter) != texture:
                fx.stop(f"{name}: {parameter} was not set")
        for parameter, value in numbers.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(made, parameter, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(made, parameter) - value) > 0.0001:
                fx.stop(f"{name}: {parameter} was not set")
        fx.LIBRARY.update_material_instance(made)
        fx.save(made)


#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    # ONE OF SEVERAL EDITORS looks after the instances, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`). It makes only what is
    # missing; an editor that did not take them does not wait for them, so start several only when the instances are there.
    if effects.claim("VoidInstances"):
        instances()
    # THE CLASS BUILDS WHAT ITS OWN MODULE LISTS: its last look at a system and its way to leave no emitter half compiled are the same here.
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the Void's effects raised {type(error).__name__}: {error}")
        sys.exit(1)
