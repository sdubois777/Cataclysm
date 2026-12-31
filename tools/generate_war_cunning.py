"""Build the eleven effects that War's Dagger and Whip throw up, and bring in the models of what they hold, throw and tie, and the smoke that lies.

    copy the .fbx files of `tools/models/war_cunning_gear.py` to game/Saved/Models/WarSigns
    python tools/run_editor_python.py --allow-rendering tools/generate_war_cunning.py     # again until its last line says nothing is left

NOT RUN YET (2026-12-24). It runs inside the editor, after `generate_war_effects.py`, whose sprite materials it uses, and builds an effect when it has no
file, as `generate_skill_effects.py` says, a few in each start. The five models and their materials are made as those of the signs are
(`generate_war_signs.py`), by one editor and all together; with CATACLYSM_WAR_CUNNING_ANEW set they are made again. `war_cunning_moves.py` has the words that move them.

NOTHING HERE GLOWS (`docs/Skill_Looks.md`, "War") but the short pale flash of powder. The Dagger's traps are told apart by what flies: the wire is a LINE and strikes
one belly, the mine jumps UP and bursts round with smoke, the knife pot throws STRAIGHT knives low and hardly smokes. THE LASH IS DARK AND SMOOTH, without a trail.

HOW LARGE EACH IS: `_Prints`, `_Leather`, `_Bladed`, `_Reeled` and `_Taut` run along their own X, 1000, 400, 400, 400 and 400 cm. `_Knives` and `_Mine` reach 300 cm,
`_Clay` 500 and `_Rut` 700 from their middle. `_Wire` and `_Flay` are made for a body 180 cm high. `CataclysmSkillVisualsWarCunning.cpp` holds these sizes.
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
import war_cunning_moves as moves  # noqa: E402

ALONG, EASE, FULL, NUMBER, OUT, S, SIDE, THICK = (effects.ALONG, effects.EASE, effects.FULL, effects.NUMBER, effects.OUT, effects.S, effects.SIDE, effects.THICK)
on_the_floor = effects.on_the_floor
CHIP, DULL, DUST, EARTH, FADES, IRON, SMOKE, SPARK, STEEL = war.CHIP, war.DULL, war.DUST, war.EARTH, war.FADES, war.IRON, war.SMOKE, war.SPARK, war.STEEL
crumbs, drops, dust, glint, sparks = war.crumbs, war.drops, war.dust, war.glint, war.sparks
PALE, kick = heavy.PALE, heavy.kick

#: Oiled leather, and the narrow sheen on it, which is what is seen of it on a dark floor.
LEATHER, SHEEN = "float3(0.050, 0.034, 0.024)", "float3(0.225, 0.190, 0.155)"
#: Skin torn off with what grows on it, dark on one side and pale on the other.
HIDE = "lerp(float3(0.085, 0.052, 0.038), float3(0.300, 0.215, 0.165), rand(1.0))"
#: Burnt clay.
CLAY = "lerp(float3(0.115, 0.062, 0.040), float3(0.270, 0.160, 0.105), rand(1.0))"
#: The smoke of Smoke Bomb: brown, and as dirty as the sheets of `war_cunning_moves.SMOKE_SKIN`.
BROWN = "lerp(float3(0.060, 0.048, 0.036), float3(0.200, 0.166, 0.126), rand(1.0))"
#: The pale flash of powder.
POWDER = "float3(1.0, 0.86, 0.62)"

#: HOW LONG A POT IS ON ITS WAY from its hole to the enemy it strikes round (`HopsInSeconds` in `CataclysmMinionBodiesWar.cpp`; a test compares them).
HOPS = 0.1

#: TWELVE KNIVES, one for each twelfth of a circle, none quite in its place.
KNIFE = f"({NUMBER} * 0.523599 + sin({NUMBER} * 4.7) * 0.10)"
FLUNG = f"float3(cos({KNIFE}), sin({KNIFE}), 0.0)"
#: FOURTEEN PRINTS, left and right by turns, set down one after another within a third of a second.
STEPS, STEPPED = 14, 0.33
STEP = f"(({NUMBER} + 0.5) / {STEPS}.0)"
FOOT = f"float3({STEP} * 1000.0, (frac({NUMBER} * 0.5) < 0.25 ? -1.0 : 1.0) * 11.0 * {effects.BESIDE}, 0.0)"
IS_DOWN = f"(Particles.Age < {STEP} * {STEPPED} ? 0.0 : 1.0)"
#: THE TURN OF THE BLADED LASH: from the right over the front to the left. Where it begins is told by the game (`User.Strength`, a share of a turn), so that no
#: rut lies on the one before it.
RUTS, TURNS = 110, 0.45
ROUND_AT = f"(({FULL} - {NUMBER} / {RUTS}.0) * 6.2831853)"
CUT_AT = f"float3(cos({ROUND_AT}), sin({ROUND_AT}), 0.0) * (330.0 + 340.0 * frac({NUMBER} / {RUTS}.0 + {FULL} * 0.618))"
#: HOW FAR AN ENEMY THAT IS REELED IN HAS COME, 0 to 1, as `FCataclysmBodySlide` lets it be seen: fast at first and slowing.
COMES = "(1.0 - pow(1.0 - saturate(Particles.Age / 0.22), 2.0))"


def hangs(a: str) -> str:
    """A leather line of 400 cm between two bodies: it sags to the floor while it is slack and is straight when it pulls."""
    return f"float3({a} * 400.0, 0.0, -88.0 * 4.0 * {a} * (1.0 - {a}) * (1.0 - {FULL}))"


def leans(a: str) -> str:
    return f"float3(4.0, 0.0, -3.5 * (1.0 - 2.0 * {a}) * (1.0 - {FULL}))"


def flash(wide: float, at: str, late: float = 0.0, strong: float = 6.0) -> dict:
    """Powder: five frames, pale and not orange."""
    return {"material": "MI_FX_Glow", "burst": 1, "after": late, "life": (0.08, 0.08), "wide": (wide, wide), "tall": (wide * 0.7, wide * 0.7), "at": at,
            "colour": f"{POWDER} * {strong}", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"}


SYSTEMS = {
    # ------------------------------------------------------------------------------------------------ THE DAGGER'S TRAPS
    # A KNIFE POT GOES OFF, 300 cm: twelve knives, straight and level at the height of the hips, there in a sixth of a second; hardly any smoke.
    "NS_War_Knives": {
        "Flash": flash(150.0, on_the_floor("62.0"), HOPS, 5.0),
        "Knives": {"material": STEEL, "burst": 12, "after": HOPS, "life": (0.16, 0.17), "wide": (13, 15), "tall": (72, 84), "at": f"{FLUNG} * 24.0 + " + on_the_floor("66.0"), "speed": f"{FLUNG} * 1650.0",
                   "along": True, "colour": f"{IRON} * 1.5", "alpha": "1.0 - 0.15 * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Air": {"material": STEEL, "burst": 12, "after": HOPS, "life": (0.2, 0.22), "wide": (8, 10), "tall": (190, 230), "at": f"{FLUNG} * 20.0 + " + on_the_floor("66.0"), "speed": f"{FLUNG} * 1050.0",
                "along": True, "colour": DULL, "alpha": "0.6 * (1.0 - {age})", "grow": "1.0 - 0.3 * {age}", "behind": True},
        "Puff": {"material": "MI_FX_Smoke", "burst": 5, "after": HOPS, "life": (0.3, 0.5), "wide": (45, 75), "tall": (40, 65), "at": f"{OUT} * 14.0 + " + on_the_floor("50.0"),
                 "speed": f"{OUT} * (70.0 + rand(60.0)) + float3(0.0, 0.0, 30.0 + rand(30.0))", "drag": 2.0, "tilt": 180, "colour": SMOKE, "alpha": "0.45 * (1.0 - {age})",
                 "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
        "Strike": sparks(14, f"{OUT} * (230.0 + rand(60.0)) + " + on_the_floor("6.0 + rand(60.0)"), f"{OUT} * rand(120.0) + float3(0.0, 0.0, 60.0 + rand(120.0))", after=HOPS + 0.14),
        "Shards": crumbs(8, f"{OUT} * 14.0 + " + on_the_floor("40.0"), f"{OUT} * (80.0 + rand(120.0)) + float3(0.0, 0.0, 120.0 + rand(140.0))", CHIP, (5, 11), after=HOPS),
    },
    # THE MINE, 300 cm: its pot, a model, hops to the hips of the enemy in a tenth of a second and bursts there. A pale flash, iron, dirty smoke.
    "NS_War_Mine": {
        "Flash": flash(330.0, on_the_floor("90.0"), HOPS, 7.0),
        "Light": {"light": 330.0, "burst": 1, "after": HOPS, "life": (0.12, 0.12), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("95.0"), "colour": f"{POWDER} * 16.0",
                  "alpha": "1.0 - {age}", "grow": "1.0 - 0.1 * {age}"},
        "Scraps": crumbs(26, f"{OUT} * 14.0 + " + on_the_floor("88.0"), f"{OUT} * (520.0 + rand(420.0)) + float3(0.0, 0.0, -60.0 + rand(170.0))", CHIP, (6, 15), after=HOPS, life=(0.3, 0.55), spin=1000),
        "Rays": sparks(26, f"{OUT} * 18.0 + " + on_the_floor("90.0"), f"{OUT} * (480.0 + rand(560.0)) + float3(0.0, 0.0, -80.0 + rand(200.0))", after=HOPS),
        "Beaten": dust(20, f"{OUT} * 60.0 + " + on_the_floor("16.0"), f"{OUT} * (680.0 + rand(200.0)) + float3(0.0, 0.0, 10.0 + rand(20.0))", (80, 130), 0.65, after=0.12, colour=PALE),
        "Smoke": {"material": "MI_FX_Smoke", "burst": 9, "after": 0.12, "life": (0.8, 1.5), "wide": (110, 170), "tall": (100, 150), "at": f"{OUT} * rand(50.0) + " + on_the_floor("80.0"),
                  "speed": f"{OUT} * (60.0 + rand(60.0)) + float3(12.0, 5.0, 40.0 + rand(40.0))", "drag": 1.0, "tilt": 180, "colour": SMOKE, "alpha": "0.6 * exp(-3.0 * Particles.Age) * (1.0 - {age})",
                  "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    },
    # A POT LEAVES ITS HOLE for the enemy it strikes round: a crown of earth, and a short trail of dirt the way it went (`User.Strength` 0: straight up, and no trail).
    "NS_War_Hop": {
        "Off": kick(80, 55, on_the_floor("20.0")),
        "Crown": crumbs(14, f"{OUT} * 13.0 + " + on_the_floor("4.0"), f"{OUT} * (50.0 + rand(90.0)) + float3(60.0 * {FULL}, 0.0, 130.0 + rand(170.0))", wide=(5, 12)),
        "Trail": crumbs(16, "float3(14.0, 0.0, 0.0) + " + on_the_floor("6.0"), f"float3((90.0 + rand(270.0)) * {FULL}, (rand(2.0) - 1.0) * 45.0, 90.0 + rand(130.0))", wide=(3, 8)),
        "Puff": dust(6, f"{OUT} * 14.0 + " + on_the_floor("12.0"), f"{OUT} * (40.0 + rand(50.0)) + float3(80.0 * {FULL}, 0.0, 30.0 + rand(30.0))", (35, 60), 0.55),
    },
    # GUT WIRE LETS GO: the wire runs in from both pegs, 150 cm to each side (Y), to the belly in the middle. `User.Strength` 1: the pegs come out with their earth; 0: they hold.
    "NS_War_Wire": {
        "Runs": {"material": STEEL, "burst": 24, "life": (0.16, 0.18), "wide": (5, 6), "tall": (34, 34), "at": f"float3(0.0, {SIDE} * 150.0 * (1.0 - {ALONG}), 0.0) + " + on_the_floor("88.0"),
                 "speed": f"float3(0.0, {SIDE} * -5.0, 0.0)", "follows": True, "along": True, "colour": f"{IRON} * 1.4",
                 "alpha": f"(Particles.Age < {ALONG} * 0.05 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}})", "grow": "1.0 - 0.2 * {age}"},
        "Snaps": glint("float3(0, 0, 0)", 70.0, 0.05),
        "Tufts": crumbs(22, f"float3(0.0, {SIDE} * 150.0, 0.0) + {OUT} * rand(10.0) + " + on_the_floor("4.0"), f"{OUT} * (40.0 + rand(90.0)) + float3(0.0, 0.0, 170.0 + rand(220.0))",
                        follows=True, alpha=f"{FULL} * ({FADES})"),
        "Pegs": crumbs(2, f"float3(0.0, {SIDE} * 150.0, 0.0) + " + on_the_floor("30.0"), f"float3(0.0, {SIDE} * -420.0, 230.0)", CHIP, (6, 7), tall=(32, 34), follows=True, along=True, spin=0,
                       alpha=f"{FULL} * ({FADES})"),
        "Puffs": dust(10, f"float3(0.0, {SIDE} * 150.0, 0.0) + " + on_the_floor("12.0"), f"{OUT} * (70.0 + rand(80.0)) + float3(0.0, 0.0, 24.0 + rand(30.0))", (35, 65), 0.6, follows=True,
                      alpha=f"0.6 * {FULL} * (1.0 - {{age}})"),
    },
    # VANISHING TRAP, 1000 cm along X: nobody is seen, but boot prints are set down one after another, and dust jumps out of each. The prints close again.
    "NS_War_Prints": {
        "Off": kick(120, 70, on_the_floor("26.0"), follows=True, size=THICK),
        "Soles": {"material": "MI_FX_Scorch", "burst": STEPS, "life": (1.5, 1.5), "wide": (15, 16), "tall": (34, 36), "at": FOOT + " + float3(0.0, 0.0, 1.0)", "follows": True, "floor": True,
                  "size": THICK, "colour": "float3(0.030, 0.024, 0.018)", "alpha": f"{IS_DOWN} * ({FADES})", "grow": "1.0 - 0.1 * {age}", "behind": True},
        "Jumps": dust(STEPS * 3, f"float3(frac({NUMBER} / {STEPS}.0) * 1000.0, (rand(2.0) - 1.0) * 14.0 * {effects.BESIDE}, 0.0) + " + on_the_floor("12.0"),
                      "float3(60.0 + rand(120.0), (rand(2.0) - 1.0) * 60.0, 50.0 + rand(90.0))", (40, 75), 0.7, follows=True, size=THICK, colour=PALE, life=(0.55, 0.85),
                      alpha=f"(Particles.Age < frac({NUMBER} / {STEPS}.0) * {STEPPED} ? 0.0 : 0.7) * (1.0 - {{age}})"),
        "Grit": crumbs(STEPS * 3, f"float3(frac({NUMBER} / {STEPS}.0) * 1000.0, 0.0, 0.0) + " + on_the_floor("5.0"), "float3(-60.0 - rand(140.0), (rand(2.0) - 1.0) * 110.0, 130.0 + rand(120.0))",
                       wide=(4, 9), follows=True, size=THICK, life=(0.6, 0.85), alpha=f"(Particles.Age < frac({NUMBER} / {STEPS}.0) * {STEPPED} ? 0.0 : 1.0) * ({FADES})"),
    },
    # SMOKE BOMB'S POT BREAKS, 500 cm: shards, and the front of the smoke, which rolls out low. What stays lying is a model (`LyingSmoke`).
    "NS_War_Clay": {
        "Breaks": kick(110, 80, on_the_floor("24.0"), colour=f"{BROWN} * 1.6"),
        "Shards": crumbs(18, f"{OUT} * 8.0 + " + on_the_floor("8.0"), f"{OUT} * (90.0 + rand(220.0)) + float3(0.0, 0.0, 90.0 + rand(210.0))", CLAY, (5, 13), spin=900),
        "Rolls": {"material": "MI_FX_Smoke", "burst": 26, "life": (0.45, 0.75), "wide": (120, 190), "tall": (50, 78), "at": f"{OUT} * 40.0 + " + on_the_floor("22.0 + rand(8.0)"),
                  "speed": f"{OUT} * (1500.0 + rand(260.0))", "drag": 3.2, "tilt": 12, "colour": BROWN, "alpha": "min(1.0, {age} * 8.0) * 0.55 * (1.0 - {age})", "grow": f"0.4 + 0.8 * {EASE}",
                  "behind": True},
        "Curls": {"material": "MI_FX_Smoke", "burst": 7, "life": (0.5, 0.9), "wide": (70, 110), "tall": (55, 85), "at": f"{OUT} * rand(40.0) + " + on_the_floor("26.0"),
                  "speed": f"{OUT} * (60.0 + rand(120.0)) + float3(0.0, 0.0, 20.0 + rand(30.0))", "drag": 1.6, "tilt": 180, "colour": BROWN, "alpha": "0.5 * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}",
                  "behind": True},
    },
    # ------------------------------------------------------------------------------------------------ THE WHIP
    # EVERY CRACK, 400 cm along X: dark leather in one bow that comes down straight, one hard snap and a puff of dust at the tip. No trail stays.
    "NS_War_Leather": {
        "Sheen": effects.along_a(effects.lash(396.0, 42.0), 44, 396.0, 5.0, 0.07, 0.07, SHEEN, material=STEEL),
        "Lash": effects.along_a(effects.lash(396.0, 42.0), 40, 420.0, 15.0, 0.07, 0.09, LEATHER, material=STEEL, behind=True),
        "Snap": glint("float3(396, 0, 0)", 85.0, 0.07, follows=True, size=THICK),
        "Puff": dust(9, "float3(392.0, 0.0, 0.0)", f"{OUT} * (70.0 + rand(130.0)) + float3(70.0, 0.0, 10.0 + rand(40.0))", (40, 72), 0.7, after=0.07, follows=True, size=THICK, colour=PALE,
                     life=(0.3, 0.55)),
        "Lint": crumbs(6, "float3(390.0, 0.0, 0.0)", f"{OUT} * (60.0 + rand(140.0)) + float3(0.0, 0.0, 40.0 + rand(90.0))", HIDE, (3, 7), after=0.07, follows=True, size=THICK),
    },
    # FLAYING LASH, on the enemy: a strip of hide comes off and flies BACK, along -X, 400 cm and over the shoulder of whoever struck. Dark drops after it.
    "NS_War_Flay": {
        "Rips": glint("float3(-24, 0, 40)", 75.0, follows=True),
        "Strip": {"material": war.DROP, "burst": 3, "life": (0.55, 0.6), "wide": (13, 20), "tall": (54, 84), "at": f"float3(-26.0 - {NUMBER} * 9.0, 0.0, 36.0)",
                  "speed": f"float3(-740.0 - {NUMBER} * 26.0, 46.0 + {NUMBER} * 8.0, 330.0)", "falls": -760, "along": True, "follows": True, "colour": HIDE, "alpha": FADES,
                  "grow": "1.0 - 0.25 * {age}"},
        "Shreds": crumbs(12, "float3(-22.0, (rand(2.0) - 1.0) * 16.0, 28.0 + rand(26.0))", "float3(-180.0 - rand(330.0), (rand(2.0) - 1.0) * 150.0, 120.0 + rand(170.0))", HIDE, (5, 12),
                         follows=True, spin=800),
        "Drops": drops(16, "float3(-20.0, 0.0, 34.0)", "float3(-90.0 - rand(320.0), (rand(2.0) - 1.0) * 120.0, 60.0 + rand(150.0))", follows=True),
        "Shaken": dust(6, "float3(8.0, 0.0, 20.0)", f"{OUT} * (60.0 + rand(90.0)) + float3(0.0, 0.0, 10.0)", (40, 70), 0.5, follows=True),
    },
    # A BLADE BREAKS OFF THE LASH, 400 cm along X: it splits where it was, and one small splinter flies straight to an enemy.
    "NS_War_Bladed": {
        "Breaks": glint("float3(0, 0, 0)", 80.0, follows=True, size=THICK),
        "Halves": crumbs(3, "float3(0.0, 0.0, 0.0)", f"{OUT} * (120.0 + rand(120.0)) + float3(0.0, 0.0, 90.0 + rand(110.0))", CHIP, (9, 15), follows=True, size=THICK, spin=1100),
        "Splinter": {"material": STEEL, "burst": 1, "life": (0.14, 0.14), "wide": (11, 11), "tall": (400, 400), "at": "float3(198.0, 0.0, 0.0)", "speed": "float3(5.0, 0.0, 0.0)", "follows": True,
                     "along": True, "size": f"float2({THICK}, {S})", "colour": f"{IRON} * 1.5", "alpha": effects.HEAD, "grow": "1.0 - 0.2 * {age}"},
        "Sticks": sparks(7, "float3(392.0, 0.0, 0.0)", "float3(-60.0 - rand(150.0), (rand(2.0) - 1.0) * 170.0, 20.0 + rand(130.0))", after=0.06, follows=True, size=THICK),
    },
    # WHIRLWIND OF STEEL, ONE TURN, 700 cm: a curved rut that runs with the blades, sparks and earth out of it. It closes again within two seconds.
    "NS_War_Rut": {
        "Rut": {"material": "MI_FX_Scorch", "burst": RUTS, "life": (1.9, 2.0), "wide": (26, 34), "tall": (26, 34), "at": CUT_AT + " + float3(0.0, 0.0, 1.0)", "follows": True, "floor": True,
                "colour": "float3(0.030, 0.024, 0.018)", "alpha": f"(Particles.Age < {NUMBER} / {RUTS}.0 * {TURNS} ? 0.0 : 1.0) * ({FADES})", "grow": "1.0 - 0.15 * {age}", "behind": True},
        "Sparks": sparks(RUTS // 2, CUT_AT.replace(NUMBER, f"({NUMBER} * 2.0)") + " + " + on_the_floor("4.0"),
                         f"float3(sin({ROUND_AT}), -cos({ROUND_AT}), 0.0)".replace(NUMBER, f"({NUMBER} * 2.0)") + " * (200.0 + rand(380.0)) + float3(0.0, 0.0, 60.0 + rand(190.0))", follows=True,
                         life=(0.62, 0.68), drag=0.8,
                         alpha=f"(Particles.Age < {NUMBER} / {RUTS // 2}.0 * {TURNS} ? 0.0 : 1.0) * saturate(1.0 - (Particles.Age - {NUMBER} / {RUTS // 2}.0 * {TURNS}) / 0.18) * (1.0 - 0.1 * {{age}})"),
        "Earth": crumbs(RUTS // 4, CUT_AT.replace(NUMBER, f"({NUMBER} * 4.0)") + " + " + on_the_floor("5.0"),
                        f"float3(cos({ROUND_AT}), sin({ROUND_AT}), 0.0)".replace(NUMBER, f"({NUMBER} * 4.0)") + " * (40.0 + rand(120.0)) + float3(0.0, 0.0, 150.0 + rand(120.0))", follows=True, wide=(5, 12),
                        life=(0.75, 0.9), alpha=f"(Particles.Age < {NUMBER} / {RUTS // 4}.0 * {TURNS} ? 0.0 : 1.0) * ({FADES})"),
        "Begins": kick(120, 60, "float3(0.0, 0.0, 0.0) + " + on_the_floor("18.0"), follows=True),
    },
    # THE WINCH REELS AN ENEMY IN, 400 cm along X, from where it stood to the winch: the lash is as long as the way it still has, and dust is dragged after its heels.
    "NS_War_Reeled": {
        "Lash": {"material": STEEL, "burst": 40, "life": (0.3, 0.3), "wide": (10, 11), "tall": (30, 30), "at": f"float3({ALONG} * 400.0, 0.0, 6.0 * sin({ALONG} * 3.14159))", "speed": "float3(5.0, 0.0, 0.0)",
                 "follows": True, "along": True, "size": f"float2({THICK}, {S})", "colour": f"{LEATHER} * 1.4", "alpha": f"({ALONG} > {COMES} ? 1.0 : 0.0) * (1.0 - 0.1 * {{age}})", "grow": "1.0 - 0.1 * {age}"},
        "Bites": glint("float3(0, 0, 10)", 75.0, follows=True, size=THICK),
        "Heels": dust(20, f"float3({ALONG} * 380.0, (rand(2.0) - 1.0) * 14.0 * {effects.BESIDE}, 0.0) + " + on_the_floor("12.0"), "float3(70.0 + rand(130.0), (rand(2.0) - 1.0) * 40.0, 14.0 + rand(30.0))",
                      (45, 80), 0.65, follows=True, size=THICK, colour=PALE, alpha=f"({ALONG} > {COMES} ? 0.0 : 0.65) * (1.0 - {{age}})"),
        "Earth": crumbs(16, f"float3({ALONG} * 380.0, {SIDE} * 13.0 * {effects.BESIDE}, 0.0) + " + on_the_floor("5.0"), f"float3(60.0 + rand(150.0), {SIDE} * rand(110.0), 110.0 + rand(140.0))", follows=True,
                        size=THICK, alpha=f"({ALONG} > {COMES} ? 0.0 : 1.0) * ({FADES})"),
        "Holds": glint("float3(396, 0, 0)", 95.0, 0.22, follows=True, size=THICK),
    },
    # TIED TO ANOTHER, 400 cm along X, for as long as the tie holds: leather that sags to the floor while it is slack. `User.Strength`: how taut it is.
    "NS_War_Taut": {
        "Lash": {"material": STEEL, "rate": 110, "life": (0.4, 0.42), "wide": (12, 13), "tall": (30, 30), "at": hangs(ALONG), "speed": leans(ALONG), "follows": True, "along": True,
                 "size": f"float2({THICK}, {S})", "colour": f"{LEATHER} * 1.4", "alpha": "min(1.0, {age} * 5.0) * (1.0 - pow({age}, 4.0))", "grow": "1.01 - 0.02 * {age}"},
        "Sheen": {"material": STEEL, "rate": 80, "life": (0.4, 0.42), "wide": (3, 4), "tall": (34, 34), "at": hangs(ALONG) + " + float3(0.0, 0.0, 3.0)", "speed": leans(ALONG), "follows": True, "along": True,
                  "size": f"float2({THICK}, {S})", "colour": f"{SHEEN} * (0.5 + 0.8 * {FULL})", "alpha": "min(1.0, {age} * 5.0) * (1.0 - pow({age}, 4.0))", "grow": "1.01 - 0.02 * {age}"},
        # AS IT PULLS, dust springs off it along its whole length.
        "Springs": dust(1, hangs(ALONG), "float3(0.0, (rand(2.0) - 1.0) * 30.0, 20.0 - rand(50.0))", (14, 26), follows=True, size=THICK, falls=-120, drag=0.8, life=(0.3, 0.5),
                        alpha=f"0.8 * pow({FULL}, 6.0) * (1.0 - {{age}})") | {"rate": 30},
    },
}
# A STREAM HAS NO BURST.
del SYSTEMS["NS_War_Taut"]["Springs"]["burst"]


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
    unreal.log(f"Built {len(moves.ALL)} materials for {sum(len(models) for models, *_ in moves.ALL.values())} models of what War's Dagger and Whip hold, throw and tie.")


#: NO LEAVES: a simulated cloud drawn small becomes fewer, larger pictures (`generate_skill_effects.massed`).
SYSTEMS = effects.without_leaves(SYSTEMS)


def build() -> None:
    needed = [f"{signs.MODELS}/SM_War_{each}" for models, *_ in moves.ALL.values() for each in models] + [f"{signs.fx.MATERIALS}/M_War_{name}" for name in moves.ALL]
    # ONE OF SEVERAL EDITORS makes them, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`).
    if (os.environ.get("CATACLYSM_WAR_CUNNING_ANEW") or not all(unreal.EditorAssetLibrary.does_asset_exist(path) for path in needed)) and effects.claim("WarCunningGear"):
        gear()
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's Dagger and Whip raised {type(error).__name__}: {error}")
        sys.exit(1)
