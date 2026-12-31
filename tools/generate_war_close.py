"""Build the ten effects that War's Axe and Fist throw up, and bring in the models of what they wear and throw.

    copy the .fbx files of `tools/models/war_close_gear.py` to game/Saved/Models/WarSigns
    python tools/run_editor_python.py --allow-rendering tools/generate_war_close.py     # again until its last line says nothing is left

NOT RUN YET (2026-12-24). It runs inside the editor, after `generate_war_effects.py`, whose sprite materials it uses, and builds an effect when it has no
file, as `generate_skill_effects.py` says, a few in each start. The seven models and their six materials are made as those of the signs are
(`generate_war_signs.py`), by one editor and all together; with CATACLYSM_WAR_CLOSE_ANEW set they are made again. `war_close_moves.py` has the words that move them.

NOTHING HERE GLOWS (`docs/Skill_Looks.md`, "War"). THE AXE'S ARC STANDS UPRIGHT AND IS AS WIDE AS ONE ENEMY; the Fist has none: what it does is seen BEHIND the
enemy and at its feet. Neither breaks the floor's stone: that is the Warhammer's.

HOW LARGE EACH IS: `_Chop`, `_Splits` and `_Lash` run along their own X, 180, 250 and 400 cm. `_Gore` reaches 500 cm from its middle. The rest are made for a body
180 cm high; `_Furrow` and `_Slides` play until the game stops them, `_Stamps` once for each step. `CataclysmSkillVisualsWarClose.cpp` holds these sizes.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_heavy as heavy  # noqa: E402
import generate_war_signs as signs  # noqa: E402
import war_close_moves as moves  # noqa: E402

ALONG, EASE, FULL, NUMBER, OUT, S, SIDE, THICK = (effects.ALONG, effects.EASE, effects.FULL, effects.NUMBER, effects.OUT, effects.S, effects.SIDE, effects.THICK)
on_the_floor = effects.on_the_floor
CHIP, DULL, DUST, EARTH, FADES, IRON, SPARK, STEEL, STONE = war.CHIP, war.DULL, war.DUST, war.EARTH, war.FADES, war.IRON, war.SPARK, war.STEEL, war.STONE
crumbs, drops, dust, glint, sparks = war.crumbs, war.drops, war.dust, war.glint, war.sparks
PALE, kick = heavy.PALE, heavy.kick
OLD_BLOOD = war.OLD_BLOOD

AHEAD, RIGHT = war.AHEAD, war.RIGHT
#: One of three clumps, by the particle's own number: to the left, nearly straight on, and wide to the right. Unevenly apart on purpose.
CLUMP = f"(frac({NUMBER} * 0.333334) < 0.3 ? -0.52 : frac({NUMBER} * 0.333334) < 0.6 ? 0.08 : 0.66)"
#: WHERE HAYMAKER'S FIST MEETS THE BODY, in the effect's own space: X is the way the blow goes, Z up.
CONTACT = "float3(-24.0, 0.0, 34.0)"
#: THE BRIGHT MOMENT (the coordinating session, 2026-12-31): 1.2 to 1.6 m across at the effect's scale of 1.4, five to nine rays of very different
#: length, some 25 cm and two of about a metre along the blow, torn, full for 0.05 s and gone at 0.12 s, hot white-gold, DRAWN IN FRONT OF THE DUST.
#: Each ray is one thin streak that begins at the point of contact and stays rooted there (its speed only says which way it lies): its middle
#: stands half its own length out along its own way, so the way and the length are the particle's own numbers and no dice (`rand` answers another
#: number at each reading). Lengths here are before the scale. In a drawing of 2026-12-31 rays a fifth as wide as long read as petals, and rays
#: that flew outward as a flower coming apart.
RAY_WAY = f"float3(0.7 * cos({effects.ROUND}), sin({effects.ROUND}), 0.6 * cos({effects.ROUND}))"
#: The five torn rays: 18 to 58 cm (25 to 81 cm in the game), no two alike.
RAY_LONG = f"(18.0 + 40.0 * frac({NUMBER} * 0.381966))"
#: The two along the blow: one a little to its left and one to its right, both rising a little; 58 to 74 cm (0.81 to 1.04 m in the game).
LANCE_WAY = f"float3(0.95, frac({NUMBER} * 0.5) < 0.25 ? -0.27 : 0.21, 0.16)"
LANCE_LONG = f"(58.0 + 16.0 * frac({NUMBER} * 0.618034))"
#: FULL FOR 0.05 s OF ITS 0.12 s, then gone evenly.
MOMENT = "saturate((1.0 - {age}) / 0.58)"
#: THE SPARKS OF THE IRON ON THE KNUCKLES (the same day): out of the point of contact at 3 to 14 m/s in the game (`SPARK_SLOW` to `SPARK_FAST` before
#: the scale), so that at any moment some are near and some far; two of three within 60 degrees of the blow's way and the third anywhere; slowed by
#: the air (`SPARK_DRAG`), falling, 0.15 to 0.5 s, 8 to 60 cm long, the fast ones the long ones. A SPARK'S SPEED IS ITS OWN NUMBER times `SPARK_STEP`,
#: which is chosen so that sparks whose ways lie beside each other (their numbers differ by 1, 2, 3, 5, 8, 13, 21 or 34, the ways being a golden angle
#: apart) are never equally fast: an even ring of equal lines is a clock face.
SPARK_SLOW, SPARK_FAST, SPARK_DRAG, SPARK_STEP, SPARK_COUNT = 214.0, 1000.0, 3.0, 0.2726, 26
SPARK_SHARE = f"pow(frac({NUMBER} * {SPARK_STEP}), 1.5)"
#: How far from the blow's way a spark goes, in radians: within 60 degrees for two of three, anywhere for the third.
SPARK_OFF = f"(frac({NUMBER} * 0.333334) < 0.6 ? 1.047 * sqrt(frac({NUMBER} * 0.7548777)) : 3.14159 * frac({NUMBER} * 0.7548777))"
SPARK_WAY = f"float3(cos({SPARK_OFF}), sin({SPARK_OFF}) * cos({effects.ROUND}), sin({SPARK_OFF}) * sin({effects.ROUND}) * 0.8 + 0.2)"
#: THE HEELS OF A BODY THAT SLIDES BACKWARD, away along +X: one to each side.
HEEL = f"float3(4.0, {SIDE} * 13.0, 0.0) + "


def upright(ahead: float, high: float, reach: float, first: float, last: float, run: float, fades: float, wide: float, colour: str, count: int, **more) -> dict:
    """What an axe leaves that goes over and down before the one who swings it: an arc that STANDS along X. `first` and `last` in turns of a circle's
    radians above the level, from a middle `ahead` and `high` cm from the effect's own; it is seen from above as one narrow line."""
    share = effects.swept(count, 0.5)[0]
    turn = f"lerp({first:.3f}, {last:.3f}, {share})"
    long = abs(first - last) * reach / count * 5.0
    return {"material": STEEL, "burst": count, "life": (run + fades, run + fades), "wide": (wide, wide), "tall": (long, long),
            "at": f"float3({ahead:.1f} + cos({turn}) * {reach:.1f}, 0.0, {high:.1f} + sin({turn}) * {reach:.1f})",
            "speed": f"float3(sin({turn}), 0.0, -cos({turn})) * 5.0", "follows": True, "along": True,
            "size": f"float2({THICK} * (0.25 + 0.75 * sqrt(sin({share} * 2.9 + 0.12))), {S})", "colour": colour,
            "alpha": f"(Particles.Age < {share} * {run} ? 0.0 : 1.0) * saturate(1.0 - (Particles.Age - {share} * {run}) / {fades}) * (1.0 - 0.1 * {{age}})",
            "grow": "1.0 - 0.15 * {age}"} | more


SYSTEMS = {
    # ------------------------------------------------------------------------------------------------ THE AXE
    # THE BASIC ATTACK, 180 cm along X, and Cleaving Blow, larger: a short, thick, dull arc that stands. Its spark is the enemy's (`NS_War_Nick`).
    "NS_War_Chop": {
        "Edge": upright(12, 34, 132, 1.15, -0.45, 0.05, 0.09, 15, f"{IRON} * 1.15", 20),
        "Body": upright(12, 34, 114, 1.10, -0.40, 0.05, 0.12, 46, DULL, 18, behind=True),
        "Shed": crumbs(7, "float3(128.0, 0.0, -18.0)", "float3(60.0 + rand(150.0), (rand(2.0) - 1.0) * 120.0, 30.0 + rand(90.0))", CHIP, (4, 8), follows=True, after=0.04),
    },
    # SKULL SPLITTER, 250 cm: from behind the heels over the head and down to the floor, and dust where it ends.
    "NS_War_Splits": {
        "Edge": upright(20, 22, 168, 2.75, -0.42, 0.10, 0.11, 17, f"{IRON} * 1.25", 40),
        "Body": upright(20, 22, 142, 2.70, -0.36, 0.10, 0.15, 62, DULL, 34, behind=True),
        "Kick": kick(130, 100, "float3(176.0, 0.0, 0.0) + " + on_the_floor("34.0"), follows=True, after=0.08),
        "Ends": dust(16, "float3(174.0, 0.0, 0.0) + " + on_the_floor("14.0"), f"float3(40.0 + rand(120.0), {SIDE} * (150.0 + rand(200.0)), 16.0 + rand(60.0))", (55, 95), 0.72,
                     after=0.08, follows=True, colour=PALE),
        "Crumbs": crumbs(14, "float3(174.0, 0.0, 0.0) + " + on_the_floor("6.0"), f"float3(30.0 + rand(130.0), {SIDE} * (60.0 + rand(170.0)), 110.0 + rand(190.0))", wide=(5, 12), after=0.08,
                         follows=True),
    },
    # AND ONE IT KILLS BURSTS, 500 cm: dark blood and scraps of armor, low and flat, as far as they cut. All of it is gone within two seconds.
    "NS_War_Gore": {
        "Glint": glint("float3(0, 0, 25)", 130.0),
        "Mist": {"material": "MI_FX_Dust", "burst": 9, "life": (0.22, 0.4), "wide": (70, 130), "tall": (60, 110), "at": f"{OUT} * 18.0 + float3(0.0, 0.0, 14.0 + rand(26.0))",
                 "speed": f"{OUT} * (190.0 + rand(240.0))", "drag": 3.4, "tilt": 180, "colour": f"{war.BLOOD} * 1.2", "alpha": "0.7 * (1.0 - {age})", "grow": f"0.45 + 0.8 * {EASE}", "behind": True},
        "Flies": drops(64, f"{OUT} * 20.0 + float3(0.0, 0.0, 10.0 + rand(40.0))", f"{OUT} * (420.0 + rand(760.0)) + float3(0.0, 0.0, 60.0 + rand(210.0))", wide=(6, 13), tall=(26, 64),
                       life=(0.4, 0.7), falls=-620),
        "Scraps": crumbs(34, f"{OUT} * 22.0 + float3(0.0, 0.0, 12.0 + rand(40.0))", f"{OUT} * (520.0 + rand(560.0)) + float3(0.0, 0.0, 90.0 + rand(200.0))", CHIP, (6, 16), life=(0.45, 0.75),
                         falls=-640, spin=1000),
        "Sparks": sparks(14, f"{OUT} * 20.0 + float3(0.0, 0.0, 25.0)", f"{OUT} * (380.0 + rand(460.0)) + float3(0.0, 0.0, 30.0 + rand(160.0))"),
        "Lies": {"material": war.DROP, "burst": 26, "after": 0.4, "life": (0.9, 1.4), "wide": (12, 30), "tall": (9, 20), "at": f"{OUT} * (60.0 + rand(410.0)) + float3(0.0, 0.0, 1.0)", "floor": True,
                 "tilt": 180, "colour": war.BLOOD, "alpha": FADES, "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    # HEADLONG CHARGE, for as long as it runs: gravel from ONE SIDE ONLY, the right, where the axe drags. `User.Strength` is the share of the way: ankle-high at
    # first, shoulder-high at its end.
    "NS_War_Furrow": {
        "Bites": {"material": "MI_FX_Dust", "rate": 24, "life": (0.08, 0.12), "wide": (30, 52), "tall": (20, 36), "at": "float3(-34.0, 52.0, 0.0) + " + on_the_floor("10.0"), "follows": True,
                  "colour": f"{PALE} * 1.15", "alpha": "0.8 * (1.0 - {age})", "grow": f"(0.7 + 0.6 * {FULL}) * (0.7 + 0.5 * {{age}})"},
        "Gravel": {"material": "MI_FX_Chunk", "rate": 120, "life": (0.45, 0.8), "wide": (5, 13), "tall": (6, 16), "at": f"{RIGHT} * (50.0 + rand(10.0)) - {AHEAD} * 36.0 + " + on_the_floor("5.0"),
                   "speed": f"float3(rand(170.0), 90.0 + rand(150.0), (110.0 + 330.0 * {FULL}) * (0.55 + rand(0.5)))", "falls": -980, "drag": 0.2, "tilt": 180, "spin": 520, "colour": EARTH,
                   "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
        "Trails": {"material": "MI_FX_Dust", "rate": 46, "life": (0.5, 0.9), "wide": (45, 85), "tall": (34, 62), "at": f"{RIGHT} * 58.0 - {AHEAD} * 46.0 + " + on_the_floor("16.0"),
                   "speed": f"float3(rand(80.0), 50.0 + rand(60.0), (20.0 + 110.0 * {FULL}) * rand(1.0))", "drag": 1.7, "tilt": 180, "colour": DUST, "alpha": "0.6 * (1.0 - {age})",
                   "grow": f"(0.6 + 0.5 * {FULL}) * (0.5 + 0.7 * {EASE})", "behind": True},
        "Scrapes": {"material": "MI_FX_Ember", "rate": 20, "life": (0.1, 0.22), "wide": (3, 5), "tall": (16, 30), "at": "float3(-32.0, 52.0, 0.0) + " + on_the_floor("3.0"), "follows": True, "along": True,
                    "speed": "float3(-190.0 - rand(160.0), 30.0 + rand(90.0), 30.0 + rand(90.0))", "falls": -700, "colour": f"{SPARK} * (2.5 + rand(4.0))", "alpha": "1.0 - {age} * {age}",
                    "grow": "1.0 - 0.6 * {age}"},
    },
    # THROWN AXE turns off a body, or two bodies in armor crash together: one hard white burst, across the way it came.
    "NS_War_Rings": {
        "Glint": glint("float3(0, 0, 20)", 150.0, colour="float3(1.0, 0.95, 0.86) * 4.0"),
        "Fan": sparks(30, "float3(0.0, 0.0, 20.0)", f"{OUT} * (260.0 + rand(420.0)) + float3(0.0, 0.0, (rand(2.0) - 0.7) * 260.0)", colour="float3(1.0, 0.93, 0.80) * (4.0 + rand(6.0))",
                      life=(0.12, 0.28), drag=2.6),
        "Chips": crumbs(9, "float3(0.0, 0.0, 20.0)", f"{OUT} * (90.0 + rand(200.0)) + float3(0.0, 0.0, 60.0 + rand(150.0))", CHIP, (4, 9), spin=900),
    },
    # ------------------------------------------------------------------------------------------------ THE FIST
    # EVERY PUNCH, on the enemy: the blow goes IN at the front, small, and the dust of its clothes and armor comes OUT behind it, away along +X.
    "NS_War_Punch": {
        "Lands": kick(58, 50, "float3(-24.0, 0.0, 34.0)", follows=True),
        "Beaten": dust(20, "float3(18.0, (rand(2.0) - 1.0) * 20.0, 16.0 + rand(42.0))", "float3(520.0 + rand(330.0), (rand(2.0) - 1.0) * 110.0, (rand(2.0) - 0.8) * 90.0)", (45, 80), 0.8,
                       follows=True, drag=4.4, life=(0.32, 0.6), colour=PALE),
        "Hangs": dust(9, "float3(22.0, (rand(2.0) - 1.0) * 24.0, 10.0 + rand(48.0))", "float3(160.0 + rand(130.0), (rand(2.0) - 1.0) * 60.0, 10.0 + rand(30.0))", (70, 115), 0.4, follows=True, drag=2.6,
                      life=(0.5, 0.9)),
        "Grit": crumbs(8, "float3(20.0, 0.0, 30.0)", "float3(170.0 + rand(230.0), (rand(2.0) - 1.0) * 130.0, 20.0 + rand(110.0))", wide=(4, 9), follows=True),
    },
    # HAYMAKER, on the enemy where it stood, X the way the blow went: FORCE, AND NO MAGIC LIGHT. THE CONTACT IS THE BRIGHTEST MOMENT OF THE BLOW and is
    # drawn in front of the dust (the coordinating session, 2026-12-31, after a flash that was there for one picture and 60 cm wide, and sparks that
    # were an even ring of 26 lines): seven rays out of one point, five torn ones of 25 to 81 cm and two of about a metre along the blow, a small hot
    # middle and a light on the floor, all full for 0.05 s and gone at 0.12 s; sparks of the iron on the knuckles, fast and slow at once, most of them
    # the way the blow went; a low wave of dust that is 2 m out before the burst has opened. Then matter: the floor's dust bursts out from under the enemy (a simulated burst, level, 4 m wide, a shin's height above the floor so that it hides the
    # feet of whoever stands in it) and puffs rise out of it for half a second; dust is beaten out of the body; stones of 3 to 30 cm leave the floor in three
    # unlike clumps; old blood is thrown the way the blow went. WHAT STAYS is the floor itself, dented under the enemy: broken slabs, drawn by
    # `CataclysmWarGround.cpp` and not here (a drawn black crack with a white line in it was sent back as a cartoon). NOTHING FOLLOWS THE ENEMY: it slides
    # away, and what the blow raised stays behind. ONE BURST ONLY, turned any way: two of the same picture within 3 m would be seen as the same.
    "NS_War_Haymaker": {
        "Flash": {"material": "MI_FX_Ember", "burst": 5, "life": (0.12, 0.12), "wide": (5, 9), "tall": (1, 1), "size": f"float2({S}, {S} * {RAY_LONG})",
                  "at": f"{CONTACT} + {RAY_WAY} * (3.0 + 0.5 * {RAY_LONG})", "speed": f"{RAY_WAY} * 40.0", "follows": True, "along": True, "front": True,
                  "colour": f"float3(1.0, 0.86, 0.55) * (12.0 + 8.0 * frac({NUMBER} * 0.7548777))", "alpha": MOMENT, "grow": "1.0 - 0.3 * {age}"},
        "Lance": {"material": "MI_FX_Ember", "burst": 2, "life": (0.12, 0.12), "wide": (7, 9), "tall": (1, 1), "size": f"float2({S}, {S} * {LANCE_LONG})",
                  "at": f"{CONTACT} + {LANCE_WAY} * (3.0 + 0.5 * {LANCE_LONG})", "speed": f"{LANCE_WAY} * 40.0", "follows": True, "along": True, "front": True,
                  "colour": "float3(1.0, 0.90, 0.62) * 18.0", "alpha": MOMENT, "grow": "1.0 - 0.25 * {age}"},
        "Glint": glint(CONTACT, 54.0, colour="float3(1.0, 0.94, 0.80) * 8.0") | {"life": (0.12, 0.12), "alpha": MOMENT, "follows": True, "front": True},
        "Lit": {"light": 240.0, "burst": 1, "life": (0.12, 0.12), "wide": (1, 1), "tall": (1, 1), "at": CONTACT, "follows": True,
                "colour": "float3(1.0, 0.82, 0.55) * 9.0", "alpha": MOMENT, "grow": "1.0"},
        "Sparks": sparks(SPARK_COUNT, CONTACT, f"{SPARK_WAY} * ({SPARK_SLOW} + {SPARK_FAST - SPARK_SLOW} * {SPARK_SHARE})", life=(0.15, 0.5), drag=SPARK_DRAG, wide=(3, 6),
                         tall=(43, 43), size=f"float2({S}, {S} * (0.14 + 0.86 * {SPARK_SHARE}))", front=True),
        # THE LOW DUST THAT IS PRESSED OUT FIRST is one small wave (`effects.wave`), twice as quick as it was simulated: 16 single pictures in a ring before.
        "Pressed": effects.wave(140.0, heavy.WAVE_DUST, life=(0.45, 0.45), at=f"{AHEAD} * 20.0 + " + on_the_floor("14.0")),
        "Blast": {"material": "MI_FX_Burst", "burst": 1, "life": (0.9, 0.9), "wide": (400, 400), "tall": (400, 400), "at": f"{AHEAD} * 45.0 + " + on_the_floor("35.0"), "flat": True, "tilt": 180,
                  "colour": f"{PALE} * 0.9", "alpha": "1.0 - {age} * {age} * {age}", "grow": "0.85 + 0.15 * {age}", "behind": True},
        "Beaten": dust(14, f"{AHEAD} * 18.0 + {RIGHT} * ((rand(2.0) - 1.0) * 20.0) + float3(0.0, 0.0, 10.0 + rand(46.0))",
                       "float3(480.0 + rand(420.0), (rand(2.0) - 1.0) * 150.0, (rand(2.0) - 0.7) * 90.0)", (50, 95), 0.85, drag=3.6, life=(0.45, 0.8),
                       colour=PALE),
        "Rises": dust(3, f"{AHEAD} * (10.0 + rand(90.0)) + {RIGHT} * ((rand(2.0) - 1.0) * 70.0) + " + on_the_floor("45.0 + rand(30.0)"),
                      "float3(40.0 + rand(90.0), (rand(2.0) - 1.0) * 50.0, 30.0 + rand(40.0))", (80, 125), 0.6, drag=1.8, life=(0.7, 1.0), after=0.1),
        "Lingers": dust(2, f"{AHEAD} * (40.0 + rand(120.0)) + {RIGHT} * ((rand(2.0) - 1.0) * 90.0) + " + on_the_floor("50.0 + rand(30.0)"),
                        "float3(20.0 + rand(60.0), (rand(2.0) - 1.0) * 40.0, 24.0 + rand(30.0))", (95, 140), 0.5, drag=1.4, life=(0.8, 1.1), after=0.36),
        # THREE CLUMPS, each its own way and its own number: the small ones far and fast, the large ones few, heavy and near.
        "Grit": crumbs(24, f"{AHEAD} * 20.0 + " + on_the_floor("8.0"), f"float3(0.9 + rand(0.3), {CLUMP} + (rand(2.0) - 1.0) * 0.16, 0.0) * (260.0 + rand(420.0)) + float3(0.0, 0.0, 120.0 + rand(260.0))",
                       STONE, (2.5, 6), life=(0.5, 0.85)),
        "Stones": crumbs(10, f"{AHEAD} * 14.0 + " + on_the_floor("8.0"), f"float3(1.0, {CLUMP} + (rand(2.0) - 1.0) * 0.12, 0.0) * (150.0 + rand(260.0)) + float3(0.0, 0.0, 150.0 + rand(200.0))",
                         STONE, (7, 14), life=(0.6, 0.95), spin=300),
        "Rocks": crumbs(3, f"{AHEAD} * 10.0 + " + on_the_floor("10.0"), f"float3(1.0, {CLUMP}, 0.0) * (90.0 + rand(130.0)) + float3(0.0, 0.0, 170.0 + rand(120.0))", STONE, (15, 21),
                        life=(0.7, 1.0), spin=160),
        # ONE SHEET OF SIMULATED BLOOD, 1.6 TO 2.0 M LONG at this effect's scale of 1.4 (3.2 m of picture drawn at 2.74 to 2.91 m: 1.7 to 1.8 m long after
        # a quarter of a second, 1.85 to 2.0 m at its end). The wound is 8 cm beyond the effect's middle, and the sprite's middle `BLOOD_AHEAD` of its size on.
        "Spray": {"material": "MI_War_Spray", "burst": 1, "life": (0.53, 0.59), "wide": (196, 208), "tall": (196, 208),
                  "at": f"{AHEAD} * {8.0 + war.BLOOD_AHEAD * 202.0:.1f} + float3(0.0, 0.0, 34.0 + rand(10.0))",
                  "speed": "float3(40.0, (rand(2.0) - 1.0) * 7.0, 3.0 + rand(5.0))", "drag": 2.0, "along": True, "colour": OLD_BLOOD, "alpha": "1.0 - {age} * {age} * {age} * {age}",
                  "grow": "1.0 + 0.05 * {age}"},
    },
    # HAYMAKER: AN ENEMY SLIDES AWAY ON ITS HEELS, for as long as its body does (`FCataclysmBodySlide`, 0.3 s): two straight ruts, a hand wide each, that close again.
    "NS_War_Slides": {
        "Digs": {"material": "MI_FX_Dust", "rate": 30, "life": (0.08, 0.12), "wide": (26, 44), "tall": (22, 36), "at": HEEL + on_the_floor("10.0"), "follows": True, "colour": f"{PALE} * 1.1",
                 "alpha": "0.85 * (1.0 - {age})", "grow": "0.7 + 0.5 * {age}"},
        "Ruts": {"material": "MI_FX_Scorch", "rate": 240, "life": (1.2, 1.5), "wide": (22, 28), "tall": (22, 28), "at": f"{RIGHT} * ({SIDE} * 13.0) + float3(0.0, 0.0, 1.0)", "floor": True, "tilt": 180,
                 "colour": "float3(0.030, 0.024, 0.018)", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.15 * {age}", "behind": True},
        "Earth": {"material": "MI_FX_Chunk", "rate": 130, "life": (0.35, 0.65), "wide": (5, 12), "tall": (6, 15), "at": f"{RIGHT} * ({SIDE} * 13.0) + " + on_the_floor("5.0"),
                  "speed": f"float3(60.0 + rand(150.0), {SIDE} * (50.0 + rand(110.0)), 90.0 + rand(150.0))", "falls": -940, "tilt": 180, "spin": 460, "colour": EARTH, "alpha": FADES,
                  "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "rate": 70, "life": (0.45, 0.85), "wide": (40, 75), "tall": (26, 48), "at": f"{RIGHT} * ({SIDE} * 14.0) + " + on_the_floor("14.0"),
                 "speed": f"{OUT} * (30.0 + rand(60.0)) + float3(0.0, 0.0, 14.0 + rand(26.0))", "drag": 1.6, "tilt": 16, "colour": DUST, "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}",
                 "behind": True},
    },
    # A BODY STOPS AT A WALL, X out of the wall toward the room: a crack of dust flat against it, and stones that fall out of it for half a second.
    "NS_War_Crash": {
        "Kick": kick(190, 190, "float3(-26.0, 0.0, 20.0)", follows=True),
        "Flat": dust(22, "float3(-22.0, 0.0, 20.0)", f"float3(20.0 + rand(50.0), cos({effects.ROUND}) * (330.0 + rand(190.0)), sin({effects.ROUND}) * (330.0 + rand(190.0)))", (60, 105), 0.72,
                     follows=True, drag=4.4, colour=PALE),
        "Stones": crumbs(26, "float3(-22.0, (rand(2.0) - 1.0) * 80.0, 20.0 + rand(90.0))", "float3(40.0 + rand(130.0), (rand(2.0) - 1.0) * 60.0, 20.0 + rand(90.0))", STONE, (8, 24), follows=True,
                         life=(0.6, 0.95), falls=-900, spin=300),
        "Later": crumbs(14, "float3(-24.0, (rand(2.0) - 1.0) * 90.0, 50.0 + rand(90.0))", "float3(16.0 + rand(50.0), (rand(2.0) - 1.0) * 24.0, 0.0)", STONE, (6, 17), follows=True, after=0.18,
                        life=(0.55, 0.8), falls=-900, spin=260),
        "Foot": dust(12, "float3(4.0, (rand(2.0) - 1.0) * 80.0, 0.0) + " + on_the_floor("16.0"), "float3(70.0 + rand(130.0), (rand(2.0) - 1.0) * 60.0, 12.0 + rand(30.0))", (60, 100), 0.5,
                     follows=True, after=0.3),
    },
    # UNCHAINED FURY'S CHAIN END FLIES ON, 400 cm along X, and cracks across the next enemy: links on a bent line, no light but the crack.
    "NS_War_Lash": {
        "Links": effects.along_a(effects.lash(392.0, 30.0), 26, 392.0, 17.0, 0.07, 0.12, f"{IRON} * 0.8", material="MI_FX_Chain", tall=(26, 26)),
        "Air": effects.along_a(effects.lash(392.0, 30.0), 22, 430.0, 24.0, 0.07, 0.1, DULL, material=STEEL, behind=True),
        "Crack": glint("float3(388, 0, 0)", 110.0, 0.07, follows=True),
        "Sparks": sparks(18, "float3(386.0, 0.0, 0.0)", f"{OUT} * (120.0 + rand(260.0)) + float3(60.0, 0.0, 20.0 + rand(150.0))", after=0.07, follows=True),
        "Beaten": dust(8, "float3(392.0, 0.0, 0.0)", "float3(190.0 + rand(190.0), (rand(2.0) - 1.0) * 120.0, 10.0 + rand(40.0))", (45, 80), 0.6, after=0.07, follows=True, colour=PALE),
    },
    # BULL RUSH, ONE STAMP: grit and loose stones jump off the floor round one foot. The game plays it left and right by turns, and the floor between is whole.
    "NS_War_Stamps": {
        "Kick": kick(86, 44, on_the_floor("14.0")),
        "Grit": crumbs(14, f"{OUT} * (8.0 + rand(16.0)) + " + on_the_floor("4.0"), f"{OUT} * (50.0 + rand(90.0)) + float3(0.0, 0.0, 130.0 + rand(170.0))", wide=(5, 14)),
        "Puff": dust(8, f"{OUT} * 14.0 + " + on_the_floor("12.0"), f"{OUT} * (190.0 + rand(110.0)) + float3(0.0, 0.0, 14.0 + rand(26.0))", (45, 75), 0.65, colour=PALE, life=(0.3, 0.6)),
    },
}


def gear() -> None:
    """The models and what moves them, by the signs' own functions, which read their words from the module they are told."""
    signs.moves = moves
    for name, (models, *_) in moves.ALL.items():
        look = signs.material(name)
        for each in models:
            shape = signs.model(each)
            shape.set_material(0, look)
            for side in ("positive_bounds_extension", "negative_bounds_extension"):
                shape.set_editor_property(side, unreal.Vector(moves.REACH, moves.REACH, moves.REACH))
            signs.fx.save(shape)
    unreal.log(f"Built {len(moves.ALL)} materials for {sum(len(models) for models, *_ in moves.ALL.values())} models of what War's Axe and Fist wear and throw.")


#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    needed = [f"{signs.MODELS}/SM_War_{each}" for models, *_ in moves.ALL.values() for each in models] + [f"{signs.fx.MATERIALS}/M_War_{name}" for name in moves.ALL]
    # ONE OF SEVERAL EDITORS makes them, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`).
    if (os.environ.get("CATACLYSM_WAR_CLOSE_ANEW") or not all(unreal.EditorAssetLibrary.does_asset_exist(path) for path in needed)) and effects.claim("WarCloseGear"):
        gear()
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Axe and Fist raised {type(error).__name__}: {error}")
        sys.exit(1)
