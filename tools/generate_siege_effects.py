"""Build the effects of War's siege weapons: what each shows as it fires, what flies, what strikes, and how each bursts. In the editor:

    python tools/run_editor_shares.py --allow-rendering tools/generate_siege_effects.py

It builds with `generate_enemy_effects.py` into the same folder and by the same rules; a script of its own because its eleven effects are the field's and
no creature's. Which of them one editor makes is chosen there (`CATACLYSM_CLAIMS`). To build one anew, remove its `.uasset` from `game/Content/Effects/Systems/Enemies/` and run it again. `docs/Enemy_Looks.md` (War, "The
siege's weapons") says how each looks, `CataclysmSiegeEffects.cpp` plays them and holds their sizes.

SOLDIERS' WORK: nothing glows but powder, and pitch that burns. THREE SHOTS, AND NO TWO ALIKE. The bombard's ball comes flat and ploughs a furrow: its mud
flies on ahead. The catapult's stones drop and sit: a crown of mud straight round each. The trebuchet's bale breaks: fire runs out along the ground and stays.

THE GROUND IS WET: clods, drops of mud and of water, never higher than 50 cm after 0.3 s (`LOW_UP` at most upward). What is wider than 3 m is at most 0.55
opaque in its first 0.2 s, 0.3 after 0.35 s and gone at 0.9 s (`skills.thins`), for one must see who stands in it.

AN EFFECT LOOKS ALONG ITS OWN X: a shot's flight, a strike's way from the weapon, a muzzle's way out. A strike is made for its circle: 250, 200 and 400 cm.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_enemy_effects as enemies  # noqa: E402
import generate_skill_effects as skills  # noqa: E402
from generate_skill_effects import EASE, NUMBER, OUT, on_the_floor  # noqa: E402

#: The most a thing is thrown upward, cm a second: it is at 44 cm over where it began at the latest then, and at 46 after 0.3 s.
LOW_UP = 290.0
#: Burning wood, straw and pitch, yellower than a demon's fire (`FIRE` of `generate_war_pieces.py`), and powder's flash, paler.
FIRE, POWDER = "float3(1.0, 0.34, 0.075)", "float3(1.0, 0.68, 0.34)"
MUD = "lerp(float3(0.016, 0.013, 0.010), float3(0.072, 0.060, 0.047), rand(1.0))"
CLOD = "lerp(float3(0.030, 0.024, 0.018), float3(0.105, 0.088, 0.068), rand(1.0))"
#: Lit by a grey sky: a little paler than the mud, and no light.
WATER = "lerp(float3(0.10, 0.105, 0.11), float3(0.21, 0.22, 0.23), rand(1.0))"
#: PALER THAN THE GROUND IT LIES OVER (the field's soil is 0.09 to 0.10). With 0.105 the two strikes could not be seen in their first film, 2027-01-01.
SPRAY = enemies.SPRAY
#: Mud thrown up under a grey sky: about half of it nearly black, the other half wet and pale. In the soil's own colour it was not seen either.
THROWN_MUD = enemies.THROWN_MUD
STONE = "lerp(float3(0.055, 0.051, 0.046), float3(0.165, 0.155, 0.140), rand(1.0))"
WOOD = "lerp(float3(0.060, 0.045, 0.030), float3(0.205, 0.160, 0.110), rand(1.0))"
CHAR = "lerp(float3(0.010, 0.009, 0.008), float3(0.045, 0.036, 0.028), rand(1.0))"
IRON = "lerp(float3(0.030, 0.032, 0.035), float3(0.120, 0.126, 0.135), rand(1.0))"
SMOKE, PITCH_SMOKE = "float3(0.150, 0.146, 0.140) * (0.85 + rand(0.3))", "float3(0.016, 0.015, 0.014) * (0.7 + rand(0.9))"
STAYS = "1.0 - {age} * {age} * {age} * {age}"
SIDEWAYS = "(rand(2.0) - 1.0)"


def drops(burst: int, at: str, speed: str, colour: str, **more) -> dict:
    return {"material": "MI_War_Drop", "burst": burst, "life": (0.26, 0.5), "wide": (5, 12), "tall": (14, 34), "at": at, "speed": speed, "falls": -980, "drag": 0.4, "along": True,
            "colour": colour, "alpha": STAYS, "grow": "1.0 - 0.3 * {age}"} | more


def lumps(burst: int, at: str, speed: str, colour: str, wide: tuple, **more) -> dict:
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.45, 0.8), "wide": wide, "tall": (wide[0] * 1.2, wide[1] * 1.3), "at": at, "speed": speed, "falls": -980, "drag": 0.3,
            "tilt": 180, "spin": 420, "colour": colour, "alpha": STAYS, "grow": "1.0 - 0.15 * {age}"} | more


def sheet(wide: float, colour: str, at: str = "float3(0.0, 0.0, 0.0)") -> dict:
    """ONE simulated burst lying level a shin over the ground: the body of a blow."""
    return {"material": "MI_FX_Burst", "burst": 1, "life": (0.9, 0.9), "wide": (wide, wide), "tall": (wide, wide), "at": f"{at} + " + on_the_floor("32.0"), "flat": True, "tilt": 180,
            "colour": colour, "alpha": skills.thins(0.9), "grow": "0.75 + 0.25 * {age}", "behind": True}


def dark(wide: float, long: float, life: float, at: str = "float3(0.0, 0.0, 1.0)", strong: float = 0.9) -> dict:
    """Ground torn open, wet and dark, lying along X."""
    return {"material": "MI_FX_Scorch", "burst": 1, "life": (life, life), "wide": (wide, wide), "tall": (long, long), "at": at, "follows": True, "floor": True,
            "colour": "float3(0.014, 0.011, 0.009)", "alpha": f"{strong} * (1.0 - {{age}} * {{age}} * {{age}})", "grow": "1.0 - 0.0 * {age}", "behind": True}


def shadow(wide: float, most: float) -> dict:
    """What flies darkens the ground under it, the more the lower it is: its warning, whatever the sky does. `User.Floor` is its height."""
    return {"material": "MI_FX_Billow", "rate": 60, "life": (0.05, 0.05), "wide": (wide, wide), "tall": (wide, wide), "at": "float3(0, 0, 1.0)", "floor": True,
            "size": "1.0 + 0.5 * saturate(User.Floor / 900.0)", "colour": "float3(0.0, 0.0, 0.0)", "alpha": f"{most} * (1.0 - 0.6 * saturate(User.Floor / 900.0)) + 0.0 * {{age}}", "grow": "1.0", "behind": True}


def flash(wide: float, high: float, life: float, colour: str, at: str, **more) -> dict:
    return {"material": "MI_FX_Glow", "burst": 1, "life": (life, life), "wide": (wide, wide), "tall": (high, high), "at": at, "colour": colour, "alpha": "1.0 - 0.6 * {age}",
            "grow": "1.0 - 0.5 * {age}"} | more


def light(reach: float, life: float, colour: str, at: str, **more) -> dict:
    begins = {} if "rate" in more else {"burst": 1}
    return {"light": reach, "life": (life, life), "wide": (1, 1), "tall": (1, 1), "at": at, "colour": colour, "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"} | begins | more


def sparks(burst: int, at: str, speed: str, colour: str = FIRE, **more) -> dict:
    return {"material": "MI_FX_Ember", "burst": burst, "life": (0.2, 0.5), "wide": (3, 6), "tall": (18, 42), "at": at, "speed": speed, "drag": 1.4, "falls": -900, "along": True,
            "colour": f"{colour} * (4.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"} | more


#: A place anywhere in the burning circle, evenly over its ground.
IN_THE_CIRCLE = f"{OUT} * (375.0 * sqrt(rand(1.0)))"
#: From 0 to 1, another for each, the same at every reading.
SHARE = f"frac({NUMBER} * 0.618034)"

SYSTEMS = {
    # THE BOMBARD, at its muzzle: a tongue of fire and, lying flat before it, a cloud of powder smoke. The ground before the muzzle is swept too.
    "NS_Bombard_Fire": {
        "Flash": flash(330.0, 240.0, 0.07, f"{POWDER} * 6.0", "float3(70.0, 0.0, 0.0)", follows=True),
        "Light": light(460.0, 0.14, f"{POWDER} * 16.0", "float3(90.0, 0.0, 20.0)", follows=True),
        "Tongue": {"material": "MI_FX_Flame", "burst": 10, "life": (0.09, 0.19), "wide": (60, 110), "tall": (170, 330), "at": "float3(50.0, 0.0, 0.0)", "follows": True, "along": True,
                   "speed": f"float3(900.0 + rand(1100.0), {SIDEWAYS} * 190.0, {SIDEWAYS} * 130.0)", "drag": 4.0, "colour": f"{FIRE} * (1.2 + rand(0.7))", "alpha": "1.0 - {age}",
                   "grow": f"0.45 + 0.7 * {EASE}"},
        "Cloud": {"material": "MI_FX_Smoke", "burst": 13, "life": (0.9, 0.9), "wide": (190, 260), "tall": (120, 165), "at": f"float3(30.0 + 60.0 * {SHARE}, 0.0, -10.0)", "follows": True,
                  "speed": f"float3(340.0 + 1150.0 * {SHARE}, {SIDEWAYS} * 170.0, 8.0 + rand(30.0))", "drag": 3.6, "tilt": 30, "spin": 12, "colour": SMOKE, "alpha": skills.thins(0.9),
                  "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
        "Wads": sparks(26, "float3(40.0, 0.0, 0.0)", f"float3(500.0 + rand(900.0), {SIDEWAYS} * 260.0, {SIDEWAYS} * 120.0 + 60.0)", POWDER, follows=True),
        "Touchhole": sparks(12, "float3(-420.0, 0.0, 48.0)", f"float3(-40.0 + rand(60.0), {SIDEWAYS} * 60.0, 220.0 + rand(240.0))", POWDER, follows=True, life=(0.12, 0.3)),
        "Swept": drops(30, f"float3(40.0 + rand(130.0), {SIDEWAYS} * 60.0, 0.0) + " + on_the_floor("5.0"), f"float3(260.0 + rand(380.0), {SIDEWAYS} * 170.0, 40.0 + rand(130.0))", MUD),
    },
    # ITS BALL, which comes a hundred metres a second: a hard dull streak in the air behind it and its shadow.
    "NS_Bombard_Flight": {
        "Shadow": shadow(85.0, 0.7),
        "Streak": {"material": "MI_War_Steel", "burst": 2, "life": (0.6, 0.6), "wide": (30, 44), "tall": (420, 560), "at": "float3(-230.0, 0.0, 0.0)", "follows": True, "along": True,
                   "speed": "float3(20.0, 0.0, 0.0)", "colour": "float3(0.185, 0.180, 0.172)", "alpha": "0.7 * (1.0 - {age} * {age})", "grow": "1.0 - 0.1 * {age}", "behind": True},
        "Crumbs": {"material": "MI_FX_Ember", "rate": 70, "life": (0.1, 0.22), "wide": (3, 5), "tall": (16, 34), "at": "float3(-20.0, 0.0, 0.0)", "along": True,
                   "speed": f"float3(200.0 + rand(300.0), {SIDEWAYS} * 50.0, {SIDEWAYS} * 50.0)", "colour": f"{FIRE} * (2.0 + rand(3.0))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}"},
    },
    # IT STRIKES AT A SLANT: a furrow along its way, and the mud flies on ahead of it in a fan. 250 cm.
    "NS_Bombard_Strike": {
        "Furrow": dark(150.0, 470.0, 2.6, "float3(30.0, 0.0, 1.0)"),
        "Body": sheet(520.0, SPRAY, "float3(50.0, 0.0, 0.0)"),
        "Dust": skills.thrown_dust(250.0, "float3(0.190, 0.165, 0.130) * (0.85 + rand(0.3))"),
        "Fan": drops(110, f"{OUT} * rand(34.0) + " + on_the_floor("6.0"), f"{OUT} * (50.0 + rand(210.0)) + float3(190.0 + rand(430.0), 0.0, 70.0 + rand(210.0))", THROWN_MUD, wide=(9, 21), tall=(30, 74)),
        "Clods": lumps(38, f"{OUT} * rand(46.0) + " + on_the_floor("8.0"), f"{OUT} * (60.0 + rand(200.0)) + float3(130.0 + rand(330.0), 0.0, 120.0 + rand(165.0))", THROWN_MUD, (15, 44)),
        "Water": drops(26, f"{OUT} * rand(60.0) + " + on_the_floor("5.0"), f"{OUT} * (190.0 + rand(260.0)) + float3(60.0, 0.0, 90.0 + rand(150.0))", WATER, wide=(5, 10), tall=(24, 54), life=(0.24, 0.42)),
        "Sparks": sparks(9, on_the_floor("12.0"), f"{OUT} * 160.0 + float3(240.0 + rand(300.0), 0.0, 60.0 + rand(150.0))", POWDER, life=(0.1, 0.24)),
    },
    # THE CATAPULT, at the beam its arm strikes: dust and fibres beaten off wood and rope. No light: nothing burns here.
    "NS_Catapult_Fire": {
        "Dust": {"material": "MI_FX_Dust", "burst": 6, "life": (0.7, 0.7), "wide": (170, 220), "tall": (120, 160), "at": f"float3({SIDEWAYS} * 20.0, {SIDEWAYS} * 70.0, {SIDEWAYS} * 20.0)", "follows": True,
                 "speed": f"float3(90.0 + rand(110.0), {SIDEWAYS} * 90.0, -20.0 - rand(40.0))", "drag": 2.6, "tilt": 40, "spin": 14, "colour": "float3(0.205, 0.178, 0.140) * (0.85 + rand(0.3))",
                 "alpha": "0.42 * (1.0 - {age} * {age})", "grow": f"0.55 + 0.55 * {EASE}", "behind": True},
        "Fibres": lumps(30, f"float3(0.0, {SIDEWAYS} * 80.0, {SIDEWAYS} * 24.0)", f"float3(40.0 + rand(240.0), {SIDEWAYS} * 190.0, {SIDEWAYS} * 130.0 + 70.0)", WOOD, (2, 5), tall=(12, 30), falls=-420, drag=1.6,
                        spin=700, follows=True),
        "Splinters": lumps(12, f"float3(0.0, {SIDEWAYS} * 60.0, 0.0)", f"float3(120.0 + rand(260.0), {SIDEWAYS} * 200.0, 40.0 + rand(150.0))", WOOD, (4, 9), tall=(16, 34), follows=True),
        "Shaken": drops(26, f"float3(-60.0 + rand(160.0), {SIDEWAYS} * 110.0, -110.0 - rand(90.0))", f"float3({SIDEWAYS} * 50.0, {SIDEWAYS} * 60.0, -30.0)", MUD, follows=True, life=(0.3, 0.5)),
    },
    # A STONE in the air sheds the earth it lay in.
    "NS_Catapult_Flight": {
        "Shadow": shadow(75.0, 0.7),
        "Sheds": {"material": "MI_FX_Chunk", "rate": 34, "life": (0.3, 0.55), "wide": (3, 9), "tall": (4, 11), "at": f"{enemies.AROUND} * 18.0", "speed": f"{enemies.AROUND} * 40.0", "falls": -700,
                  "tilt": 180, "spin": 400, "colour": CLOD, "alpha": STAYS, "grow": "1.0 - 0.3 * {age}"},
    },
    # IT DROPS AND SITS: a crown of mud straight round it, a hole that fills with water. 200 cm, and three lie side by side.
    "NS_Catapult_Strike": {
        "Hole": dark(230.0, 230.0, 2.4),
        "Body": sheet(400.0, SPRAY),
        "Dust": skills.thrown_dust(200.0, "float3(0.190, 0.165, 0.130) * (0.85 + rand(0.3))"),
        "Crown": drops(84, f"{OUT} * 26.0 + " + on_the_floor("5.0"), f"{OUT} * (170.0 + rand(150.0)) + float3(0.0, 0.0, 170.0 + rand(115.0))", THROWN_MUD, wide=(11, 23), tall=(38, 80), life=(0.36, 0.56)),
        "Clods": lumps(26, f"{OUT} * 30.0 + " + on_the_floor("7.0"), f"{OUT} * (110.0 + rand(210.0)) + float3(0.0, 0.0, 130.0 + rand(150.0))", THROWN_MUD, (17, 46), spin=240),
        "Chips": lumps(14, f"{OUT} * 16.0 + " + on_the_floor("16.0"), f"{OUT} * (260.0 + rand(260.0)) + float3(0.0, 0.0, 90.0 + rand(170.0))", STONE, (4, 11), spin=800),
        "Water": drops(22, f"{OUT} * 34.0 + " + on_the_floor("4.0"), f"{OUT} * (230.0 + rand(130.0)) + float3(0.0, 0.0, 120.0 + rand(110.0))", WATER, wide=(5, 9), tall=(22, 48), life=(0.26, 0.44)),
    },
    # THE TREBUCHET'S BALE burns as it flies: fire streams back over it, black smoke stands along its way.
    "NS_Trebuchet_Flight": {
        "Shadow": shadow(190.0, 0.75),
        "Smoke": {"material": "MI_FX_Smoke", "rate": 46, "life": (0.5, 0.75), "wide": (120, 190), "tall": (120, 190), "at": f"{enemies.AROUND} * rand(18.0)",
                  "speed": f"{enemies.AROUND} * rand(36.0) + float3(0.0, 0.0, 20.0 + rand(30.0))", "drag": 0.8, "tilt": 180, "colour": PITCH_SMOKE, "alpha": "0.55 * min(1.0, {age} * 8.0) * (1.0 - {age})",
                  "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
        "Fire": {"material": "MI_FX_Flame", "rate": 110, "life": (0.14, 0.34), "wide": (46, 88), "tall": (80, 170), "at": f"{enemies.ACROSS} * rand(34.0) + float3(18.0, 0.0, 0.0)", "follows": True, "along": True,
                 "speed": f"float3(-240.0 - rand(420.0), 0.0, 0.0) + {enemies.ACROSS} * rand(60.0)", "colour": f"{FIRE} * (0.7 + rand(0.6))", "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
        "Embers": {"material": "MI_FX_Ember", "rate": 70, "life": (0.4, 0.9), "wide": (4, 8), "tall": (12, 28), "at": f"{enemies.AROUND} * 30.0", "speed": f"{enemies.AROUND} * 90.0", "falls": -320, "drag": 0.9,
                   "along": True, "colour": f"{FIRE} * (3.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Light": light(420.0, 0.16, f"{FIRE} * 7.0", "float3(0.0, 0.0, -20.0)", rate=14, follows=True, alpha="sin({age} * 3.14159)"),
    },
    # AND BREAKS: burning straw and pitch run out along the ground to the circle's edge, hip-high for a moment. 400 cm.
    "NS_Trebuchet_Strike": {
        "Flash": flash(460.0, 240.0, 0.08, f"{FIRE} * 5.0", on_the_floor("50.0")),
        "Light": light(620.0, 0.5, f"{FIRE} * 11.0", on_the_floor("80.0")),
        "Runs": {"material": "MI_FX_Flame", "burst": 44, "life": (0.3, 0.62), "wide": (60, 110), "tall": (110, 210), "at": f"{OUT} * (30.0 + rand(40.0)) + " + on_the_floor("18.0"), "along": True,
                 "speed": f"{OUT} * (430.0 + 1050.0 * {SHARE}) + float3(0.0, 0.0, 10.0 + rand(40.0))", "drag": 4.2, "colour": f"{FIRE} * (0.8 + rand(0.5))", "alpha": "1.0 - {age}",
                 "grow": f"0.5 + 0.7 * {EASE}"},
        "Straw": sparks(64, f"{OUT} * 30.0 + " + on_the_floor("22.0"), f"{OUT} * (160.0 + rand(560.0)) + float3(0.0, 0.0, 90.0 + rand(195.0))", life=(0.4, 0.85), wide=(4, 9), tall=(20, 54), falls=-560),
        "Brands": lumps(28, f"{OUT} * 36.0 + " + on_the_floor("16.0"), f"{OUT} * (150.0 + rand(430.0)) + float3(0.0, 0.0, 110.0 + rand(175.0))", CHAR, (7, 15), tall=(26, 62), spin=520),
        "Body": sheet(640.0, "float3(0.030, 0.026, 0.022)"),
        "Mud": drops(34, f"{OUT} * 50.0 + " + on_the_floor("6.0"), f"{OUT} * (230.0 + rand(330.0)) + float3(0.0, 0.0, 110.0 + rand(150.0))", MUD),
    },
    # IT LIES AND BURNS for as long as the rule burns whoever stands there: to the knee, and to the edge of the circle. The game stops it.
    "NS_Trebuchet_Burn": {
        "Burnt": {"material": "MI_FX_Scorch", "rate": 1.4, "life": (1.5, 1.5), "wide": (790, 790), "tall": (790, 790), "at": "float3(0.0, 0.0, 1.0)", "floor": True, "colour": f"{FIRE} * 0.16 + float3(0.006, 0.005, 0.004)",
                  "alpha": "0.85 * sin({age} * 3.14159)", "grow": "1.0 - 0.0 * {age}", "behind": True},
        "Flames": {"material": "MI_FX_FlameLow", "rate": 150, "life": (0.42, 0.72), "wide": (34, 62), "tall": (56, 98), "at": f"{IN_THE_CIRCLE} + " + on_the_floor("21.0"), "tilt": 14,
                   "speed": "float3(4.0, 2.0, 6.0 + rand(12.0))", "colour": f"{FIRE} * (0.65 + rand(0.5))", "alpha": skills.BURNS_AWAY, "grow": f"0.6 + 0.45 * {EASE}"},
        "Straw": {"material": "MI_FX_Chunk", "rate": 16, "life": (0.9, 1.5), "wide": (6, 11), "tall": (28, 62), "at": f"{IN_THE_CIRCLE} + " + on_the_floor("2.0"), "floor": True, "tilt": 180, "colour": CHAR,
                  "alpha": "min(1.0, {age} * 6.0) * (1.0 - {age} * {age})", "grow": "1.0", "behind": True},
        "Embers": {"material": "MI_FX_Ember", "rate": 42, "life": (0.5, 1.0), "wide": (3, 6), "tall": (8, 18), "at": f"{IN_THE_CIRCLE} + " + on_the_floor("14.0"), "along": True,
                   "speed": "float3(12.0, 6.0, 40.0 + rand(70.0))", "colour": f"{FIRE} * (3.0 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Light": light(560.0, 0.3, f"{FIRE} * 5.0", on_the_floor("60.0"), rate=7, alpha="sin({age} * 3.14159)"),
    },
    # CATAPULT AND TREBUCHET BURST: wood under load lets go. Splinters as long as an arm, fibres, one body of dust; the beams themselves are models.
    "NS_Siege_Burst": {
        "Body": sheet(560.0, "float3(0.190, 0.165, 0.130)"),
        "Dust": skills.thrown_dust(280.0, "float3(0.180, 0.155, 0.120) * (0.85 + rand(0.3))"),
        "Splinters": lumps(64, f"{OUT} * rand(90.0) + " + on_the_floor("30.0 + rand(120.0)"), f"{OUT} * (160.0 + rand(430.0)) + float3(0.0, 0.0, 60.0 + rand(220.0))", WOOD, (4, 10), tall=(28, 80), spin=640),
        "Fibres": lumps(36, f"{OUT} * rand(60.0) + " + on_the_floor("60.0 + rand(120.0)"), f"{OUT} * (60.0 + rand(240.0)) + float3(0.0, 0.0, 40.0 + rand(160.0))", WOOD, (2, 5), tall=(14, 34), falls=-380, drag=1.8, spin=760,
                        life=(0.5, 0.95)),
        "Mud": drops(30, f"{OUT} * 70.0 + " + on_the_floor("6.0"), f"{OUT} * (140.0 + rand(260.0)) + float3(0.0, 0.0, 120.0 + rand(150.0))", MUD),
    },
    # THE BOMBARD'S POWDER BLOWS UP: an orange flash, scraps of iron, and smoke that stays low and is gone in two seconds.
    "NS_Bombard_Burst": {
        "Flash": flash(620.0, 420.0, 0.15, f"{FIRE} * 6.5", on_the_floor("80.0")),
        "Light": light(900.0, 0.2, f"{FIRE} * 24.0", on_the_floor("110.0")),
        "Fire": {"material": "MI_FX_Flame", "burst": 26, "life": (0.1, 0.24), "wide": (90, 150), "tall": (150, 290), "at": f"{enemies.AROUND} * rand(50.0) + " + on_the_floor("70.0"), "along": True,
                 "speed": f"{enemies.AROUND} * (420.0 + rand(620.0))", "drag": 4.5, "colour": f"{FIRE} * (1.1 + rand(0.7))", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.7 * {EASE}"},
        "Smoke": {"material": "MI_FX_Smoke", "burst": 12, "after": 0.05, "life": (1.7, 1.8), "wide": (230, 300), "tall": (130, 170), "at": f"{OUT} * 50.0 + " + on_the_floor("50.0"),
                  "speed": f"{OUT} * (110.0 + 430.0 * {SHARE}) + float3(0.0, 0.0, 6.0 + rand(18.0))", "drag": 3.0, "tilt": 30, "spin": 10, "colour": SMOKE, "alpha": skills.thins(1.75),
                  "grow": f"0.55 + 0.6 * {EASE}", "behind": True},
        "Scraps": lumps(40, f"{OUT} * 40.0 + " + on_the_floor("50.0"), f"{OUT} * (330.0 + rand(560.0)) + float3(0.0, 0.0, 40.0 + rand(240.0))", IRON, (6, 20), spin=900),
        "Sparks": sparks(40, f"{OUT} * 30.0 + " + on_the_floor("50.0"), f"{OUT} * (360.0 + rand(700.0)) + float3(0.0, 0.0, 60.0 + rand(220.0))", POWDER, life=(0.25, 0.6)),
        "Mud": drops(40, f"{OUT} * 60.0 + " + on_the_floor("6.0"), f"{OUT} * (260.0 + rand(360.0)) + float3(0.0, 0.0, 120.0 + rand(165.0))", MUD),
    },
}
#: THE PLAYER'S AND THE ENEMIES' RULES for clouds: none small, and those scattered lie over each other. The bale's shadow and smoke too.
SYSTEMS = skills.without_leaves(SYSTEMS)


def build() -> None:
    enemies.SYSTEMS = SYSTEMS
    enemies.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the siege's effects raised {type(error).__name__}: {error}")
        sys.exit(1)
