"""Build what War's Warhammer and Greataxe throw up: the stone that rises and drops back, three pictures of broken floor, and fifteen effects.

    python tools/run_editor_python.py --allow-rendering tools/generate_war_heavy.py     # again until its last line says nothing is left

NOT RUN YET (2026-12-23). It runs inside the editor, after `generate_ground_looks.py`, `generate_war_effects.py` and `generate_war_signs.py`, whose
stones, ground material, sprite materials and cloth it uses. The stone and the grounds are built in the first start only, unless `CATACLYSM_WAR_HEAVY_ANEW` is set; an effect is built
when it has no file, as `generate_skill_effects.py` says, a few in each start.

NOTHING HERE GLOWS (`docs/Skill_Looks.md`, "War"). PLATES OF THE FLOOR BELONG TO THE WARHAMMER: the Greataxe tears earth, gravel and splinters.
THE WAVE OF PLATES IS NO EFFECT: `ACataclysmGroundLook::RunAWave` places the stones, and `tools/war_heavy_moves.py` moves them.

HOW LARGE EACH IS: `_Knock`, `_Hew`, `_Sunder`, `_Gravel`, `_Heave` and `_Fan` run along their own X or reach round their middle, 150, 240, 400, 350, 350 and
2000 cm; `_Rolls`, `_World`, `_Shoves`, `_Boulder`, `_Chips` and `_Grinds` reach 600, 800, 500, 400, 500 and 200 cm from their middle; `_Crumbles`, `_Saw` and
`_Sheaf` are made for a body 180 cm high. `CataclysmSkillVisualsWarHeavy.cpp` holds these sizes.
"""
from __future__ import annotations

import os
import pathlib
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402
import generate_war_effects as war  # noqa: E402
import generate_war_signs as signs  # noqa: E402
import war_heavy_moves as moves  # noqa: E402
from generate_ground_looks import NEVER, STONES_N, STONES_S, THREE, code, from_the_corners, replace  # noqa: E402

ALONG, EASE, NUMBER, OUT = effects.ALONG, effects.EASE, effects.NUMBER, effects.OUT
on_the_floor = effects.on_the_floor
CHIP, DUST, EARTH, FADES, STEEL, STONE = war.CHIP, war.DUST, war.EARTH, war.FADES, war.STEEL, war.STONE
crumbs, drops, dust, glint, sparks = war.crumbs, war.drops, war.dust, war.glint, war.sparks

#: OF THE LATER BLOWS OF A LEAP THAT GOES ON, FEWER AND FEWER are seen (`User.Strength`: 1 for the first landing).
FEWER = f"(frac({NUMBER} * 0.618034) < User.Strength ? 1.0 : 0.0) * {FADES}"

ROCK = "M_War_Rock"
#: What differs from `M_FX_BrokenGround`'s defaults. `Spread` is how long the break takes from the middle to the edge.
LOOKS = {"Plates": {"Spread": 0.14, "Steps": 32.0, "Char": 0.15}, "Trench": {"Spread": 0.12, "Steps": 32.0, "Char": 0.3},
         "Ruts": {"Spread": 0.16, "Steps": 16.0, "Char": 0.35}, "Trodden": {"Spread": 0.22, "Steps": 10.0, "Char": 0.0}}

#: PALE STONE DUST beside the brown, so that a wave of it is seen on dark floor.
PALE = "lerp(float3(0.120, 0.105, 0.085), float3(0.330, 0.295, 0.245), rand(1.0))"
#: THE DUST THAT A BLOW THROWS (`effects.thrown_dust`): one picture has one colour, so this is the middle of `PALE` and a tenth either way, never its darkest.
WAVE_DUST = "(float3(0.215, 0.190, 0.158) * (0.9 + rand(0.2)))"
#: Clods and splinters are told apart by their shape: `long` ones fly point first.
def splinters(burst: int, at: str, speed: str, wide: tuple = (7, 13), tall: tuple = (28, 58), colour: str = EARTH, **more) -> dict:
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.32, 0.55), "wide": wide, "tall": tall, "at": at, "speed": speed, "drag": 1.5, "falls": -260,
            "along": True, "colour": colour, "alpha": FADES, "grow": "1.0 - 0.25 * {age}"} | more


def kick(wide: float, tall: float, at: str = on_the_floor("26.0"), **more) -> dict:
    """The first three frames: the floor's dust jumps where the blow came down."""
    return {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (wide, wide), "tall": (tall, tall), "at": at, "colour": f"{PALE} * 1.2",
            "alpha": "0.85 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"} | more


def gust(count: int, far: float, late: float, nth: int) -> dict:
    """One torn front of a roar, `far` cm out and 60 degrees wide: pictures as `effects.one_wave` has them, half over each other, unevenly far out."""
    part = f"((fmod({NUMBER}, {count}.0) + 0.1 + 0.8 * frac({NUMBER} * 0.7548777)) / {count}.0)"
    way = f"float3(cos(({part} - 0.5) * 1.02), sin(({part} - 0.5) * 1.02), 0.0)"
    uneven = f"(sin({part} * {7.0 + 2.3 * nth:.1f} + {1.7 * nth:.1f}) + 0.6 * sin({part} * {17.0 + 3.1 * nth:.1f} + {2.9 * nth:.1f}))"
    thin = f"(0.35 + 0.65 * saturate(abs({part} - {(0.23 + 0.37 * nth) % 1:.2f}) * 7.0))"
    return {"material": "MI_FX_Dust", "burst": count, "after": late, "life": (0.5, 0.6), "wide": (90, 170), "tall": (60, 108),
            "at": f"{way} * ({far}.0 + 45.0 + {16 + 13 * nth}.0 * {uneven} + rand(40.0)) + " + on_the_floor("20.0"),
            "speed": f"{way} * (300.0 + rand(260.0)) + float3(0.0, 0.0, 30.0 + rand(150.0) * (0.5 + 0.5 * {uneven}))", "drag": 2.0, "falls": -260, "follows": True, "tilt": 25, "spin": 14,
            "colour": PALE, "alpha": f"(Particles.Age < frac({NUMBER} * 0.37) * 0.1 ? 0.0 : (0.28 + 0.14 * frac({NUMBER} * 0.5698403))) * {thin} * (1.0 - {{age}} * {{age}})",
            "grow": f"0.6 + 0.6 * {EASE}", "behind": True}


def ring(burst: int, near: float, far: float, late: float, up: tuple, wide: tuple = (6, 15), colour: str = EARTH) -> dict:
    """Clods that a ring of plates tosses as it passes, between two distances from the middle."""
    return crumbs(burst, f"{OUT} * ({near:.0f}.0 + rand({far - near:.0f}.0)) + " + on_the_floor("6.0"),
                  f"{OUT} * (40.0 + rand(110.0)) + float3(0.0, 0.0, {up[0]:.0f}.0 + rand({up[1] - up[0]:.0f}.0))", colour, wide, after=late)


SYSTEMS = {
    # ------------------------------------------------------------------------------------------------ THE WARHAMMER
    # THE BASIC ATTACK, 150 cm along X: no arc. A hard knock where the head meets the floor, and grit low to both sides.
    "NS_War_Knock": {
        "Kick": kick(120, 46, "float3(128.0, 0.0, 0.0) + " + on_the_floor("14.0"), follows=True),
        "Sides": dust(12, f"float3(126.0, (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * 16.0, 0.0) + " + on_the_floor("9.0"),
                      f"float3((rand(2.0) - 0.8) * 60.0, (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * (260.0 + rand(210.0)), 8.0 + rand(18.0))", (34, 62), 0.75,
                      tall=(18, 32), tilt=16, follows=True, drag=4.0, life=(0.3, 0.55)),
        "Crumbs": crumbs(16, f"float3(128.0, (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * 12.0, 0.0) + " + on_the_floor("5.0"),
                         f"float3((rand(2.0) - 0.8) * 110.0, (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * (150.0 + rand(260.0)), 50.0 + rand(110.0))", wide=(5, 13), follows=True),
    },
    # EARTHQUAKE, 600 cm: the dust and clods that go with the wave of plates, which reaches its end after a third of a second. ITS DUST IS THE RECIPE'S
    # (`effects.thrown_dust`), thrown out behind the plates: it was 44 clouds that ran outward in a ring and 40 that hung.
    "NS_War_Rolls": {
        "Kick": kick(330, 130),
        "Thrown": effects.thrown_dust(600.0, WAVE_DUST),
        "Near": ring(20, 80, 230, 0.05, (170, 330)),
        "Middle": ring(28, 230, 420, 0.16, (170, 330)),
        "Far": ring(36, 420, 600, 0.28, (150, 300)),
    },
    # WHAT GRINDS, 200 cm, for as long as the ground lies: grit hops out of the gaps and thin dust seeps up.
    "NS_War_Grinds": {
        "Bites": {"material": "MI_FX_Dust", "rate": 5, "life": (0.08, 0.12), "wide": (30, 55), "tall": (18, 30), "at": f"{OUT} * rand(170.0) + float3(0.0, 0.0, 10.0)",
                  "colour": PALE, "alpha": "0.7 * (1.0 - {age})", "grow": "0.6 + 0.8 * {age}"},
        "Hops": {"material": "MI_FX_Chunk", "rate": 34, "life": (0.3, 0.55), "wide": (4, 11), "tall": (5, 13), "at": f"{OUT} * rand(185.0) + float3(0.0, 0.0, 4.0)",
                 "speed": f"{OUT} * ((rand(2.0) - 1.0) * 60.0) + float3(0.0, 0.0, 90.0 + rand(150.0))", "falls": -760, "tilt": 180, "spin": 420, "colour": EARTH, "alpha": FADES,
                 "grow": "1.0 - 0.2 * {age}"},
        "Seeps": {"material": "MI_FX_Dust", "rate": 16, "life": (0.6, 1.1), "wide": (60, 105), "tall": (32, 58), "at": f"{OUT} * rand(180.0) + float3(0.0, 0.0, 14.0)",
                  "speed": f"{OUT} * ((rand(2.0) - 1.0) * 26.0) + float3(0.0, 0.0, 12.0 + rand(24.0))", "drag": 0.8, "tilt": 180, "colour": DUST,
                  "alpha": "0.42 * sin({age} * 3.14159)", "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
    },
    # SHOCKWAVE LEAP, 500 cm: NO PLATES. Dust shoves everything outward from where the head sank in, thick at the front, and leaves the floor swept:
    # THE RECIPE'S THROWN DUST (`effects.thrown_dust`). It was a ring of 40 clouds and 34 low ones under them.
    "NS_War_Shoves": {
        "Kick": kick(210, 210, on_the_floor("70.0")),
        "Thrown": effects.thrown_dust(500.0, WAVE_DUST),
        "Grit": crumbs(52, f"{OUT} * 50.0 + " + on_the_floor("8.0"), f"{OUT} * (620.0 + rand(560.0)) + float3(0.0, 0.0, 40.0 + rand(130.0))", wide=(5, 12), drag=1.3),
        "Column": dust(9, f"{OUT} * rand(26.0) + " + on_the_floor("40.0"), "float3(0.0, 0.0, 90.0 + rand(170.0))", (70, 120), 0.6, life=(0.45, 0.8), drag=2.4),
    },
    # CATAPULT STONE in the air: crumbs and dust come off the boulder as it turns.
    "NS_War_Crumbles": {
        "Puffs": {"material": "MI_FX_Dust", "rate": 30, "life": (0.3, 0.55), "wide": (45, 80), "tall": (40, 70), "at": f"{OUT} * rand(30.0)", "speed": f"{OUT} * rand(40.0)",
                  "drag": 1.5, "tilt": 180, "colour": DUST, "alpha": "0.55 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        "Crumbs": {"material": "MI_FX_Chunk", "rate": 46, "life": (0.35, 0.6), "wide": (5, 13), "tall": (6, 16), "at": f"{OUT} * (18.0 + rand(24.0)) + float3(0.0, 0.0, (rand(2.0) - 1.0) * 26.0)",
                   "speed": f"{OUT} * (30.0 + rand(90.0))", "falls": -900, "tilt": 180, "spin": 500, "colour": EARTH, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
    },
    # AND BURSTS, 400 cm. Its large pieces are stones (`ACataclysmGroundLook::ScatterPieces`).
    "NS_War_Boulder": {
        "Kick": kick(300, 240, on_the_floor("70.0")),
        # THE RECIPE OF EVERY GROUND BLOW. Two rings of single clouds stood on a square (the coordinating session, 2026-12-31).
        "Thrown": effects.thrown_dust(400.0, WAVE_DUST),
        "Pieces": crumbs(56, f"{OUT} * 30.0 + " + on_the_floor("40.0"), f"{OUT} * (260.0 + rand(560.0)) + float3(0.0, 0.0, 120.0 + rand(330.0))", wide=(7, 22), life=(0.5, 0.85)),
        "Shards": splinters(26, f"{OUT} * 30.0 + " + on_the_floor("30.0"), f"{OUT} * (760.0 + rand(560.0)) + float3(0.0, 0.0, 30.0 + rand(170.0))", (6, 11), (18, 40)),
    },
    # WARCRY AS A FAN, 2000 cm along X and 60 degrees wide: dust jumps in arcs that run away from the one who roars, and nowhere else.
    "NS_War_Fan": {
        "Breath": {"material": "MI_FX_Dust", "burst": 2, "life": (0.12, 0.12), "wide": (170, 220), "tall": (80, 110), "at": "float3(110.0, 0.0, 0.0) + " + on_the_floor("60.0"),
                   "follows": True, "colour": f"{PALE} * 1.2", "alpha": "0.7 * (1.0 - {age})", "grow": "0.6 + 0.7 * {age}"},
        # FOUR TORN FRONTS, one after another, none of them level and none like another: how far out each picture jumps follows a slow noise along the
        # front, and each front has a place where it is thin. They were straight bars of one height (the coordinating session, 2026-12-31).
        **{f"Arc{n}": gust(count, far, late, n) for n, (count, far, late) in enumerate(((14, 350, 0.03), (28, 850, 0.10), (38, 1350, 0.17), (46, 1820, 0.24)), 1)},
        "Grit": crumbs(60, f"float3(cos(({ALONG} - 0.5) * 1.02), sin(({ALONG} - 0.5) * 1.02), 0.0) * (200.0 + rand(1750.0)) + " + on_the_floor("5.0"),
                       "float3(60.0 + rand(120.0), 0.0, 110.0 + rand(170.0))", after=0.12, wide=(5, 11), follows=True),
    },
    # WORLDBREAKER, 800 cm: the floor slams up. Earth stands waist-high over the whole circle for a moment and comes down again. ITS DUST IS TWO
    # SHEETS THAT LIE LEVEL, unlike each other: the burst a blunt blow throws out of a stone floor, 9 m wide over the middle, and the veil that runs
    # out to the edge (`effects.thrown_dust`). It was 56 clouds in a ring, 54 that jumped up all over the circle and 34 that hung: 144 single pictures.
    "NS_War_World": {
        "Kick": kick(560, 260, on_the_floor("90.0")),
        "Blast": {"material": "MI_FX_Burst", "burst": 1, "life": (0.9, 0.9), "wide": (900, 900), "tall": (900, 900), "at": on_the_floor("40.0"), "flat": True, "tilt": 180,
                  "colour": f"{WAVE_DUST} * 0.9", "alpha": effects.thins(0.9), "grow": "0.8 + 0.2 * {age}", "behind": True},
        "Thrown": effects.thrown_dust(800.0, WAVE_DUST),
        "Inner": ring(40, 60, 380, 0.03, (300, 560), (9, 24)),
        "Outer": ring(66, 380, 800, 0.13, (260, 500), (9, 24)),
    },
    # ------------------------------------------------------------------------------------------------ THE GREATAXE
    # THE BASIC ATTACK, 240 cm: a wide brown arc, more grit than steel, and a few hard sparks where the edge grazed the floor.
    "NS_War_Hew": {
        **war.steel_arc(226.0, 1.1, 0.1, 26, 10.0),
        "Grit": effects.rising(effects.torn(34, 200.0, 1.1, 0.1, 190.0, 420.0, material="MI_FX_Dust", life=(0.25, 0.5), wide=(46, 88), tall=(26, 50), drag=3.4, colour=DUST,
                                            alpha="0.72 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "rand(30.0)"),
        "Torn": effects.rising(effects.torn(22, 205.0, 1.1, 0.1, 150.0, 420.0, material="MI_FX_Chunk", life=(0.3, 0.5), wide=(5, 12), tall=(6, 15), drag=0.6, falls=-800, colour=EARTH,
                                            alpha=FADES, grow="1.0 - 0.2 * {age}"), "60.0 + rand(130.0)"),
        "Sparks": effects.rising(effects.torn(6, 228.0, 0.5, 0.1, 260.0, 420.0, material="MI_FX_Ember", life=(0.1, 0.24), wide=(3, 6), tall=(20, 40), drag=1.4, falls=-700,
                                              colour=f"{war.SPARK} * (3.5 + rand(5.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "20.0 + rand(80.0)"),
        "Glint": glint("float3(226, 0, 0)", 80.0, 0.05, follows=True),
    },
    # SUNDERING ARC, 400 cm: one broad dull half moon at one height, and earth torn up along its edge. NO LINE STAYS ON THE FLOOR.
    "NS_War_Sunder": {
        **war.steel_arc(384.0, 1.05, 0.12, 40, 19.0),
        "Earth": effects.rising(effects.torn(44, 372.0, 1.05, 0.12, 120.0, 520.0, material="MI_FX_Chunk", life=(0.35, 0.6), wide=(6, 17), tall=(8, 22), drag=0.7, falls=-900, colour=EARTH,
                                             alpha=FADES, grow="1.0 - 0.2 * {age}"), "110.0 + rand(190.0)"),
        "Dust": effects.rising(effects.torn(38, 350.0, 1.05, 0.12, 150.0, 380.0, material="MI_FX_Dust", life=(0.35, 0.7), wide=(60, 115), tall=(40, 75), drag=3.0, colour=DUST,
                                            alpha="0.6 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "10.0 + rand(30.0)"),
        "Glint": glint("float3(384, 0, 0)", 110.0, 0.06, follows=True),
    },
    # IRON BITES HEAVY ARMOR, on the one struck, +X away from the axe: a long sheaf of white sparks. THICKER with more enemies round the one that took it all.
    "NS_War_Sheaf": {
        "Glint": glint("float3(-18, 0, 22)", 150.0, follows=True),
        "Sheaf": sparks(46, "float3(-14.0, 0.0, 22.0)", "float3(620.0 + rand(760.0), (rand(2.0) - 1.0) * 170.0, 30.0 + rand(240.0))", follows=True, life=(0.2, 0.45), tall=(34, 84),
                        colour="float3(1.0, 0.90, 0.74) * (4.0 + rand(8.0))", alpha=f"(frac({NUMBER} * 0.618034) < 0.34 + 0.66 * User.Strength ? 1.0 : 0.0) * (1.0 - {{age}} * {{age}})"),
        "Back": sparks(12, "float3(-20.0, 0.0, 22.0)", "float3(-80.0 - rand(200.0), (rand(2.0) - 1.0) * 260.0, (rand(2.0) - 0.7) * 200.0)", follows=True),
        "Scraps": crumbs(9, "float3(10.0, 0.0, 26.0)", "float3(180.0 + rand(300.0), (rand(2.0) - 1.0) * 150.0, 60.0 + rand(170.0))", CHIP, (6, 13), follows=True, spin=900),
    },
    # SAVAGE LEAP, 500 cm: stone splinters as long as a forearm shoot out FLAT at the height of a shin. No ring of dust and no plate.
    "NS_War_Chips": {
        "Kick": kick(150, 80),
        "Long": splinters(38, f"{OUT} * 34.0 + " + on_the_floor("34.0 + rand(26.0)"), f"{OUT} * (1450.0 + rand(620.0)) + float3(0.0, 0.0, 10.0 + rand(70.0))", (9, 16), (44, 92), STONE, drag=2.4, alpha=FEWER),
        "Short": splinters(40, f"{OUT} * 30.0 + " + on_the_floor("22.0 + rand(40.0)"), f"{OUT} * (800.0 + rand(900.0)) + float3(0.0, 0.0, 20.0 + rand(130.0))", (6, 11), (20, 42), drag=2.2, alpha=FEWER),
        "Streaks": {"material": STEEL, "burst": 22, "life": (0.12, 0.2), "wide": (5, 9), "tall": (130, 260), "at": f"{OUT} * (60.0 + rand(120.0)) + " + on_the_floor("36.0 + rand(20.0)"),
                    "speed": f"{OUT} * (1500.0 + rand(500.0))", "drag": 3.0, "along": True, "colour": "float3(0.30, 0.27, 0.22)", "alpha": "0.8 * " + FEWER, "grow": "1.0 - 0.4 * {age}"},
        "Clods": crumbs(20, f"{OUT} * 22.0 + " + on_the_floor("10.0"), f"{OUT} * (60.0 + rand(150.0)) + float3(0.0, 0.0, 170.0 + rand(230.0))", wide=(8, 18)),
        "Puff": dust(9, f"{OUT} * 20.0 + " + on_the_floor("18.0"), f"{OUT} * (120.0 + rand(110.0)) + float3(0.0, 0.0, 20.0 + rand(50.0))", (60, 105), 0.6),
    },
    # SPINNING AXE ON ITS WAY OUT: it stands upright on the floor and saws. Earth sprays up behind it, and a dark rut lies where it went for two seconds.
    "NS_War_Saw": {
        "Bites": {"material": "MI_FX_Glow", "rate": 11, "life": (0.05, 0.08), "wide": (40, 70), "tall": (30, 50), "at": on_the_floor("8.0"), "follows": True, "colour": f"{war.SPARK} * 1.6",
                  "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}"},
        "Spray": {"material": "MI_FX_Chunk", "rate": 120, "life": (0.35, 0.65), "wide": (6, 17), "tall": (8, 22), "at": "float3(-8.0, (rand(2.0) - 1.0) * 8.0, 0.0) + " + on_the_floor("8.0"),
                  "speed": "float3(-160.0 - rand(320.0), (rand(2.0) - 1.0) * 120.0, 190.0 + rand(310.0))", "falls": -1000, "follows": True, "tilt": 180, "spin": 600, "colour": EARTH,
                  "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "rate": 46, "life": (0.45, 0.85), "wide": (50, 95), "tall": (45, 80), "at": "float3(-12.0, (rand(2.0) - 1.0) * 10.0, 0.0) + " + on_the_floor("24.0"),
                 "speed": f"{OUT} * rand(60.0) + float3(0.0, 0.0, 40.0 + rand(70.0))", "drag": 1.7, "tilt": 180, "colour": DUST, "alpha": "0.6 * (1.0 - {age})",
                 "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        # LAID CLOSE ENOUGH TO TOUCH at 18 metres a second.
        "Rut": {"material": "MI_FX_Chunk", "rate": 85, "life": (1.5, 2.0), "wide": (22, 34), "tall": (22, 34), "at": "float3(0.0, (rand(2.0) - 1.0) * 4.0, 0.0) + " + on_the_floor("1.0"),
                "floor": True, "tilt": 180, "colour": "float3(0.020, 0.016, 0.012) * (0.7 + rand(0.7))", "alpha": "0.92 * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.15 * {age}",
                "behind": True},
    },
    # ANNIHILATOR, 350 cm, once for each turn: gravel is flung out low the way the axe goes, with a dull streak of the head. NO CLOSED RING OF LIGHT.
    "NS_War_Gravel": {
        "Streak": effects.sweep(322.0, 2.2, 0.26, 0.1, 30.0, war.DULL, 44) | {"material": STEEL},
        "Glint": glint("float3(322, 0, 0)", 90.0, 0.13, follows=True),
        "Gravel": effects.rising(effects.torn(58, 210.0, 3.1, 0.26, 260.0, 520.0, material="MI_FX_Chunk", life=(0.3, 0.55), wide=(6, 16), tall=(7, 19), drag=1.6, falls=-620, colour=EARTH,
                                              alpha=FADES, grow="1.0 - 0.2 * {age}"), "50.0 + rand(120.0)"),
        "Dust": effects.rising(effects.torn(40, 200.0, 3.1, 0.26, 330.0, 420.0, material="MI_FX_Dust", life=(0.35, 0.65), wide=(70, 125), tall=(30, 55), drag=3.0, colour=DUST,
                                            alpha="0.5 * (1.0 - {age})", grow=f"0.5 + 0.7 * {EASE}", behind=True), "rand(24.0)"),
    },
    # AND ITS CLOSING BLOW: the torn floor is thrown up as high as a chest all round, and falls. ITS DUST IS ONE MASS (the coordinating session on the
    # game's pictures of 2026-12-31: "about forty of them in a circle, no mass", they read as dead leaves): one simulated burst that lies level and is 6 m
    # wide, a shin's height above the floor (ONE ONLY: two of the same picture within 3 m are seen as the same), and round it ONE WAVE that runs out as far
    # as the blow strikes (`effects.thrown_dust`, accepted on this effect first). The nine clouds that rose round the burst and the ten that ran outward were sent back the same day: "middle
    # good, the lumps round it stand alone".
    "NS_War_Heave": {
        "Kick": kick(260, 190, on_the_floor("70.0")),
        "Blast": {"material": "MI_FX_Burst", "burst": 1, "life": (0.9, 0.9), "wide": (600, 600), "tall": (600, 600), "at": on_the_floor("35.0"), "flat": True, "tilt": 180,
                  "colour": f"{PALE} * 0.9", "alpha": effects.thins(0.9), "grow": "0.8 + 0.2 * {age}", "behind": True},
        "Wall": crumbs(88, f"{OUT} * (70.0 + rand(250.0)) + " + on_the_floor("6.0"), f"{OUT} * (40.0 + rand(150.0)) + float3(0.0, 0.0, 300.0 + rand(240.0))", wide=(9, 27), life=(0.6, 0.95)),
        "Clods": crumbs(30, f"{OUT} * (50.0 + rand(200.0)) + " + on_the_floor("8.0"), f"{OUT} * (120.0 + rand(260.0)) + float3(0.0, 0.0, 200.0 + rand(260.0))", STONE, (12, 32), life=(0.55, 0.9),
                        spin=260),
        # THE ONE EFFECT THAT HAS THE OTHER WAY in place of the veil (`thrown_dust`), so that both are seen in the game.
        "Thrown": effects.thrown_dust(350.0, WAVE_DUST),
    },
}


def rock() -> None:
    replace(f"{fx.MATERIALS}/{ROCK}")
    made = fx.create(ROCK, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    numbers = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
               for name, value in {"BornAt": 0.0, "ClosesAt": NEVER, "Tops": 1.0, "Sides": 1.0}.items()}
    its, fly = (g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=at, const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
                for at in (0, 3))
    # WHERE THE POINT LIES FROM THE STONE'S MIDDLE, in the world's directions, as `that_rises` in `generate_ground_looks.py` asks it.
    here = g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)
    middle = g.node(unreal.MaterialExpressionTransformPosition, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE,
                    transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_TRANSLATED_WORLD)
    g.wire(g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)), middle, "")
    asked = {"Now": g.node(unreal.MaterialExpressionTime), "BornAt": numbers["BornAt"], "ClosesAt": numbers["ClosesAt"], "Its": its, "Fly": fly, "P": g.minus(here, middle)}
    moved = code(g, moves.MOVES, {name: asked[name] for name in moves.MOVE_ASKS}, THREE, tuple((name, THREE) for name in moves.MOVE_GIVES))
    g.out((moved, "return"), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    bends, surface = (unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} is not there") for name in (STONES_N, STONES_S))
    normal = g.node(unreal.MaterialExpressionTextureSample, texture=bends, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    # THE STONE TURNS IN THE MATERIAL, so its light has to be turned as well: the picture's direction in the world first, then turned.
    level = g.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.wire((normal, "RGB"), level, "")
    skin = g.node(unreal.MaterialExpressionTextureSample, texture=surface, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    seen = {"S": (skin, "RGBA"), "N": level, "Turned": from_the_corners(g, (moved, "Turned")), "Tops": numbers["Tops"], "Sides": numbers["Sides"]}
    look = code(g, moves.STONE, {name: seen[name] for name in moves.STONE_ASKS}, THREE, tuple((name, THREE) for name in moves.STONE_GIVES))
    g.out((look, "Skin"), unreal.MaterialProperty.MP_NORMAL)
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def pictures(looks=None) -> dict:
    """The two pictures of each of these looks, made anew and brought in: all of this file's, or those another weapon names."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="war_ground_"))
    # BY THE PYTHON OF THIS MACHINE: the editor's own has neither numpy nor Pillow.
    made = subprocess.run(["python", str(pathlib.Path(__file__).with_name("war_ground_pictures.py")), str(folder)], capture_output=True, text=True, check=False)
    if made.returncode:
        fx.stop(f"the pictures were not made: {made.stderr[-600:]}")
    names = [f"T_Ground_War_{look}_{letter}" for look in (LOOKS if looks is None else looks) for letter in "AB"]
    tasks = []
    for name in names:
        replace(f"{fx.TEXTURES}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name, "automated": True, "save": False,
                           "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in names:
        found[name] = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} was not brought in")
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "address_x": unreal.TextureAddress.TA_CLAMP,
                           "address_y": unreal.TextureAddress.TA_CLAMP}.items():
            fx.set_and_check(found[name], key, value)
        fx.save(found[name])
    return found


def grounds() -> None:
    parent = unreal.EditorAssetLibrary.load_asset(f"{fx.MATERIALS}/M_FX_BrokenGround") or fx.stop("M_FX_BrokenGround is not there")
    for look in LOOKS:
        replace(f"{fx.MATERIALS}/MI_War_Ground_{look}")
    found = pictures()
    for look, values in LOOKS.items():
        one = fx.create(f"MI_War_Ground_{look}", fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, parent)
        for letter in "AB":
            picture = found[f"T_Ground_War_{look}_{letter}"]
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, letter, picture)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(one, letter) != picture:
                fx.stop(f"MI_War_Ground_{look}: the picture {letter} was not set")
        for name, value in values.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, name, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, name) - value) > 1e-4:
                fx.stop(f"MI_War_Ground_{look}: {name} did not take {value}")
        fx.LIBRARY.update_material_instance(one)
        fx.save(one)


def soaked() -> None:
    """The banner's cloth again, dark and wet, for Blood Frenzy: it moves as `M_War_Cloth` does and hangs on the same model."""
    models, move, skin, both_sides = signs.moves.ALL["Cloth"]
    wet = skin.replace("lerp(float3(0.62, 0.62, 0.64), float3(1.22, 1.18, 1.12), Corner.b)", "float3(0.36, 0.13, 0.11)").replace("Rough = Of.g", "Rough = 0.45 * Of.g")
    if wet.count("0.36, 0.13, 0.11") != 1 or wet.count("Rough = 0.45 * Of.g") != 1:
        fx.stop("the cloth's words are not as they were: M_War_Soaked would look like M_War_Cloth")
    signs.moves.ALL["Soaked"], signs.moves.CLOSING["Soaked"] = (models, move, wet, both_sides), signs.moves.CLOSING["Cloth"]
    signs.material("Soaked")


#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    needed = [f"{fx.MATERIALS}/{ROCK}", f"{fx.MATERIALS}/M_War_Soaked", *(f"{fx.MATERIALS}/MI_War_Ground_{look}" for look in LOOKS)]
    if os.environ.get("CATACLYSM_WAR_HEAVY_ANEW") or not all(unreal.EditorAssetLibrary.does_asset_exist(path) for path in needed):
        # ONE OF SEVERAL EDITORS makes them, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`).
        if effects.claim("WarHeavyMaterials"):
            rock()
            grounds()
            soaked()
            unreal.log(f"Built {ROCK}, M_War_Soaked and {len(LOOKS)} pictures of broken floor.")
    elif os.environ.get("CATACLYSM_WAR_ROCK_ANEW") and effects.claim("WarRock"):
        # THE STONE ALONE, after its words changed (`tools/war_heavy_moves.py`): the grounds and the cloth stay the files they are.
        rock()
        unreal.log(f"Built {ROCK} anew.")
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Warhammer and Greataxe raised {type(error).__name__}: {error}")
        sys.exit(1)
