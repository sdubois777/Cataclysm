"""Build what War's Spear leaves in the air and on the floor: seven effects of dust, clods and stones. In the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_war_spear.py     # again until its last line says nothing is left

NOT RUN YET (2026-12-30). It runs after `generate_war_effects.py`, whose materials and words it uses, and makes no picture, material or model of its own. It
builds what has no file: to build one anew, remove its `.uasset` and run it again.

NOTHING HERE GLOWS, and none of it lays a floor or draws a ring (`docs/Skill_Looks.md`, "War"). The machines, the stakes, the shields and the bolts are models
(`CataclysmMinionBodiesWar.cpp`, `CataclysmWarSpearLooks.cpp`). THERE IS NO STEEL IN THE AIR: the spear is in the hand and is seen there, so a bright streak along its
thrust would be a second one.

HOW LARGE EACH IS: `_Jab` and `_Heel_Marks` run along their own X, 300 and 800 cm; `_Stakes`, `_Upheaved` and `_Clap` reach 200, 100 and 40 cm from their middle; `_Gallop` and
`_Thrown_Down` are made for a body 180 cm high. `CataclysmSkillVisualsWarSpear.cpp` holds these sizes.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_greatsword as greatsword  # noqa: E402

ALONG, EASE, NUMBER, OUT, THICK = effects.ALONG, effects.EASE, effects.NUMBER, effects.OUT, effects.THICK
on_the_floor = effects.on_the_floor
DUST, FADES = war.DUST, war.FADES
crumbs, drops, dust, sparks = war.crumbs, war.drops, war.dust, war.sparks
CLOD, PALE, SIDE, kick, splinters = greatsword.CLOD, greatsword.PALE, greatsword.SIDE, greatsword.kick, greatsword.splinters

#: WHERE IMPALER'S FIVE STAKES COME OUT, a fifth of a turn apart and about 110 cm from the enemy between them (`CataclysmMinionBodiesWar.cpp`), each heap somewhat out of its
#: place and of a strength of its own, so that five are seen and no ring.
STAKE = f"floor(fmod({NUMBER}, 5.0))"
LOT = f"frac(sin({STAKE} * 78.233 + 1.7) * 437.58)"
STAKE_WAY = f"float3(cos({STAKE} * 1.256637 + 0.3 * {LOT}), sin({STAKE} * 1.256637 + 0.3 * {LOT}), 0.0)"
STRONG = f"(0.45 + 0.55 * {LOT})"

SYSTEMS = {
    # THE BASIC ATTACK, 300 cm along X: a short jet of dust off the POINT of the spear, narrow, that stops as hard as the arm does.
    "NS_War_Jab": {
        "Jet": dust(13, "float3(168.0 + rand(46.0), (rand(2.0) - 1.0) * 5.0, 8.0 + (rand(2.0) - 1.0) * 5.0)", "float3(560.0 + rand(520.0), (rand(2.0) - 1.0) * 34.0, (rand(2.0) - 1.0) * 26.0)",
                    (20, 40), 0.75, life=(0.16, 0.34), drag=7.0, tall=(13, 24), tilt=10, follows=True, colour=PALE),
        "Grains": crumbs(5, "float3(190.0, (rand(2.0) - 1.0) * 6.0, 8.0)", "float3(420.0 + rand(380.0), (rand(2.0) - 1.0) * 70.0, 20.0 + rand(70.0))", CLOD, (3, 6), life=(0.2, 0.38), follows=True,
                         drag=1.8),
        # THE HALF STEP that goes with it.
        "Foot": dust(5, f"float3(46.0, 10.0, 0.0) + {OUT} * 8.0 + " + on_the_floor("8.0"), f"{OUT} * (50.0 + rand(60.0)) + float3(40.0, 0.0, 12.0)", (28, 50), 0.4, follows=True),
    },
    # IMPALER GOES OFF, 200 cm: where each stake breaks out the earth jumps up in a heap of its own, and stones fly outward as far as it strikes.
    "NS_War_Stakes": {
        "Kick": kick(210, 120, on_the_floor("36.0")),
        "Heaps": dust(40, f"{STAKE_WAY} * (104.0 + rand(26.0)) + {OUT} * rand(16.0) + " + on_the_floor("16.0"), f"{STAKE_WAY} * (30.0 + rand(60.0)) + float3(0.0, 0.0, (130.0 + rand(230.0)) * {STRONG})",
                      (60, 116), 0.8, life=(0.4, 0.75), drag=2.4, falls=-240, colour=PALE) | {"alpha": f"0.8 * {STRONG} * (1.0 - {{age}} * {{age}})"},
        "Clods": crumbs(45, f"{STAKE_WAY} * (102.0 + rand(28.0)) + {OUT} * rand(12.0) + " + on_the_floor("6.0"),
                        f"{STAKE_WAY} * (20.0 + rand(130.0)) + {OUT} * rand(80.0) + float3(0.0, 0.0, 170.0 + rand(330.0) * {STRONG})", CLOD, (7, 21)),
        "Stones": splinters(26, f"{OUT} * (70.0 + rand(80.0)) + " + on_the_floor("14.0"), f"{OUT} * (210.0 + rand(260.0)) + float3(0.0, 0.0, 120.0 + rand(230.0))", colour=CLOD),
        "Rolls": dust(18, f"{OUT} * (60.0 + rand(90.0)) + " + on_the_floor("18.0"), f"{OUT} * (260.0 + rand(200.0)) + float3(0.0, 0.0, 14.0 + rand(24.0))", (80, 140), 0.45, life=(0.4, 0.7), drag=3.6,
                      tall=(36, 66), tilt=14),
        # WHAT FALLS BACK as they sink again, 0.8 seconds after they came (`StakesSinkBackAfterSeconds`).
        "Settles": dust(15, f"{STAKE_WAY} * (98.0 + rand(30.0)) + " + on_the_floor("14.0"), f"{OUT} * (30.0 + rand(50.0)) + float3(0.0, 0.0, 16.0 + rand(30.0))", (50, 90), 0.4, after=0.8,
                        life=(0.4, 0.7), tilt=20),
    },
    # A MACHINE COMES UP THROUGH THE FLOOR, 100 cm: broken earth is pushed up and to the sides, and dust stands over it for a moment. More to one side (+X) than to the
    # other: the game turns each another way, so that no two of the five of Iron Fortress are the same.
    "NS_War_Upheaved": {
        "Kick": kick(150, 80, on_the_floor("24.0")),
        "Pushed": crumbs(30, f"{OUT} * (14.0 + rand(58.0)) + " + on_the_floor("5.0"), f"{OUT} * (50.0 + rand(130.0)) + float3(rand(150.0), 0.0, 120.0 + rand(230.0))", CLOD, (7, 22), follows=True),
        "Stones": splinters(9, f"{OUT} * (20.0 + rand(40.0)) + " + on_the_floor("8.0"), f"{OUT} * (90.0 + rand(120.0)) + float3(rand(170.0), 0.0, 150.0 + rand(190.0))", colour=CLOD, follows=True),
        "Dust": dust(20, f"{OUT} * (20.0 + rand(50.0)) + " + on_the_floor("16.0"), f"{OUT} * (120.0 + rand(170.0)) + float3(rand(120.0), 0.0, 40.0 + rand(90.0))", (60, 112), 0.7, life=(0.45, 0.85),
                     tall=(44, 80), tilt=24, follows=True, colour=PALE),
        "Trickles": crumbs(14, f"{OUT} * (30.0 + rand(56.0)) + " + on_the_floor("16.0 + rand(14.0)"), f"{OUT} * (20.0 + rand(40.0))", CLOD, (4, 10), after=0.24, life=(0.3, 0.5), follows=True),
    },
    # A PLANK SHIELD CLAPS UP, 40 cm: dust pressed out ahead of it (+X) and to both sides, low.
    "NS_War_Clap": {
        "Kick": kick(64, 34, on_the_floor("12.0")),
        "Dust": dust(9, "float3(6.0, (rand(2.0) - 1.0) * 22.0, 0.0) + " + on_the_floor("8.0"), "float3(70.0 + rand(110.0), (rand(2.0) - 1.0) * 90.0, 8.0 + rand(30.0))", (30, 58), 0.6, life=(0.3, 0.55),
                     tall=(20, 36), tilt=18, follows=True, colour=PALE),
        "Grit": crumbs(7, "float3(4.0, (rand(2.0) - 1.0) * 22.0, 0.0) + " + on_the_floor("4.0"), "float3(30.0 + rand(90.0), (rand(2.0) - 1.0) * 60.0, 60.0 + rand(110.0))", CLOD, (4, 9),
                       life=(0.25, 0.45), follows=True),
    },
    # CAVALRY CHARGE, as long as it runs: dust and grit from under the feet, low, that stays behind the runner.
    "NS_War_Gallop": {
        "Dust": {"material": "MI_FX_Dust", "rate": 74, "life": (0.4, 0.8), "wide": (50, 96), "tall": (28, 54), "at": f"{OUT} * rand(22.0) + " + on_the_floor("14.0"),
                 "speed": f"{OUT} * (30.0 + rand(60.0)) + float3(0.0, 0.0, 14.0 + rand(40.0))", "drag": 1.6, "tilt": 16, "colour": PALE, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}",
                 "behind": True},
        "Grit": {"material": "MI_FX_Chunk", "rate": 60, "life": (0.3, 0.55), "wide": (5, 12), "tall": (6, 15), "at": f"{OUT} * rand(18.0) + " + on_the_floor("5.0"),
                 "speed": f"{OUT} * (40.0 + rand(110.0)) + float3(0.0, 0.0, 90.0 + rand(150.0))", "falls": -900, "tilt": 180, "spin": 460, "colour": CLOD, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
    },
    # AND ITS LOAD'S HEELS, 800 cm along X: two furrows that end where it was heaved up, and the dust that hangs over them.
    "NS_War_Heel_Marks": {
        "Furrows": {"material": "MI_FX_Scorch", "burst": 120, "life": (1.3, 1.9), "wide": (18, 26), "tall": (18, 26), "at": f"float3(20.0 + {ALONG} * 760.0, {SIDE} * (12.0 + rand(3.0)), 1.0)", "floor": True,
                    "follows": True, "size": THICK, "tilt": 180, "colour": "float3(0.030, 0.024, 0.018)", "alpha": "0.85 * (1.0 - {age} * {age})", "grow": "1.0 - 0.15 * {age}", "behind": True},
        "Thrown": crumbs(26, f"float3(40.0 + rand(740.0), {SIDE} * 16.0, 0.0) + " + on_the_floor("4.0"), f"float3(rand(60.0), {SIDE} * (40.0 + rand(90.0)), 50.0 + rand(80.0))", CLOD, (4, 10),
                         life=(0.25, 0.45), follows=True, size=THICK),
        "Hangs": dust(26, f"float3(60.0 + rand(720.0), {SIDE} * 14.0, 0.0) + " + on_the_floor("14.0"), f"float3(40.0 + rand(60.0), {SIDE} * (12.0 + rand(30.0)), 12.0 + rand(22.0))", (44, 82), 0.5,
                      life=(0.45, 0.95), tall=(26, 46), tilt=14, follows=True, size=THICK),
    },
    # IT IS SLAMMED ONTO ITS BACK, once its body is down: dust is pressed out from under it, flat and to all sides, clods jump, and a little dark blood.
    "NS_War_Thrown_Down": {
        "Kick": kick(260, 80, on_the_floor("24.0")),
        "Pressed": dust(34, f"{OUT} * (30.0 + rand(34.0)) + " + on_the_floor("14.0"), f"{OUT} * (520.0 + rand(420.0)) + float3(0.0, 0.0, 10.0 + rand(40.0))", (80, 145), 0.8, life=(0.4, 0.75), drag=4.6,
                        tall=(40, 74), tilt=14, colour=PALE) | {"alpha": "(0.45 + 0.4 * rand(1.0)) * (1.0 - {age})"},
        "Clods": crumbs(30, f"{OUT} * (24.0 + rand(40.0)) + " + on_the_floor("6.0"), f"{OUT} * (80.0 + rand(240.0)) + float3(0.0, 0.0, 170.0 + rand(270.0))", CLOD, (7, 20)),
        "Stones": splinters(12, f"{OUT} * 30.0 + " + on_the_floor("8.0"), f"{OUT} * (180.0 + rand(250.0)) + float3(0.0, 0.0, 110.0 + rand(170.0))", colour=CLOD),
        "Drops": drops(8, f"{OUT} * 8.0 + " + on_the_floor("34.0"), f"{OUT} * (50.0 + rand(120.0)) + float3(0.0, 0.0, 90.0 + rand(120.0))"),
    },
}


def build() -> None:
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Spear raised {type(error).__name__}: {error}")
        sys.exit(1)
