"""Build what War's Spear leaves in the air and on the floor: eight effects of dust, clods, stones, a little dark blood and one streak of pale steel. In the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_war_spear.py     # again until its last line says nothing is left

It runs after `generate_war_effects.py`, whose materials and words it uses, and makes no picture, material or model of its own. It builds what has no file: to
build one anew, remove its `.uasset` and run it again.

THE SECOND ROUND, 2026-12-30. The first was run that morning and not accepted by the project owner: what it threw up was "thin, small and as dark as the floor
joints". So everything here is larger, paler or browner than it was: the measure is one picture of 1280 by 720 from the game's camera, halved, in which a
stranger names the thing, on a floor whose brightness is 72 of 255.

NOTHING HERE GLOWS, and none of it lays a floor or draws a ring (`docs/Skill_Looks.md`, "War"). The machines, the stakes, the shields and the bolts are models
(`CataclysmMinionBodiesWar.cpp`, `CataclysmWarSpearLooks.cpp`), and the floor that breaks is the floor itself (`CataclysmWarGround.cpp`). ONE STREAK OF STEEL: at
the basic attack's strike, along the last 1.4 m of the spear, for a tenth of a second.

HOW LARGE EACH IS: `_Jab` runs along its own X for 300 cm and `_Bolt_Wake` for 1000; `_Stakes`, `_Upheaved` and `_Clap` reach 200, 100 and 40 cm from their middle;
`_Gallop`, `_Thrown_Down` and `_Spear_Bleeds` are made for a body 180 cm high. `CataclysmSkillVisualsWarSpear.cpp` holds these sizes. THE GAME DRAWS ONE LARGER OR
SMALLER BY ITS SCALE, places, speeds and sizes alike; what has to stay where a model stands or as high as it was made is divided by that scale here.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_greatsword as greatsword  # noqa: E402

ALONG, BESIDE, EASE, NUMBER, OUT, S, THICK = effects.ALONG, effects.BESIDE, effects.EASE, effects.NUMBER, effects.OUT, effects.S, effects.THICK
on_the_floor = effects.on_the_floor
FADES, IRON, STEEL = war.FADES, war.IRON, war.STEEL
crumbs, drops, dust = war.crumbs, war.drops, war.dust
BROWN, PALE, kick, splinters = greatsword.BROWN, greatsword.PALE, greatsword.kick, greatsword.splinters

#: A CLOD THAT IS SEEN AS BROWN EARTH. A clod's picture never reaches its own colour (`MI_FX_Chunk`), so it is told a lighter one, and by which figures decides what
#: is seen: three times all three alike were "orange leaves" in the films of 2026-12-26, and the Greatsword's (1.8, 2.7, 4.8) were blue-grey crumbs in this
#: weapon's films of 2026-12-30. Between the two. A JUDGEMENT until a film shows it.
CLOD = f"({BROWN} * float3(2.2, 2.8, 3.8))"
#: DARK BLOOD THAT IS SEEN ON A FLOOR OF 72: the shared one is nearly black there.
RED = f"({war.BLOOD} * 2.4)"

#: WHERE IMPALER'S FIVE STAKES COME OUT ROUND WHOEVER STEPPED ON IT: about a fifth of a turn apart and 34 to 46 cm from that enemy
#: (`StakesStand` in `CataclysmMinionBodiesWar.cpp`), each heap of a strength of its own, so that five are seen and no ring. NOT FARTHER OUT WHERE THE BLOW REACHES
#: FARTHER: the stakes stand where they stand, so the place is divided by the scale.
STAKE = f"floor(fmod({NUMBER}, 5.0))"
LOT = f"frac(sin({STAKE} * 78.233 + 1.7) * 437.58)"
STAKE_WAY = f"float3(cos(0.14 + {STAKE} * 1.26), sin(0.14 + {STAKE} * 1.26), 0.0)"
AT_A_STAKE = f"{STAKE_WAY} * ((34.0 + 12.0 * {LOT} + rand(8.0)) / {S})"
STRONG = f"(0.55 + 0.45 * {LOT})"
#: AS HIGH AS IT WAS MADE under a small machine too, or nearly: what rises is faster by this where the game draws the effect smaller.
RISES = BESIDE
#: WHEN A BOLT PASSES A PLACE ON ITS WAY: it flies 4,000 cm a second (`game/Data/MinionTypes.csv`, Ballista), and the way is 1,000 cm long at scale one.
BOLT_PASSES = f"({ALONG} * {S} * 0.25)"

SYSTEMS = {
    # THE BASIC ATTACK, 300 cm along X, which is as far as the spear reaches. AT THE STRIKE a pale streak of steel lies along its last 1.4 m for a tenth of a second,
    # THEN a jet of dust leaves from the POINT, beside the shaft, about a metre long, and stops as hard as the arm does. The streak is 1.4 m however far the spear
    # reaches, and ends at the point.
    "NS_War_Jab": {
        "Streak": {"material": STEEL, "burst": 1, "life": (0.1, 0.1), "wide": (9, 9), "tall": (140, 140), "at": f"float3(300.0 - 70.0 / {S}, 0.0, 14.0)", "speed": "float3(5, 0, 0)", "follows": True,
                   "along": True, "size": f"float2({THICK}, 1.0)", "colour": f"{IRON} * 1.5", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Sheen": {"material": STEEL, "burst": 2, "life": (0.1, 0.12), "wide": (20, 28), "tall": (120, 140), "at": f"float3(300.0 - 72.0 / {S}, (rand(2.0) - 1.0) * 3.0, 12.0 + rand(4.0))",
                  "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, 1.0)", "colour": f"{IRON} * 0.6", "alpha": "0.7 * (1.0 - {age})",
                  "grow": "1.0 - 0.2 * {age}", "behind": True},
        "Jet": dust(16, f"float3(300.0 - (4.0 + rand(34.0)) / {S}, (rand(2.0) - 1.0) * 7.0, 12.0 + (rand(2.0) - 1.0) * 6.0)", "float3(420.0 + rand(380.0), (rand(2.0) - 1.0) * 30.0, (rand(2.0) - 1.0) * 24.0)",
                    (30, 54), 0.85, after=0.07, life=(0.2, 0.4), drag=7.0, tall=(18, 32), tilt=10, follows=True, colour=PALE),
        "Grains": crumbs(7, "float3(292.0, (rand(2.0) - 1.0) * 6.0, 12.0)", "float3(360.0 + rand(380.0), (rand(2.0) - 1.0) * 80.0, 20.0 + rand(80.0))", CLOD, (4, 8), after=0.07,
                         life=(0.22, 0.4), follows=True, drag=1.8),
        # THE HALF STEP that goes with it.
        "Foot": dust(6, f"float3(46.0, 10.0, 0.0) + {OUT} * 8.0 + " + on_the_floor("8.0"), f"{OUT} * (50.0 + rand(60.0)) + float3(40.0, 0.0, 12.0)", (34, 58), 0.5, follows=True, colour=PALE),
    },
    # WHERE THE POINT GOES INTO FLESH, on a body 180 cm high, +X away from whoever thrusts: a little dark blood, most of it back along the shaft. For the basic attack,
    # for the stakes of the Impaler, and for the moment in which a Cavalry Charge catches its load. IT STAYS WHERE IT WAS SHED when the body is carried on.
    "NS_War_Spear_Bleeds": {
        "Spray": dust(4, "float3(-16.0, 0.0, 12.0)", "float3(-(70.0 + rand(110.0)), (rand(2.0) - 1.0) * 50.0, 20.0 + rand(50.0))", (26, 44), 0.6, life=(0.08, 0.12), drag=5.0,
                      colour=RED),
        "Spurt": drops(11, "float3(-18.0, (rand(2.0) - 1.0) * 5.0, 12.0)", "float3(-(120.0 + rand(230.0)), (rand(2.0) - 1.0) * 110.0, 50.0 + rand(150.0))", wide=(5, 11), tall=(14, 30),
                       colour=RED),
        "Through": drops(4, "float3(16.0, 0.0, 14.0)", "float3(90.0 + rand(160.0), (rand(2.0) - 1.0) * 70.0, 30.0 + rand(90.0))", wide=(4, 9), colour=RED),
    },
    # IMPALER GOES OFF, 200 cm, ROUND THE ENEMY THAT STEPPED ON IT: where each of the five stakes breaks out, brown clods and dust are thrown 1.2 to 1.8 m high, and
    # stones fly outward. Its middle is that enemy.
    "NS_War_Stakes": {
        "Kick": kick(150, 110, on_the_floor("40.0")),
        "Clods": crumbs(55, f"{AT_A_STAKE} + {OUT} * rand(9.0) + " + on_the_floor("8.0"),
                        f"{STAKE_WAY} * (30.0 + rand(110.0)) + {OUT} * rand(70.0) + float3(0.0, 0.0, 490.0 + rand(110.0))", CLOD, (9, 24), life=(0.55, 0.9)),
        "Heaps": dust(44, f"{AT_A_STAKE} + {OUT} * rand(12.0) + " + on_the_floor("20.0"), f"{STAKE_WAY} * (20.0 + rand(60.0)) + float3(0.0, 0.0, (380.0 + rand(160.0)) * {STRONG})",
                      (70, 130), 0.85, life=(0.5, 0.9), drag=2.4, falls=-240, colour=PALE) | {"alpha": f"0.85 * {STRONG} * (1.0 - {{age}} * {{age}})"},
        "Stones": splinters(18, f"{OUT} * ((30.0 + rand(50.0)) / {S}) + " + on_the_floor("14.0"), f"{OUT} * (160.0 + rand(220.0)) + float3(0.0, 0.0, 150.0 + rand(250.0))", colour=CLOD),
        "Rolls": dust(12, f"{OUT} * ((40.0 + rand(50.0)) / {S}) + " + on_the_floor("18.0"), f"{OUT} * (180.0 + rand(160.0)) + float3(0.0, 0.0, 14.0 + rand(24.0))", (70, 120), 0.45,
                      life=(0.4, 0.7), drag=3.6, tall=(36, 66), tilt=14, colour=PALE),
        # WHAT FALLS BACK as they sink again, 0.8 seconds after they came (`StakesSinkBackAfterSeconds`).
        "Settles": dust(14, f"{AT_A_STAKE} + " + on_the_floor("14.0"), f"{OUT} * (30.0 + rand(50.0)) + float3(0.0, 0.0, 16.0 + rand(30.0))", (50, 90), 0.5, after=0.8, life=(0.4, 0.7),
                        tilt=20, colour=PALE),
    },
    # THE FLOOR HEAVES WHERE A MACHINE COMES UP, 100 cm: dust stands 2 m high over it for 0.8 seconds, and broken earth is pushed up and to the sides. More to one
    # side (+X) than to the other: the game turns each another way, so that no two of the five of Iron Fortress are the same.
    "NS_War_Upheaved": {
        "Kick": kick(190, 110, on_the_floor("30.0")),
        "Stands": dust(34, f"{OUT} * (10.0 + rand(60.0)) + " + on_the_floor("20.0"), f"{OUT} * (30.0 + rand(70.0)) + float3(rand(90.0), 0.0, (520.0 + rand(260.0)) * {RISES})", (80, 150),
                       0.85, life=(0.7, 0.95), drag=3.0, tall=(70, 120), tilt=20, colour=PALE),
        "Pushed": crumbs(36, f"{OUT} * (14.0 + rand(58.0)) + " + on_the_floor("5.0"), f"{OUT} * (50.0 + rand(130.0)) + float3(rand(150.0), 0.0, (220.0 + rand(280.0)) * {RISES})", CLOD,
                         (8, 24)),
        "Stones": splinters(12, f"{OUT} * (20.0 + rand(40.0)) + " + on_the_floor("8.0"), f"{OUT} * (90.0 + rand(120.0)) + float3(rand(170.0), 0.0, (160.0 + rand(200.0)) * {RISES})",
                            colour=CLOD),
        "Rolls": dust(14, f"{OUT} * (30.0 + rand(50.0)) + " + on_the_floor("16.0"), f"{OUT} * (160.0 + rand(170.0)) + float3(rand(120.0), 0.0, 20.0 + rand(40.0))", (70, 120), 0.6,
                      life=(0.45, 0.85), tall=(44, 80), tilt=24, colour=PALE),
        "Trickles": crumbs(14, f"{OUT} * (30.0 + rand(56.0)) + " + on_the_floor("16.0 + rand(14.0)"), f"{OUT} * (20.0 + rand(40.0))", CLOD, (5, 11), after=0.3, life=(0.3, 0.5)),
    },
    # A PLANK SHIELD CLAPS UP, 40 cm: dust is pressed out ahead of it (+X) and to both sides and rolls up to the knee.
    "NS_War_Clap": {
        "Kick": kick(96, 54, on_the_floor("16.0")),
        "Dust": dust(14, "float3(6.0, (rand(2.0) - 1.0) * 26.0, 0.0) + " + on_the_floor("10.0"), "float3(90.0 + rand(150.0), (rand(2.0) - 1.0) * 120.0, 60.0 + rand(90.0))", (44, 80), 0.75,
                     life=(0.35, 0.65), tall=(30, 54), tilt=18, colour=PALE),
        "Grit": crumbs(9, "float3(4.0, (rand(2.0) - 1.0) * 26.0, 0.0) + " + on_the_floor("4.0"), "float3(30.0 + rand(110.0), (rand(2.0) - 1.0) * 70.0, 80.0 + rand(140.0))", CLOD, (5, 11),
                       life=(0.25, 0.45)),
    },
    # CAVALRY CHARGE, as long as it runs: dust from under the feet, 0.6 to 1 m high, that stays behind the runner, and grit.
    "NS_War_Gallop": {
        "Dust": {"material": "MI_FX_Dust", "rate": 90, "life": (0.45, 0.85), "wide": (64, 116), "tall": (60, 100), "at": f"{OUT} * rand(24.0) + " + on_the_floor("24.0"),
                 "speed": f"{OUT} * (30.0 + rand(60.0)) + float3(0.0, 0.0, 90.0 + rand(80.0))", "drag": 1.6, "tilt": 16, "colour": PALE, "alpha": "0.7 * (1.0 - {age})",
                 "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        "Grit": {"material": "MI_FX_Chunk", "rate": 70, "life": (0.3, 0.55), "wide": (6, 13), "tall": (7, 16), "at": f"{OUT} * rand(18.0) + " + on_the_floor("5.0"),
                 "speed": f"{OUT} * (40.0 + rand(110.0)) + float3(0.0, 0.0, 110.0 + rand(170.0))", "falls": -900, "tilt": 180, "spin": 460, "colour": CLOD, "alpha": FADES,
                 "grow": "1.0 - 0.2 * {age}"},
    },
    # ITS LOAD IS SLAMMED ONTO ITS BACK, once the body is down: dust shoots out from under it to the sides, flat, clods and stones jump, and a little dark blood.
    "NS_War_Thrown_Down": {
        "Kick": kick(300, 100, on_the_floor("28.0")),
        "Pressed": dust(42, f"{OUT} * (30.0 + rand(34.0)) + " + on_the_floor("16.0"), f"{OUT} * (600.0 + rand(480.0)) + float3(0.0, 0.0, 10.0 + rand(50.0))", (90, 160), 0.85,
                        life=(0.45, 0.8), drag=4.6, tall=(46, 84), tilt=14, colour=PALE) | {"alpha": "(0.5 + 0.4 * rand(1.0)) * (1.0 - {age})"},
        "Clods": crumbs(34, f"{OUT} * (24.0 + rand(40.0)) + " + on_the_floor("6.0"), f"{OUT} * (80.0 + rand(240.0)) + float3(0.0, 0.0, 200.0 + rand(300.0))", CLOD, (8, 22)),
        "Stones": splinters(14, f"{OUT} * 30.0 + " + on_the_floor("8.0"), f"{OUT} * (180.0 + rand(250.0)) + float3(0.0, 0.0, 110.0 + rand(170.0))", colour=CLOD),
        "Drops": drops(12, f"{OUT} * 8.0 + " + on_the_floor("34.0"), f"{OUT} * (50.0 + rand(140.0)) + float3(0.0, 0.0, 90.0 + rand(130.0))", wide=(5, 11), tall=(13, 28), colour=RED),
    },
    # A BALLISTA'S BOLT FLIES, 1000 cm along X from the bow to what it is shot at: a line of dust is torn up from the floor under its way, no faster than the bolt
    # passes, and hangs there for less than a second. The bolt itself is a model (`FCataclysmMinionBody::ShotFliesAs`).
    "NS_War_Bolt_Wake": {
        "Torn": {"material": "MI_FX_Dust", "burst": 36, "life": (0.8, 1.1), "wide": (46, 84), "tall": (30, 54),
                 "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 14.0 * {BESIDE}, 0.0) + " + on_the_floor("12.0"),
                 "speed": "float3(30.0 + rand(50.0), (rand(2.0) - 1.0) * 26.0, 10.0 + rand(24.0))", "drag": 1.2, "tilt": 16, "follows": True, "size": THICK, "colour": PALE,
                 "alpha": f"(Particles.Age < {BOLT_PASSES} ? 0.0 : 0.65 * (1.0 - {{age}}))", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
        "Grit": {"material": "MI_FX_Chunk", "burst": 22, "life": (0.6, 0.9), "wide": (4, 9), "tall": (5, 11),
                 "at": f"float3({ALONG} * 1000.0, (rand(2.0) - 1.0) * 10.0 * {BESIDE}, 0.0) + " + on_the_floor("4.0"), "speed": "float3(20.0 + rand(40.0), (rand(2.0) - 1.0) * 20.0, 0.0)",
                 "drag": 2.0, "tilt": 180, "follows": True, "size": THICK, "colour": CLOD, "alpha": f"(Particles.Age < {BOLT_PASSES} ? 0.0 : 1.0 - {{age}} * {{age}})",
                 "grow": "1.0 - 0.2 * {age}"},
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
