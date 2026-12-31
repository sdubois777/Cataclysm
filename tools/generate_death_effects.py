"""Build the parts of Death's signs that are sprites, and the effects of Death's skills. Inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_effects.py

NOT RUN YET (2026-12-23). It runs after `tools/generate_effect_materials.py` and builds with the class of `tools/generate_skill_effects.py`, which says
what each word of an emitter means. It builds what has no file: to build one anew, remove its `.uasset` and run it again.

DEATH HAS NO FIRE, NO SPARK AND NO FLASH. So nothing here begins white and nothing glows, but the pale breath and the smallest lights. What is
thrown is dry and heavy and lies where it fell. Everything still begins hard, in its first tenth of a second, or it would not look like a blow.

THE COLOURS ARE OUR OWN: Death's two in `game/Data/ElementVisuals.csv` are an ice blue and a near black. Only the breath takes the ice blue.

NS_Death_Poison, NS_Death_Blood and NS_Death_Rime_Off are made for a body 180 cm high, have their middle at the body's middle. The first two play until the game stops
them, the blood only while its enemy walks, which the game says by starting and stopping it. NS_Death_Breath runs 400 cm along its own X, from the
enemy to the user. The sizes of the skills' own are said beside each. NS_Death_Earth throws black earth 100 cm wide out of the floor. NS_Death_Burst reaches 100 cm from its middle.
"""
from __future__ import annotations

import pathlib
import re
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402

ALONG, EASE, ICE, NUMBER, OUT, S, THICK = (effects.ALONG, effects.EASE, effects.FIRE, effects.NUMBER, effects.OUT, effects.S, effects.THICK)

#: OUR OWN INSTANCES of `M_FX_Sprite`: the shape, the noise, and what differs from its defaults. All of them cover what is behind them.
DROP, BREATH, EDGE, DUSTY, CHIP, TORN = "MI_Death_Drop", "MI_Death_Breath", "MI_Death_Edge", "MI_Death_Dust", "MI_Death_Chip", "MI_Death_Torn"
#: ONE SPLINTER OF BONE THAT FLIES: always the same picture (`tools/generate_lit_effect_materials.py`), where a chip takes one of sixteen at each birth.
FLYING_BONE = "MI_Death_Bone"
#: A THIN TRAIL OF DUST BEHIND SOMETHING FAST, drawn out three to six times as long as it is wide: the soft grey spot that Death's dust was until
#: 2026-12-30. A simulated puff drawn out so far is a rope of lumps (seen in the game's pictures of that day: the Scythe's arc, the Spear's stab, the
#: Wand's bolt).
WISP = "MI_Death_Wisp"
INSTANCES = {
    # A DROP IS DULL: the ember's shape without its heat.
    DROP: ("T_FX_Ember", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 0.3, "Heat": 0.5, "Cover": 1.0, "FadeNear": 1.0}),
    # THIN BREATH, torn into strings by the noise and never a cloud.
    BREATH: ("T_FX_Soft", "T_FX_Streaks", {"NoiseScale": 0.8, "NoiseSpeed": 0.5, "NoiseAmount": 0.9, "Wobble": 0.3, "Softness": 0.5, "Heat": 0.8,
                                           "Cover": 0.55}),
    # A COLD EDGE: the shape of the other types' strokes, without the heat that turns those white in the middle.
    # DEATH'S DUST AND ITS CHIP OF BONE OR RIME (`DUSTY`, `CHIP`) are instances of `M_FX_Lit` since 2026-12-30: `tools/generate_lit_effect_materials.py`.
    WISP: ("T_FX_Soft", "T_FX_Noise", {"NoiseScale": 0.7, "NoiseSpeed": 0.2, "NoiseAmount": 0.35, "Wobble": 0.25, "Softness": 1.0, "Heat": 0.5, "Cover": 0.8,
                                       "Falloff": 1.7}),
    # BLACK EARTH THAT LIES OPEN for a moment. It has no light in it, unlike the shared burnt place.
    TORN: ("T_FX_Scorch", "T_FX_Noise", {"NoiseAmount": 0.4, "NoiseSpeed": 0.0, "Wobble": 0.0, "Softness": 0.3, "Heat": 0.3, "Cover": 0.95, "FadeNear": 0.5}),
    EDGE: ("T_FX_Comet", "T_FX_Streaks", {"NoiseSpeed": 1.6, "NoiseAmount": 0.75, "Wobble": 0.05, "Softness": 0.2, "Heat": 1.3, "Cover": 0.8,
                                          "Slide": 1.0}),
}

GREEN = "lerp(float3(0.055, 0.100, 0.022), float3(0.130, 0.210, 0.050), rand(1.0))"
BLACK_BLOOD = "float3(0.010, 0.007, 0.007)"
EARTH = "lerp(float3(0.012, 0.009, 0.007), float3(0.050, 0.039, 0.029), rand(1.0))"
#: Dry dust, darker and lighter mixed, so that some of it is seen on every floor.
#: BLACK, with some grey among them, so that they are seen against the dark floor.
FEATHER = "lerp(float3(0.006, 0.006, 0.008), float3(0.105, 0.108, 0.115), pow(rand(1.0), 2.0))"
DUST = "lerp(float3(0.050, 0.047, 0.043), float3(0.230, 0.212, 0.180), rand(1.0))"
#: LIGHTER THAN A BONE IS, because what gives its own colour is seen darker in a lit room than what the room lights.
BONE = "lerp(float3(0.300, 0.245, 0.150), float3(0.700, 0.590, 0.400), rand(1.0))"
#: Dirty white, as in `generate_death_signs.py`: no ice blue, and never pure white.
RIME = "lerp(float3(0.130, 0.128, 0.118), float3(0.360, 0.365, 0.350), rand(1.0))"
#: The light of a cold edge: pale ice, never white.
COLD = f"({ICE} * 0.85 + 0.12)"
#: How long a minion is pulled together before it flies apart.
PULLED = 0.16
#: How far a burst throws in each direction, from a third to the whole: a round ring of equal pieces looked like feathers laid out.
UNEVEN = f"(0.66 + 0.34 * sin({effects.ROUND} * 3.0 + 1.0) * cos({effects.ROUND} * 2.0))"




def edge(reach: float, half: float, run: float, fades: float, wide: float, colour: str = COLD, count: int = 24, lift: float = 0.0, **more) -> dict:
    """The other types' sweep, thin and cold: strokes side by side on an arc that appear from the right to the left."""
    return effects.sweep(reach, half, run, fades, wide, colour, count, lift, **more) | {"material": EDGE}


def upright(spec: dict, rises: bool = False) -> dict:
    """An arc that stands on its edge before the user, and not level round them: the blade falls, or rises."""
    turned = {}
    for key in ("at", "speed"):
        ahead, aside, _ = re.fullmatch(r"float3\((.*), ([^,]*sin\(.*|-cos\(.*), (.*)\)(?: \* 5\.0)?", spec[key]).groups()
        aside = f"-({aside})" if rises else aside
        turned[key] = f"float3({ahead}, 0.0, {aside})" + (" * 5.0" if key == "speed" else "")
    return spec | turned


def dust(burst: int, life: tuple, wide: tuple, at: str, speed: str, alpha: str, **more) -> dict:
    """Dry grave dust. It slows down, sinks and is gone; it never rises like smoke."""
    return {"material": DUSTY, "burst": burst, "life": life, "wide": wide, "tall": (wide[0] * 0.75, wide[1] * 0.75), "at": at, "speed": speed,
            "tilt": 180, "colour": DUST, "alpha": alpha, "grow": f"0.4 + 0.7 * {EASE}", "behind": True} | more


def earth(burst: int, life: tuple, at: str, speed: str, **more) -> dict:
    """Crumbs of black earth, thrown and falling."""
    return {"material": "MI_FX_Chunk", "burst": burst, "life": life, "wide": (5, 13), "tall": (6, 16), "at": at, "speed": speed, "falls": -980, "drag": 0.3,
            "tilt": 180, "spin": 420, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"} | more


def widened(half: float, run: float, count: int, ends: bool) -> dict:
    """What a strike draws that an enchantment or a node has widened, as far as 250 cm."""
    most = min(half, 3.0)
    return {
        "Edge": edge(236.0, half, run, 0.14, 15.0, count=count, ends=ends),
        "Shade": edge(212.0, half, run, 0.2, 58.0, "float3(0.050, 0.050, 0.052)", count, behind=True, ends=ends),
        "Dust": effects.rising(effects.torn(count, 215.0, most, run, 45.0, 170.0, material=DUSTY, life=(0.35, 0.7), wide=(38, 66), tall=(34, 56),
                                            drag=2.5, falls=-150, colour=DUST, alpha="0.55 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True), "rand(20.0)"),
    }


def swath(burst: int, half: float, run: float, nearest: float, farthest: float, high: str, speed: str, **more) -> dict:
    """What lies all over a swing's whole field, not only at its edge, and comes as the blade passes: from the right to the left."""
    share = f"frac({NUMBER} * 0.618034)"
    turn, far = f"((0.5 - {share}) * {2 * half:.4f})", f"({nearest} + {farthest - nearest} * sqrt(frac({NUMBER} * 0.754878)))"
    way = f"float3(sin({turn}), -cos({turn}), 0.0)"
    return {"burst": burst, "follows": True, "at": f"float3(cos({turn}), sin({turn}), 0.0) * {far} + " + effects.on_the_floor(high),
            "speed": speed.replace("WAY", way)} | more | {"alpha": f"(Particles.Age < {share} * {run} ? 0.0 : 1.0) * ({more['alpha']})"}


def torn_at(joint: int) -> dict:
    """The floor where one of a bone row's four joints comes out: black earth that lies open, crumbs, and a little dust."""
    after, place = 0.045 * joint, f"float3({133.3 * joint:.1f}, 0.0, 0.0)"
    return {
        "Open": {"material": TORN, "burst": 2, "after": after, "life": (1.3, 1.7), "wide": (52, 84), "tall": (40, 66), "size": THICK,
                 "at": f"{place} + float3((rand(2.0) - 1.0) * 14.0, (rand(2.0) - 1.0) * 10.0, 1.0)", "floor": True, "tilt": 180, "colour": EARTH,
                 "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
        "Crumbs": earth(11, (0.4, 0.7), f"{place} + {OUT} * rand(14.0) + " + effects.on_the_floor("5.0"),
                        f"{OUT} * (40.0 + rand(90.0)) + float3(0.0, 0.0, 140.0 + rand(170.0))", after=after, size=THICK),
        "Dust": dust(3, (0.45, 0.8), (50, 80), f"{place} + {OUT} * 14.0 + " + effects.on_the_floor("14.0"), f"{OUT} * 70.0 + float3(0.0, 0.0, 20.0)", "0.5 * (1.0 - {age})",
                     after=after, drag=3.0, size=THICK),
    }


def breath(after: float, side: str, up: str) -> dict:
    """One strand of the breath. IT ARRIVES: 800 cm a second over half a second are the 400 cm of its way. It crosses the others, which looks as if it wound."""
    return {"material": BREATH, "burst": 5, "after": after, "life": (0.5, 0.5), "wide": (14, 24), "tall": (80, 135),
            "at": f"float3({ALONG} * -30.0, {side} * 24.0, {up} * 16.0 + 8.0)", "speed": f"float3(800.0, {side} * -58.0, {up} * -36.0)", "follows": True, "along": True,
            "size": f"float2({THICK}, {THICK})", "colour": f"{ICE} * 0.5 + 0.22", "alpha": "min(1.0, {age} * 7.0) * (1.0 - 0.6 * {age})", "grow": "1.0 - 0.45 * {age}"}


#: Four strands, one after another.
BREATHES = {f"Breath{number}": breath(0.045 * number, side, up) for number, (side, up) in enumerate((("1.0", "0.3"), ("-1.0", "1.0"), ("0.6", "-1.0"), ("-0.7", "-0.4")))}
#: Dead straw: grey with a little yellow left in it.
STRAW = "lerp(float3(0.085, 0.078, 0.060), float3(0.230, 0.212, 0.165), rand(1.0))"
#: Half of Grim Swath's angle of 160 degrees, and how long its blade takes: `FCataclysmDeathGraves::MowsInSeconds`.
MOWN_HALF, MOWN_RUN = 1.3963, 0.12
#: Straight out from the middle, for what `swath` lays over a field: the same turn as that gives each piece.
AHEAD = f"float3(cos((0.5 - frac({NUMBER} * 0.618034)) * {2 * MOWN_HALF:.4f}), sin((0.5 - frac({NUMBER} * 0.618034)) * {2 * MOWN_HALF:.4f}), 0.0)"

#: WHAT A FAST BLOW OR SHOT LEAVES FOR A MOMENT, so that it is seen from the game's camera: clearly lighter than the floor.
TRAIL = "lerp(float3(0.360, 0.345, 0.310), float3(0.620, 0.600, 0.540), rand(1.0))"

SYSTEMS = {
    # THE DAGGER'S. The basic cut is made for 150 cm, as the others are, and level, because the game turns it half round for a cut from the left.
    "NS_Death_Cut": {
        "Edge": effects.CUT["Edge"] | {"material": EDGE, "wide": (9, 9), "colour": f"{COLD} * 1.3"},
        "Shade": effects.CUT["Heat"] | {"material": EDGE, "wide": (30, 30), "colour": "float3(0.055, 0.055, 0.058)"},
        "Dust": dust(15, (0.35, 0.65), (18, 32), effects.CUT_AT, "float3(rand(30.0), (rand(2.0) - 1.0) * 40.0, 0.0)", "0.6 * (1.0 - {age})",
                     follows=True, falls=-160),
    },
    "NS_Death_Nick": {
        "Line": {"material": EDGE, "burst": 1, "life": (0.16, 0.16), "wide": (9, 9), "tall": (105, 105), "at": "float3(-12.0, 0.0, 28.0)",
                 "speed": "float3(0.0, 4.0, 2.6)", "follows": True, "along": True, "colour": f"{COLD} * 1.2", "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
        "Dust": dust(6, (0.4, 0.75), (30, 52), f"{OUT} * 14.0 + float3(-14.0, 0.0, 30.0)", f"{OUT} * 45.0", "0.65 * (1.0 - {age})", drag=1.5, falls=-190),
        "Grains": {"material": DROP, "burst": 12, "life": (0.35, 0.6), "wide": (3, 6), "tall": (4, 8), "at": f"{OUT} * 13.0 + float3(-12.0, 0.0, 22.0 + rand(24.0))",
                   "speed": f"{OUT} * (30.0 + rand(80.0)) + float3(0.0, 0.0, rand(60.0))", "falls": -760, "tilt": 180, "colour": DUST,
                   "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # WHAT THE GHOST OF A BLADE DOES to an enemy some time after the blow it repeats: one long thin cut THROUGH THE MIDDLE of a body 180 cm high, from
    # low on one side to high on the other, and dry dust along it. X is the side the user stands on, so the line lies across that.
    "NS_Death_Phantom": {
        "Line": {"material": EDGE, "burst": 2, "life": (0.22, 0.26), "wide": (9, 9), "tall": (215, 215), "at": "float3(24.0, 0.0, 6.0)",
                 "speed": "float3(0.0, 6.0, 4.4)", "follows": True, "along": True, "colour": f"{COLD} * 1.25", "alpha": "1.0 - {age}", "grow": "1.0 - 0.35 * {age}"},
        "Dust": dust(9, (0.4, 0.75), (24, 42), f"float3(22.0, 0.0, 6.0) + float3(0.0, 0.81, 0.59) * (frac({NUMBER} * 0.618034) - 0.5) * 170.0",
                     f"float3(30.0 + rand(30.0), 0.0, 0.0) + {OUT} * 22.0", "0.6 * (1.0 - {age})", drag=1.5, falls=-170),
    },
    # GRAVEPOINT, for a body 180 cm high, X the way the blade went in: a thin line, and earth runs back out along it.
    "NS_Death_Thrust": {
        "Line": {"material": EDGE, "burst": 1, "life": (0.2, 0.2), "wide": (12, 12), "tall": (125, 125), "at": "float3(-52.0, 0.0, 8.0)",
                 "speed": "float3(4.0, 0.0, 2.2)", "follows": True, "along": True, "colour": f"{COLD} * 1.4", "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
        "Spurt": earth(24, (0.35, 0.65), "float3(-26.0, (rand(2.0) - 1.0) * 7.0, 16.0)",
                       "float3(-70.0 - rand(150.0), (rand(2.0) - 1.0) * 70.0, 20.0 + rand(120.0))", follows=True),
        "Dust": dust(6, (0.4, 0.8), (34, 58), "float3(-28.0, 0.0, 14.0)", "float3(-90.0 - rand(80.0), (rand(2.0) - 1.0) * 60.0, 10.0)", "0.6 * (1.0 - {age})",
                     drag=2.5, falls=-120, follows=True),
    },
    # AND FROM BEHIND it bursts out of the chest, on the far side.
    "NS_Death_Through": {
        "Burst": earth(46, (0.45, 0.8), "float3(22.0, (rand(2.0) - 1.0) * 10.0, 26.0 + rand(12.0))",
                       "float3(190.0 + rand(290.0), (rand(2.0) - 1.0) * 130.0, 60.0 + rand(190.0))", follows=True, wide=(6, 16), tall=(7, 21)),
        "Dust": dust(11, (0.5, 1.0), (55, 95), "float3(24.0, 0.0, 28.0)", "float3(240.0 + rand(190.0), (rand(2.0) - 1.0) * 110.0, 20.0 + rand(50.0))",
                     "0.7 * (1.0 - {age})", drag=3.0, falls=-90, follows=True, colour=f"{DUST} * 0.6"),
    },
    # THE WOUND, whose middle is at the wound and whose X points to the user. It runs until the game stops it, and what ran out lies there.
    "NS_Death_Grave": {
        "Runs": {"material": "MI_FX_Chunk", "rate": 26, "life": (0.42, 0.55), "wide": (4, 9), "tall": (5, 12), "at": "float3(4.0 + rand(5.0), (rand(2.0) - 1.0) * 5.0, rand(8.0))",
                 "speed": "float3(12.0 + rand(26.0), (rand(2.0) - 1.0) * 12.0, 0.0)", "falls": -760, "follows": True, "tilt": 180, "spin": 200, "colour": EARTH,
                 "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.15 * {age}"},
        "Heap": {"material": DROP, "rate": 7, "life": (1.6, 2.4), "wide": (9, 20), "tall": (8, 17), "at": f"{OUT} * rand(16.0) + float3(16.0, 0.0, 1.0)", "floor": True,
                 "tilt": 180, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    # A SECOND ONE BESIDE IT, for a stab that was made twice.
    "NS_Death_Grave_Beside": {
        "Runs": {"material": "MI_FX_Chunk", "rate": 26, "life": (0.42, 0.55), "wide": (4, 9), "tall": (5, 12),
                 "at": "float3(3.0 + rand(5.0), 17.0 + (rand(2.0) - 1.0) * 5.0, -9.0 + rand(8.0))", "speed": "float3(12.0 + rand(26.0), (rand(2.0) - 1.0) * 12.0, 0.0)",
                 "falls": -760, "follows": True, "tilt": 180, "spin": 200, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.15 * {age}"},
        "Line": {"material": EDGE, "rate": 1.2, "life": (0.3, 0.3), "wide": (6, 6), "tall": (24, 24), "at": "float3(6.0, 17.0, -2.0)", "speed": "float3(0.0, 0.6, 3.0)",
                 "follows": True, "along": True, "colour": f"{COLD} * 0.6", "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.2 * {age}"},
    },
    # GRAVE SHROUD'S BREATH, 400 cm: dust puffs out from under the hem along the floor and comes to rest where the last enemy may stand.
    "NS_Death_Hem": {
        "Puffs": dust(34, (0.7, 1.05), (70, 120), f"{OUT} * 45.0 + " + effects.on_the_floor("20.0"),
                      f"{OUT} * (830.0 + rand(260.0)) + float3(0.0, 0.0, 6.0 + rand(16.0))", "0.5 * (1.0 - {age})", drag=2.8),
        "Rim": dust(40, (0.5, 0.8), (44, 74), f"{OUT} * (376.0 + rand(20.0)) + " + effects.on_the_floor("12.0"), f"{OUT} * 22.0", "0.55 * sin({age} * 3.14159)",
                    after=0.28),
        "Grit": {"material": DROP, "burst": 30, "life": (0.5, 0.8), "wide": (3, 6), "tall": (5, 9), "at": f"{OUT} * 50.0 + " + effects.on_the_floor("5.0"),
                 "speed": f"{OUT} * (560.0 + rand(540.0)) + float3(0.0, 0.0, 20.0 + rand(60.0))", "drag": 2.6, "falls": -160, "tilt": 180, "colour": DUST,
                 "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
    },
    # REAPING HOUR'S EDGE, 800 cm: as the hands stop, dust jumps up all along it, once.
    "NS_Death_Hour_Edge": {
        "Jumps": dust(96, (0.45, 0.8), (46, 80), f"{OUT} * (776.0 + rand(24.0)) + " + effects.on_the_floor("10.0"),
                      f"{OUT} * 12.0 + float3(0.0, 0.0, 50.0 + rand(60.0))", "0.6 * (1.0 - {age})", drag=2.2, falls=-140),
        "Line": edge(788.0, 3.1416, 0.06, 0.16, 9.0, f"{COLD} * 0.5", 72, ends=False),
    },
    # AND ON EACH ENEMY the shadow's cut comes up through it from the floor.
    "NS_Death_Reaped": {
        "Line": {"material": EDGE, "burst": 1, "life": (0.24, 0.24), "wide": (15, 15), "tall": (215, 215), "at": "float3(0.0, 0.0, -4.0)",
                 "speed": "float3(0.0, 1.1, 5.0)", "follows": True, "along": True, "colour": f"{COLD} * 1.5", "alpha": "1.0 - {age}", "grow": "1.0 - 0.25 * {age}"},
        "Dust": dust(9, (0.5, 0.95), (40, 68), f"{OUT} * 16.0 + float3(0.0, 0.0, -40.0 + rand(90.0))", f"{OUT} * 60.0", "0.6 * (1.0 - {age})", drag=1.8, falls=-170),
    },
    # VEILSTEP'S HEM, 200 cm: a thin cold line low over the floor and the dust it sweeps up.
    "NS_Death_Hemline": {
        "Line": edge(190.0, 3.1416, 0.07, 0.14, 8.0, f"{COLD} * 0.8", 40, ends=False) | {
            "at": effects.sweep(190.0, 3.1416, 0.07, 0.14, 8.0, COLD, 40, ends=False)["at"] + " + float3(0.0, 0.0, 26.0 - User.Floor / " + S + ")"},
        "Dust": dust(26, (0.45, 0.8), (50, 84), f"{OUT} * 90.0 + " + effects.on_the_floor("14.0"), f"{OUT} * (260.0 + rand(70.0)) + float3(0.0, 0.0, rand(16.0))",
                     "0.6 * (1.0 - {age})", drag=2.7),
    },
    # THE WRAITH KNIFE'S WAKE, 100 cm to each side of it, for as long as it flies. In its own space, so that it streams back from the knife.
    "NS_Death_Wake": {
        "Strings": {"material": BREATH, "rate": 70, "life": (0.16, 0.3), "wide": (9, 20), "tall": (80, 150),
                    "at": "float3(-10.0 - rand(30.0), (rand(2.0) - 1.0) * (10.0 + rand(76.0)), (rand(2.0) - 1.0) * 12.0)",
                    "speed": "float3(-420.0 - rand(260.0), 0.0, 0.0)", "follows": True, "along": True, "colour": f"{ICE} * 0.5 + 0.16",
                    "alpha": "0.8 * (1.0 - {age}) * min(1.0, {age} * 6.0)", "grow": "1.0 - 0.4 * {age}"},
        "Light": {"light": 170.0, "rate": 5, "life": (0.3, 0.3), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "follows": True,
                  "colour": f"{ICE} * 3.0", "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    },
    # WHERE IT PASSED THROUGH A BODY: the soul is torn loose, along X.
    "NS_Death_Loose": {
        "Breath": {"material": BREATH, "burst": 9, "life": (0.3, 0.5), "wide": (13, 24), "tall": (70, 120),
                   "at": "float3(-14.0, (rand(2.0) - 1.0) * 16.0, -10.0 + rand(60.0))", "speed": "float3(210.0 + rand(190.0), (rand(2.0) - 1.0) * 30.0, 30.0 + rand(40.0))",
                   "drag": 2.4, "follows": True, "along": True, "colour": f"{ICE} * 0.5 + 0.2", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
        "Line": {"material": EDGE, "burst": 1, "life": (0.16, 0.16), "wide": (10, 10), "tall": (150, 150), "at": "float3(0.0, 0.0, 18.0)", "speed": "float3(5.0, 0.0, 0.0)",
                 "follows": True, "along": True, "colour": f"{COLD} * 1.1", "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
    },
    # A BLADE FLIES BACK to the hand along X, 400 cm, and leaves a thin line of dust in the air.
    "NS_Death_Flies": {
        "Blade": {"material": EDGE, "burst": 1, "life": (0.26, 0.26), "wide": (13, 13), "tall": (90, 90), "at": "float3(30.0, 0.0, 0.0)", "speed": "float3(1400.0, 0.0, 0.0)",
                  "follows": True, "along": True, "size": THICK, "colour": f"{COLD} * 1.4", "alpha": "1.0 - 0.2 * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(14, (0.4, 0.7), (20, 34), f"float3({ALONG} * 380.0, 0.0, 0.0)", "float3(60.0, (rand(2.0) - 1.0) * 20.0, 0.0)",
                     f"(Particles.Age < {ALONG} * 0.26 ? 0.0 : 0.5) * (1.0 - {{age}})", falls=-90, follows=True, size=THICK),
    },
    # THE GREATAXE'S. The basic swing is made for 240 cm: a wide dull grey arc with a thin cold edge, and dry dust that falls out of it.
    "NS_Death_Hew": {
        "Shade": edge(176.0, 1.05, 0.07, 0.13, 74.0, "float3(0.052, 0.052, 0.055)", 30, behind=True),
        "Edge": edge(210.0, 1.05, 0.07, 0.1, 12.0, f"{COLD} * 1.2", 34),
        "Dust": effects.rising(effects.torn(18, 190.0, 1.0, 0.07, 40.0, 190.0, material=DUSTY, life=(0.4, 0.75), wide=(34, 60), tall=(28, 50), drag=2.4,
                                            falls=-170, tilt=180, colour=DUST, alpha="0.6 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True), "rand(20.0)"),
    },
    # DEATH RATTLE, 500 cm: grey rime creeps over the floor from the middle to the edge, and dry powder jumps up along that.
    "NS_Death_Rattle": {
        "Creeps": dust(54, (0.6, 0.95), (70, 120), f"{OUT} * (40.0 + rand(60.0)) + " + effects.on_the_floor("9.0"), f"{OUT} * (980.0 + rand(420.0))",
                       "0.45 * (1.0 - {age})", drag=2.7, colour=RIME),
        "Crust": {"material": DROP, "burst": 90, "life": (0.9, 1.5), "wide": (8, 20), "tall": (6, 15), "at": f"{OUT} * (60.0 + rand(425.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": RIME, "alpha": "0.8 * min(1.0, {age} * 9.0) * (1.0 - {age} * {age} * {age})", "grow": f"0.4 + 0.6 * {EASE}",
                  "behind": True},
        "Rim": dust(44, (0.45, 0.7), (40, 66), f"{OUT} * (472.0 + rand(24.0)) + " + effects.on_the_floor("8.0"), f"{OUT} * 10.0 + float3(0.0, 0.0, 30.0 + rand(40.0))",
                    "0.5 * sin({age} * 3.14159)", colour=RIME, after=0.24, falls=-120),
    },
    # AN ENEMY IS DRAGGED along X, 200 cm: two furrows of dust behind its heels.
    "NS_Death_Drag": {
        "Heels": dust(18, (0.35, 0.65), (34, 58), f"float3({ALONG} * 190.0, (rand(1.0) > 0.5 ? 13.0 : -13.0), 0.0) + " + effects.on_the_floor("9.0"),
                      "float3(-60.0 - rand(60.0), (rand(2.0) - 1.0) * 30.0, 20.0 + rand(30.0))", "0.6 * (1.0 - {age})", follows=True, drag=2.0, falls=-90, size=THICK),
        "Grit": earth(16, (0.3, 0.5), f"float3({ALONG} * 190.0, (rand(2.0) - 1.0) * 18.0, 0.0) + " + effects.on_the_floor("5.0"),
                      "float3(-40.0 - rand(120.0), (rand(2.0) - 1.0) * 70.0, 70.0 + rand(110.0))", follows=True, wide=(3, 7), tall=(3, 8), size=THICK),
    },
    # AN ENEMY DIED UNDER THE RATTLE: its body crumbles from the top down, and what rises there comes out of its dust. For a body 180 cm high.
    "NS_Death_Crumble": {
        "Falls": dust(30, (0.5, 0.95), (40, 72), f"{OUT} * rand(22.0) + float3(0.0, 0.0, -80.0 + 165.0 * {ALONG})", f"{OUT} * rand(28.0)", "0.75 * (1.0 - {age})",
                      drag=0.8, falls=-330),
        "Bits": {"material": CHIP, "burst": 34, "life": (0.5, 0.85), "wide": (3, 8), "tall": (5, 14), "at": f"{OUT} * rand(20.0) + float3(0.0, 0.0, -75.0 + 155.0 * {ALONG})",
                 "speed": f"{OUT} * (15.0 + rand(50.0)) + float3(0.0, 0.0, rand(40.0))", "falls": -700, "tilt": 180, "spin": 300, "colour": BONE,
                 "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # GRIM SWATH, 400 cm: the blade goes low through the grass from the right to the left, and what it cut falls the same way.
    "NS_Death_Swath": {
        "Edge": edge(378.0, MOWN_HALF, MOWN_RUN, 0.12, 14.0, f"{COLD} * 1.2", 48) | {
            "at": effects.sweep(378.0, MOWN_HALF, MOWN_RUN, 0.12, 14.0, COLD, 48)["at"] + f" + float3(0.0, 0.0, 20.0 - User.Floor / {S})"},
        "Shade": edge(320.0, MOWN_HALF, MOWN_RUN, 0.16, 92.0, "float3(0.044, 0.044, 0.046)", 44, behind=True) | {
            "at": effects.sweep(320.0, MOWN_HALF, MOWN_RUN, 0.16, 92.0, COLD, 44)["at"] + f" + float3(0.0, 0.0, 16.0 - User.Floor / {S})"},
        "Stalks": swath(110, MOWN_HALF, MOWN_RUN, 60.0, 385.0, "24.0 + rand(26.0)", "WAY * (70.0 + rand(210.0)) + float3(0.0, 0.0, 50.0 + rand(120.0))", material=DROP,
                        life=(0.55, 0.95), wide=(1.6, 3.0), tall=(18, 40), falls=-430, drag=0.9, tilt=180, spin=260, colour=STRAW, alpha="1.0 - {age} * {age} * {age} * {age}",
                        grow="1.0 - 0.1 * {age}"),
        "Dust": swath(24, MOWN_HALF, MOWN_RUN, 80.0, 380.0, "14.0", "WAY * (90.0 + rand(120.0)) + float3(0.0, 0.0, 15.0 + rand(30.0))", material=DUSTY,
                      life=(0.5, 0.9), wide=(60, 105), tall=(44, 78), drag=2.4, tilt=180, colour=DUST, alpha="0.5 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True),
    },
    # GRIM SWATH GOING ON AS A WAVE, 500 cm: one short piece of its low curved edge. THE GAME PLAYS IT AGAIN each few hundredths of a second where the
    # edge has come to by then, so that it is seen where it strikes, however far that is.
    "NS_Death_Wave_Line": {
        "Dust": swath(26, MOWN_HALF, 0.02, 470.0, 495.0, "9.0", f"{AHEAD} * (120.0 + rand(120.0)) + float3(0.0, 0.0, 12.0 + rand(26.0))", material=DUSTY,
                      life=(0.24, 0.46), wide=(58, 96), tall=(30, 50), drag=2.6, tilt=20, colour=DUST, alpha="0.55 * (1.0 - {age})", grow=f"0.5 + 0.6 * {EASE}", behind=True),
        "Stalks": swath(16, MOWN_HALF, 0.02, 440.0, 495.0, "10.0 + rand(12.0)", f"{AHEAD} * (90.0 + rand(150.0)) + float3(0.0, 0.0, 50.0 + rand(90.0))", material=DROP,
                        life=(0.32, 0.6), wide=(1.6, 3.0), tall=(16, 32), falls=-480, drag=0.9, tilt=180, spin=240, colour=STRAW, alpha="1.0 - {age} * {age} * {age} * {age}",
                        grow="1.0 - 0.1 * {age}"),
    },
    # EXHUME'S CUT, 400 cm along X: it splits the floor from the user's feet to the enemy, and earth jumps up along the line.
    "NS_Death_Split": {
        "Earth": earth(56, (0.45, 0.85), f"float3({ALONG} * 390.0, (rand(2.0) - 1.0) * 9.0, 0.0) + " + effects.on_the_floor("6.0"),
                       "float3(30.0 + rand(60.0), (rand(2.0) - 1.0) * 130.0, 190.0 + rand(290.0))", follows=True, size=THICK,
                       alpha=f"(Particles.Age < {ALONG} * 0.09 ? 0.0 : 1.0) * (1.0 - {{age}} * {{age}} * {{age}} * {{age}})"),
        "Dust": dust(20, (0.5, 0.95), (56, 96), f"float3({ALONG} * 390.0, 0.0, 0.0) + " + effects.on_the_floor("16.0"),
                     "float3(20.0, (rand(2.0) - 1.0) * 120.0, 30.0 + rand(60.0))", f"(Particles.Age < {ALONG} * 0.09 ? 0.0 : 0.65) * (1.0 - {{age}})", follows=True, drag=2.4,
                     size=THICK),
        "Line": {"material": EDGE, "burst": 10, "life": (0.26, 0.26), "wide": (10, 10), "tall": (120, 120),
                 "at": f"float3(20.0 + {ALONG} * 350.0, (rand(2.0) - 1.0) * 3.0, 0.0) + " + effects.on_the_floor("4.0"), "speed": "float3(5.0, 0.0, 0.0)", "follows": True,
                 "along": True, "size": THICK, "colour": f"{COLD} * 1.1", "alpha": f"(Particles.Age < {ALONG} * 0.09 ? 0.0 : 1.0) * (1.0 - {{age}})", "grow": "1.0 - 0.3 * {age}"},
    },
    # OPEN GRAVE, 500 cm: the floor falls in. Dust is pressed up out of the hole, most along its rim, and earth runs down after it.
    "NS_Death_Collapse": {
        "Pressed": dust(52, (0.6, 1.15), (110, 190), f"{OUT} * (250.0 + rand(215.0)) + " + effects.on_the_floor("22.0"),
                        f"{OUT} * (-40.0 + rand(120.0)) + float3(0.0, 0.0, 130.0 + rand(230.0))", "0.7 * (1.0 - {age})", drag=2.0, falls=-210, after=0.08),
        "Rim": earth(74, (0.4, 0.75), f"{OUT} * (440.0 + rand(50.0)) + " + effects.on_the_floor("6.0"), f"{OUT} * (-60.0 - rand(190.0)) + float3(0.0, 0.0, 60.0 + rand(170.0))",
                     wide=(7, 19), tall=(8, 23)),
        "Grains": {"material": DROP, "burst": 70, "life": (0.5, 0.9), "wide": (3, 7), "tall": (5, 11), "at": f"{OUT} * (120.0 + rand(340.0)) + " + effects.on_the_floor("8.0"),
                   "speed": f"{OUT} * (rand(160.0) - 60.0) + float3(0.0, 0.0, 210.0 + rand(330.0))", "falls": -900, "tilt": 180, "colour": DUST,
                   "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # AND AS IT FILLS, 500 cm: earth runs in from the rim and the dust of it lies down. The ground closes over 3.5 seconds.
    "NS_Death_Fills": {
        "Runs": earth(90, (0.5, 0.9), f"{OUT} * (400.0 + rand(90.0)) + " + effects.on_the_floor("4.0"), f"{OUT} * (-150.0 - rand(260.0)) + float3(0.0, 0.0, 20.0 + rand(60.0))",
                      wide=(5, 14), tall=(6, 16), drag=0.9),
        # THE RECIPE'S DUST as the earth meets in the middle: thirty-four single clouds stood about the place for two seconds (2026-12-31).
        "Lies": effects.thrown_dust(430.0, DUST, 0.25, after=0.4),
    },
    # THE USER SPRINGS OFF a floor that crumbles, or knocks on it with the axe's head. For a body 180 cm high, close round its feet.
    "NS_Death_Crumbs": {
        "Earth": earth(18, (0.3, 0.55), f"{OUT} * (12.0 + rand(26.0)) + " + effects.on_the_floor("5.0"), f"{OUT} * (50.0 + rand(120.0)) + float3(0.0, 0.0, 80.0 + rand(150.0))",
                       wide=(4, 10), tall=(4, 11)),
        "Dust": dust(9, (0.4, 0.75), (46, 80), f"{OUT} * 18.0 + " + effects.on_the_floor("13.0"), f"{OUT} * (130.0 + rand(70.0))", "0.55 * (1.0 - {age})", drag=2.8),
    },
    # A SILENCED ENEMY'S MOUTH IS FULL OF DRY EARTH, which trickles out until it may speak again. For a body 180 cm high, X toward the user.
    "NS_Death_Mouth": {
        "Trickles": {"material": DROP, "rate": 34, "life": (0.5, 0.62), "wide": (3, 6), "tall": (5, 10), "at": "float3(4.0 + rand(5.0), (rand(2.0) - 1.0) * 3.5, 44.0 + rand(3.0))",
                     "speed": "float3(14.0 + rand(22.0), (rand(2.0) - 1.0) * 9.0, 0.0)", "falls": -620, "follows": True, "tilt": 180, "colour": EARTH,
                     "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": {"material": DUSTY, "rate": 6, "life": (0.5, 0.8), "wide": (16, 28), "tall": (14, 24), "at": "float3(9.0, 0.0, 40.0)",
                 "speed": "float3(18.0, 0.0, -10.0)", "falls": -120, "follows": True, "tilt": 180, "colour": DUST, "alpha": "0.5 * (1.0 - {age})",
                 "grow": f"0.4 + 0.7 * {EASE}", "behind": True},
    },
    # PALL OF ENDING, 1000 cm, on whoever carries it: thin dust lies close over the floor and moves slowly outward. Its floor is a decal.
    "NS_Death_Pall": {
        "Lies": {"material": DUSTY, "rate": 13, "life": (1.6, 2.8), "wide": (130, 230), "tall": (60, 105), "at": f"{OUT} * (150.0 + rand(790.0)) + " + effects.on_the_floor("18.0"),
                 "speed": f"{OUT} * (20.0 + rand(35.0))", "tilt": 14, "colour": RIME, "alpha": "0.16 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}"},
    },
    # ANY STRIKE THAT WAS WIDENED, 250 cm.
    "NS_Death_Sweep_Half": widened(1.5708, 0.1, 30, True),
    "NS_Death_Sweep_Round": widened(3.1416, 0.16, 56, False),
    # A TRAP'S OR A GADGET'S. Never one with fire: earth breaks open under it, and what it sends is thin and cold. X is where it strikes.
    "NS_Death_Device_Strike": {
        "Earth": earth(16, (0.3, 0.55), f"{OUT} * 12.0", f"{OUT} * (40.0 + rand(80.0)) + float3(60.0, 0.0, 90.0 + rand(130.0))", follows=True, wide=(4, 9), tall=(5, 12)),
        "Breath": {"material": BREATH, "burst": 7, "life": (0.2, 0.36), "wide": (14, 26), "tall": (70, 130), "at": "float3(15.0, 0.0, 0.0)",
                   "speed": "float3(380.0 + rand(260.0), (rand(2.0) - 1.0) * 80.0, (rand(2.0) - 1.0) * 40.0)", "drag": 3.5, "follows": True, "along": True,
                   "colour": f"{ICE} * 0.45 + 0.18", "alpha": "1.0 - {age}", "grow": f"0.5 + 0.6 * {EASE}"},
        "Dust": dust(7, (0.35, 0.65), (44, 76), f"{OUT} * 14.0", f"{OUT} * 110.0", "0.6 * (1.0 - {age})", drag=2.6),
    },
    # ONE THAT DOES SEVERAL TIMES ITS DAMAGE: a column of dust and earth, and one cold light.
    "NS_Death_Device_Flare": {
        "Column": dust(18, (0.5, 0.95), (70, 120), f"{OUT} * rand(24.0) + " + effects.on_the_floor("25.0"), f"{OUT} * rand(45.0) + float3(0.0, 0.0, 260.0 + rand(330.0))",
                       "0.8 * (1.0 - {age})", drag=2.2, falls=-260),
        "Earth": earth(48, (0.55, 0.95), f"{OUT} * rand(28.0) + " + effects.on_the_floor("8.0"),
                       f"{OUT} * (70.0 + rand(220.0)) + float3(0.0, 0.0, 280.0 + rand(330.0))", wide=(6, 17), tall=(7, 21)),
        "Light": {"light": 380.0, "burst": 1, "life": (0.35, 0.35), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 40)", "colour": f"{ICE} * 9.0",
                  "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    },
    # ENEMIES ARE DRAWN IN from 500 cm: dust and grit run in along the floor and heap up in the middle.
    "NS_Death_Device_Pull": {
        "Runs": dust(40, (0.28, 0.4), (60, 100), f"{OUT} * (270.0 + rand(230.0)) + " + effects.on_the_floor("18.0"), f"{OUT} * (-760.0 - rand(280.0))",
                     "0.7 * sin({age} * 3.14159)", grow="1.0 - 0.4 * {age}"),
        "Grit": {"material": DROP, "burst": 44, "life": (0.26, 0.38), "wide": (3, 6), "tall": (24, 50), "at": f"{OUT} * (300.0 + rand(200.0)) + " + effects.on_the_floor("6.0 + rand(26.0)"),
                 "speed": f"{OUT} * (-900.0 - rand(260.0))", "along": True, "colour": DUST, "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"},
        "Heap": earth(22, (0.4, 0.7), f"{OUT} * rand(36.0) + " + effects.on_the_floor("6.0"), f"{OUT} * (30.0 + rand(90.0)) + float3(0.0, 0.0, 170.0 + rand(190.0))", after=0.26),
    },
    # A SHOCKWAVE of 1500 cm: thin, since it harms nobody.
    "NS_Death_Device_Wave": {
        "Runs": dust(56, (0.5, 0.75), (90, 150), f"{OUT} * 120.0 + " + effects.on_the_floor("18.0"), f"{OUT} * (4600.0 + rand(500.0))", "0.45 * (1.0 - {age})", drag=3.4),
        "Grit": {"material": DROP, "burst": 60, "life": (0.4, 0.7), "wide": (4, 8), "tall": (36, 70), "at": f"{OUT} * 120.0 + " + effects.on_the_floor("8.0"),
                 "speed": f"{OUT} * (3700.0 + rand(1400.0)) + float3(0.0, 0.0, 40.0 + rand(90.0))", "drag": 3.2, "falls": -320, "along": True, "colour": DUST,
                 "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.5 * {age}"},
    },
    # ROUND A GADGET THAT HOLDS A SKILL AS AN AURA, 800 cm: the floor stands torn open along a thin line where it ends, with thin cold breath over it,
    # and dust creeps out to it. LOW AND DARK, because it may lie there for a whole fight.
    "NS_Death_Device_Holds": {
        "Torn": {"material": TORN, "rate": 30, "life": (2.2, 3.4), "wide": (48, 82), "tall": (30, 50), "at": f"{OUT} * (770.0 + rand(22.0)) + float3(0.0, 0.0, 1.0)",
                 "floor": True, "follows": True, "size": THICK, "tilt": 180, "colour": EARTH, "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.1 * {age}", "behind": True},
        "Breath": {"material": BREATH, "rate": 34, "life": (0.8, 1.5), "wide": (9, 16), "tall": (40, 78), "at": f"{OUT} * (774.0 + rand(18.0)) + " + effects.on_the_floor("8.0"),
                   "speed": "float3(0.0, 0.0, 22.0 + rand(30.0))", "drag": 0.8, "follows": True, "along": True, "size": THICK, "colour": f"{ICE} * 0.32 + 0.08",
                   "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0 - 0.3 * {age}"},
        "Creeps": {"material": DUSTY, "rate": 12, "life": (1.6, 2.6), "wide": (60, 105), "tall": (30, 54), "at": f"{OUT} * (560.0 + rand(150.0)) + " + effects.on_the_floor("14.0"),
                   "speed": f"{OUT} * (30.0 + rand(30.0))", "follows": True, "tilt": 14, "size": THICK, "colour": DUST, "alpha": "0.3 * sin({age} * 3.14159)",
                   "grow": "0.7 + 0.4 * {age}", "behind": True},
    },
    # A HANDFUL OF GRAVE DUST blows from it to the user along X, 400 cm.
    "NS_Death_Device_Gift": {
        "Blows": dust(20, (0.3, 0.5), (44, 78), "float3(rand(40.0), (rand(2.0) - 1.0) * 14.0, rand(20.0))",
                      "float3(560.0 + rand(620.0), (rand(2.0) - 1.0) * 60.0, 20.0 + rand(50.0))", "0.65 * (1.0 - {age})", drag=0.6, follows=True, size=THICK),
        "Grit": {"material": DROP, "burst": 24, "life": (0.28, 0.42), "wide": (3, 6), "tall": (26, 50), "at": "float3(rand(40.0), (rand(2.0) - 1.0) * 12.0, rand(18.0))",
                 "speed": "float3(800.0 + rand(500.0), (rand(2.0) - 1.0) * 40.0, 10.0 + rand(40.0))", "follows": True, "along": True, "size": THICK, "colour": DUST,
                 "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.4 * {age}"},
    },
    # WHAT A DEVICE GIVES the user climbs the body once: thin cold breath, and dust that falls from it.
    "NS_Death_Device_Given": {
        "Climbs": {"material": BREATH, "burst": 14, "life": (0.4, 0.65), "wide": (16, 28), "tall": (70, 120), "follows": True,
                   "at": f"{OUT} * (30.0 + rand(10.0)) + float3(0.0, 0.0, -80.0 + rand(40.0))", "speed": "float3(0.0, 0.0, 170.0 + rand(120.0))", "drag": 1.2, "along": True,
                   "colour": f"{ICE} * 0.45 + 0.18", "alpha": "sin({age} * 3.14159)", "grow": f"0.5 + 0.5 * {EASE}"},
        "Dust": dust(8, (0.5, 0.9), (30, 50), f"{OUT} * 26.0 + float3(0.0, 0.0, rand(60.0))", f"{OUT} * 25.0", "0.5 * (1.0 - {age})", falls=-150, follows=True),
    },
    "NS_Death_Poison": {
        "Drops": {"material": DROP, "rate": 13, "life": (0.45, 0.55), "wide": (11, 18), "tall": (20, 34),
                  "at": f"{OUT} * (24.0 + rand(14.0)) + float3(0.0, 0.0, -20.0 + rand(45.0))", "speed": "float3(0.0, 0.0, -12.0)", "falls": -640,
                  "along": True, "colour": GREEN, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "0.55 + 0.45 * min(1.0, {age} * 5.0)"},
        # EACH LEAVES A SPOT on the floor for a second.
        "Spots": {"material": DROP, "rate": 13, "life": (0.9, 1.3), "wide": (22, 40), "tall": (18, 32), "at": f"{OUT} * (24.0 + rand(24.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": f"{GREEN} * 0.75", "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.4 + 0.6 * {EASE}", "behind": True},
    },
    "NS_Death_Blood": {
        "Drops": {"material": DROP, "rate": 11, "life": (0.3, 0.4), "wide": (11, 17), "tall": (20, 34),
                  "at": f"{OUT} * (18.0 + rand(14.0)) + float3(0.0, 0.0, -35.0 + rand(35.0))", "speed": "float3(0.0, 0.0, -20.0)", "falls": -700, "along": True,
                  "colour": BLACK_BLOOD, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "0.6 + 0.4 * min(1.0, {age} * 5.0)"},
        # THE TRAIL IT LEAVES, which says more than the drops: it lies for three seconds.
        "Trail": {"material": DROP, "rate": 11, "life": (2.6, 3.4), "wide": (26, 48), "tall": (20, 38), "at": f"{OUT} * (8.0 + rand(30.0)) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": BLACK_BLOOD, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}",
                  "behind": True},
    },
    "NS_Death_Breath": BREATHES | {
        "Mist": {"material": BREATH, "burst": 5, "life": (0.35, 0.6), "wide": (50, 80), "tall": (60, 95), "at": f"{OUT} * 14.0",
                 "speed": "float3(150.0 + rand(120.0), (rand(2.0) - 1.0) * 30.0, 25.0)", "drag": 1.5, "follows": True, "size": THICK, "tilt": 40,
                 "colour": f"{ICE} * 0.25 + 0.12", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
        # IT GOES IN at the chest: a small light draws together there.
        "Arrives": {"material": BREATH, "burst": 9, "after": 0.44, "life": (0.28, 0.4), "wide": (12, 20), "tall": (34, 56), "at": f"float3(400.0, 0.0, 0.0) + {OUT} * 30.0",
                    "speed": f"{OUT} * -85.0", "follows": True, "along": True, "size": THICK, "colour": f"{ICE} * 0.6 + 0.25", "alpha": "sin({age} * 3.14159)",
                    "grow": "1.0 - 0.6 * {age}"},
    },
    # SOUL LANCE'S BREATH: the same strands, but NOTHING STANDS ROUND THE USER as they arrive (the coordinating session, 2026-12-30). They go into the chest, and a little of them thins out
    # along the shoulders.
    "NS_Death_Breath_Goes_In": BREATHES | {
        "Shoulders": {"material": BREATH, "burst": 4, "after": 0.46, "life": (0.22, 0.34), "wide": (22, 34), "tall": (16, 26), "at": "float3(384.0, (rand(2.0) - 1.0) * 6.0, 6.0)",
                      "speed": "float3(45.0, (rand(2.0) - 1.0) * 70.0, 14.0)", "drag": 2.0, "follows": True, "size": THICK, "tilt": 40, "colour": f"{ICE} * 0.35 + 0.15",
                      "alpha": "0.5 * (1.0 - {age})", "grow": "1.0 - 0.5 * {age}"},
    },
    "NS_Death_Earth": {
        "Crumbs": {"material": "MI_FX_Chunk", "burst": 46, "life": (0.4, 0.75), "wide": (7, 17), "tall": (8, 21),
                   "at": f"{OUT} * rand(34.0) + " + effects.on_the_floor("6.0"),
                   "speed": f"{OUT} * (50.0 + rand(120.0)) + float3(0.0, 0.0, 170.0 + rand(190.0))", "falls": -980, "drag": 0.3, "tilt": 180, "spin": 420,
                   "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": DUSTY, "burst": 11, "life": (0.5, 0.95), "wide": (75, 120), "tall": (60, 95),
                 "at": f"{OUT} * 26.0 + " + effects.on_the_floor("20.0"), "speed": f"{OUT} * (120.0 + rand(90.0)) + float3(0.0, 0.0, 15.0 + rand(30.0))",
                 "drag": 3.2, "tilt": 180, "colour": f"{DUST} * 0.6", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.4 + 0.7 * {EASE}", "behind": True},
    },
    "NS_Death_Rime_Off": {
        # THE RIME CRACKS OFF THE LEGS as the slow ends, for as long as the material lets plate after plate go, and lies on the floor a moment.
        "Plates": {"material": CHIP, "burst": 22, "life": (0.4, 0.62), "wide": (6, 13), "tall": (7, 17),
                   "at": f"{OUT} * (13.0 + rand(10.0)) + float3(0.0, 0.0, -78.0 + rand(48.0))", "speed": f"{OUT} * (20.0 + rand(45.0)) + float3(0.0, 0.0, rand(35.0))",
                   "falls": -520, "tilt": 180, "spin": 300, "colour": RIME, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
        "Powder": {"material": DUSTY, "burst": 5, "life": (0.35, 0.6), "wide": (26, 42), "tall": (20, 34),
                   "at": f"{OUT} * 12.0 + float3(0.0, 0.0, -72.0 + rand(30.0))", "speed": f"{OUT} * 30.0", "drag": 2.0, "tilt": 180, "colour": RIME,
                   "alpha": "0.35 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    # WHERE BONES COME OUT OF THE FLOOR IT IS TORN AT EVERY JOINT, one after another as the bones stand up. Four places, 400 cm along X.
    "NS_Death_Bones_Floor": {f"{what}{joint}": spec for joint in range(4) for what, spec in torn_at(joint).items()},
    "NS_Death_Burst": {
        # PULLED TOGETHER FOR A BLINK: dust and splinters run INTO the body from as far as an arm reaches.
        "Pulled": {"material": DROP, "burst": 34, "life": (PULLED, PULLED), "wide": (6, 11), "tall": (60, 110), "at": f"{OUT} * (70.0 + rand(40.0))", "size": THICK,
                   "speed": f"{OUT} * -430.0", "along": True, "colour": f"{DUST} * 1.5", "alpha": "min(1.0, 0.4 + {age})", "grow": "1.0 - 0.5 * {age}"},
        "Drawn": {"material": DUSTY, "burst": 12, "life": (PULLED, PULLED), "wide": (50, 80), "tall": (40, 66), "at": f"{OUT} * 75.0 + " + effects.on_the_floor("30.0"),
                  "speed": f"{OUT} * -400.0", "tilt": 180, "colour": DUST, "alpha": "0.7 * {age}", "grow": "1.0 - 0.5 * {age}", "behind": True},
        # THEN AS FAR AS THE EXPLOSION REACHES: 100 cm at scale 1, which the game stretches to its radius. UNEVEN: in some directions to the edge, in others half way.
        "Long": {"material": CHIP, "burst": 34, "after": PULLED, "life": (0.45, 0.75), "wide": (3, 7), "tall": (18, 52), "size": THICK, "at": f"{OUT} * 8.0",
                 "speed": f"{OUT} * {UNEVEN} * (170.0 + rand(200.0)) + float3(0.0, 0.0, 30.0 + rand(190.0))", "drag": 3.0, "falls": -520, "tilt": 180, "spin": 620,
                 "colour": BONE, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.15 * {age}"},
        "Short": {"material": CHIP, "burst": 46, "after": PULLED, "life": (0.4, 0.8), "wide": (5, 12), "tall": (6, 15), "size": THICK, "at": f"{OUT} * 6.0",
                  "speed": f"{OUT} * {UNEVEN} * (90.0 + rand(280.0)) + float3(0.0, 0.0, 20.0 + rand(240.0))", "drag": 3.0, "falls": -520, "tilt": 180, "spin": 480,
                  "colour": BONE, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.15 * {age}"},
        "Dust": {"material": DUSTY, "burst": 24, "after": PULLED, "life": (0.4, 0.85), "wide": (50, 85), "tall": (40, 68),
                 "at": f"{OUT} * 10.0 + " + effects.on_the_floor("18.0"), "speed": f"{OUT} * {UNEVEN} * (210.0 + rand(100.0)) + float3(0.0, 0.0, 8.0 + rand(22.0))",
                 "drag": 3.2, "tilt": 180, "colour": DUST, "alpha": "0.75 * (1.0 - {age})", "grow": f"0.4 + 0.6 * {EASE}", "behind": True},
        # ONE SMALL COLD LIGHT goes out where it stood. A light and not a flash.
        "Light": {"light": 160.0, "burst": 1, "after": PULLED, "life": (0.18, 0.18), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 20)",
                  "colour": f"{ICE} * 6.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
    },
}

#: Rust: old brown iron. DULL AND BROWN, never red.
RUST = "lerp(float3(0.052, 0.034, 0.020), float3(0.170, 0.118, 0.070), rand(1.0))"
#: Chips of the grave slab: grey stone, lighter than the floor they fall on.
STONE = "lerp(float3(0.110, 0.108, 0.102), float3(0.360, 0.350, 0.325), rand(1.0))"
#: Low mist: a grey without colour, never white AND NEVER BLUE-WHITE. Until 2026-12-31 it was a cold grey (0.200, 0.214, 0.222), seen at 156, 161, 163
#: of 255 on its lit side: lighter than the 150 Death's dust may be and blue beside the warm dark floor, "a blue-white cloud ring" (the coordinating
#: session). Now its lit side is seen at about 143 in red, green and blue alike.
MIST = "float3(0.170, 0.170, 0.168)"
#: DEATH'S DUST OFF THE FLOOR has the floor's hue, a little paler and greyer, and is never blue-white (the coordinating session, 2026-12-31): on a cloud
#: its lit side is seen at 141, 139, 137 of 255, falling toward blue. `MIST` above is the mist of a grave and waits for the run that makes every effect.
GREY_DUST = "float3(0.160, 0.156, 0.150)"
#: THE SHEET OF WHAT A BLADE DRAGS, for a tip 745 cm out, which lays the band's outer rim under the pale line of the edge at 684 cm (at 690 the
#: line hung 60 cm outside the band, alone; the coordinating session, 2026-12-31): the tip is 0.4395 of the picture's width from the pivot and the pivot 0.275 of it under the
#: picture's middle (`DRAGGED` in `tools/effect_sheets.py`), so the sprite's middle is that far ahead of the user.
DRAG_WIDE = round(745.0 / 0.4395)
DRAG_AHEAD = f"{0.275 * DRAG_WIDE:.1f}"
#: Half of Gravebell's angle of 140 degrees, and how long the bell takes through it: `FCataclysmDeathStones::TollsInSeconds`.
TOLL_HALF, TOLL_RUN = 1.2217, 0.2

#: THE GREATSWORD'S AND THE WAND'S, 2026-12-23.
SYSTEMS |= {
    # THE GREATSWORD'S BASIC SWING, 300 cm: long and dark, its pale edge thin as a thread. Black earth crumbles where it ends, at the left (-Y).
    "NS_Death_Arc": {
        "Shade": edge(242.0, 1.05, 0.08, 0.16, 84.0, "float3(0.038, 0.038, 0.041)", 36, behind=True),
        "Edge": edge(284.0, 1.05, 0.08, 0.11, 8.0, f"{COLD} * 1.2", 44),
        "Ends": earth(26, (0.4, 0.7), "float3(128.0 + rand(30.0), -222.0 - rand(26.0), rand(20.0) - 10.0)",
                      "float3(-90.0 + rand(90.0), -40.0 - rand(140.0), 30.0 + rand(130.0))", follows=True, after=0.06, wide=(4, 11), tall=(5, 13)),
        "Dust": dust(9, (0.4, 0.75), (34, 60), "float3(136.0, -232.0, 0.0)", "float3(-50.0, -40.0 - rand(60.0), rand(20.0))", "0.55 * (1.0 - {age})", follows=True, after=0.06,
                     drag=2.2, falls=-170),
    },
    # GRAVE MUSTER'S MIST, 800 cm, on the user for as long as it lasts: low, thin, and thickest at its edge, so that one sees where it ends.
    "NS_Death_Mist": {
        "Lies": {"material": DUSTY, "rate": 20, "life": (1.8, 3.0), "wide": (150, 260), "tall": (54, 92), "at": f"{OUT} * (90.0 + rand(560.0)) + " + effects.on_the_floor("20.0"),
                 "speed": f"{OUT} * (14.0 + rand(26.0))", "tilt": 10, "colour": MIST, "alpha": "0.20 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}"},
        "Edge": {"material": DUSTY, "rate": 26, "life": (1.2, 2.0), "wide": (120, 200), "tall": (44, 74), "at": f"{OUT} * (700.0 + rand(74.0)) + " + effects.on_the_floor("17.0"),
                 "speed": f"{OUT} * rand(16.0)", "tilt": 10, "colour": MIST, "alpha": "0.34 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}"},
    },
    # ITS ENCHANTMENT, ONE CALL, 800 cm: one ring of mist rolls out along the floor and is gone.
    "NS_Death_Mist_Out": {
        # ONE SIDE OPEN and 0.4 opaque: it was a thick closed ring (the coordinating session, 2026-12-31).
        "Rolls": dust(64, (0.6, 0.85), (110, 180), effects.opened(f"{OUT} * 90.0 + ", "NS_Death_Mist_Out", 64) + effects.on_the_floor("22.0"),
                      effects.opened(f"{OUT} * (1980.0 + rand(180.0))", "NS_Death_Mist_Out", 64), "0.4 * (1.0 - {age} * {age})",
                      drag=2.7, colour=MIST, tilt=12),
        "Edge": dust(60, (0.35, 0.6), (60, 100), f"{OUT} * (752.0 + rand(40.0)) + " + effects.on_the_floor("13.0"), f"{OUT} * 16.0", "0.5 * sin({age} * 3.14159)", colour=MIST,
                     after=0.42, tilt=12),
    },
    # GRAVEBELL, 450 cm: rust falls out of the bell all along its way, and dust jumps as it passes over the floor.
    "NS_Death_Rust": {
        "Flakes": swath(90, TOLL_HALF, TOLL_RUN, 270.0, 440.0, "40.0 + rand(90.0)", "WAY * (60.0 + rand(180.0)) + float3(0.0, 0.0, -20.0 + rand(70.0))", material=CHIP,
                        life=(0.5, 0.95), wide=(3, 9), tall=(4, 13), falls=-520, drag=1.0, tilt=180, spin=420, colour=RUST, alpha="1.0 - {age} * {age} * {age} * {age}",
                        grow="1.0 - 0.1 * {age}"),
        "Powder": swath(26, TOLL_HALF, TOLL_RUN, 280.0, 430.0, "50.0 + rand(50.0)", "WAY * (50.0 + rand(90.0)) + float3(0.0, 0.0, -10.0)", material=DUSTY,
                        life=(0.45, 0.8), wide=(46, 82), tall=(40, 70), drag=2.0, falls=-90, tilt=180, colour=f"{RUST} * 1.3", alpha="0.5 * (1.0 - {age})",
                        grow=f"0.4 + 0.7 * {EASE}", behind=True),
        "Line": edge(438.0, TOLL_HALF, TOLL_RUN, 0.14, 9.0, f"{COLD} * 0.7", 50),
        "Floor": swath(30, TOLL_HALF, TOLL_RUN, 60.0, 430.0, "10.0", "WAY * (40.0 + rand(70.0)) + float3(0.0, 0.0, 18.0 + rand(34.0))", material=DUSTY, life=(0.4, 0.75),
                       wide=(60, 104), tall=(36, 62), drag=2.4, tilt=20, colour=DUST, alpha="0.4 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True),
    },
    # BARROW GUARD, 500 cm: two graves burst open, and earth and mist fly as far as the blow strikes.
    "NS_Death_Barrow": {
        "Mist": dust(48, (0.6, 1.0), (100, 170), f"{OUT} * 60.0 + " + effects.on_the_floor("24.0"), f"{OUT} * (1180.0 + rand(170.0))", "0.55 * (1.0 - {age})", drag=2.75,
                     colour=MIST, tilt=16),
        "Edge": dust(44, (0.35, 0.6), (50, 86), f"{OUT} * (462.0 + rand(30.0)) + " + effects.on_the_floor("12.0"), f"{OUT} * 14.0 + float3(0.0, 0.0, rand(40.0))",
                     "0.6 * sin({age} * 3.14159)", after=0.24),
        "Earth": earth(110, (0.55, 0.95), f"{OUT} * (30.0 + rand(90.0)) + " + effects.on_the_floor("8.0"),
                       f"{OUT} * (150.0 + rand(520.0)) + float3(0.0, 0.0, 180.0 + rand(330.0))", wide=(6, 19), tall=(7, 24), drag=0.5),
    },
    # BARROW LEAP, 400 cm: the slab cracks under the heels. Chips of stone and mist go out to the edge. ITS DUST IS THE RECIPE'S (`effects.thrown_dust`): it was 40
    # clouds that ran outward in a ring and 38 small ones that stood at the edge. ITS FIRST MOMENT IS TORN AND PALE GREEN (`effects.bright_moment`), seven
    # strokes of the cold edge out of the place of the heels: Death has no fire, no sparks and no glow, so they cover and do not shine, and it has no
    # hot middle (`docs/Skill_Looks.md`).
    "NS_Death_Slab": effects.bright_moment(effects.on_the_floor("22.0"), "float3(0.74, 1.0, 0.70)", rays=EDGE, strong=0.12, middle=False) | {
        "Chips": {"material": CHIP, "burst": 96, "life": (0.5, 0.9), "wide": (4, 13), "tall": (6, 19), "at": f"{OUT} * (20.0 + rand(110.0)) + " + effects.on_the_floor("12.0"),
                  "speed": f"{OUT} * (120.0 + rand(470.0)) + float3(0.0, 0.0, 120.0 + rand(270.0))", "falls": -980, "drag": 0.5, "tilt": 180, "spin": 520, "colour": STONE,
                  "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        # THE FLOOR'S OWN DUST, a little paler and greyer, NEVER BLUE-WHITE (the coordinating session, 2026-12-31: "blue-white cloud ring").
        "Thrown": effects.thrown_dust(400.0, f"{GREY_DUST} * (0.92 + rand(0.16))"),
        "Powder": dust(16, (0.45, 0.8), (60, 104), f"{OUT} * rand(90.0) + " + effects.on_the_floor("18.0"), f"{OUT} * 60.0 + float3(0.0, 0.0, 70.0 + rand(110.0))",
                       "0.6 * (1.0 - {age})", drag=2.0, falls=-180, colour=f"{STONE} * 0.8"),
    },
    # RUST FALLS OFF THE GREATSWORD that Gravebell's enchantment throws. For a shot, at scale one.
    "NS_Death_Flakes": {
        "Flakes": {"material": CHIP, "rate": 60, "life": (0.4, 0.8), "wide": (3, 8), "tall": (4, 11), "at": f"{OUT} * rand(24.0) + float3(0.0, 0.0, -40.0 + rand(90.0))",
                   "speed": f"{OUT} * rand(70.0)", "falls": -620, "drag": 0.8, "tilt": 180, "spin": 420, "colour": RUST, "alpha": "1.0 - {age} * {age} * {age} * {age}",
                   "grow": "1.0 - 0.1 * {age}"},
        "Powder": {"material": DUSTY, "rate": 18, "life": (0.4, 0.75), "wide": (40, 70), "tall": (34, 58), "at": f"{OUT} * rand(20.0)", "speed": "float3(0.0, 0.0, -10.0)",
                   "falls": -60, "tilt": 180, "colour": f"{RUST} * 1.3", "alpha": "0.42 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    # A MINION'S EYES FLARE UP, X the way it looks, with its head: two small cold lights in the sockets and their shine. For a body 180 cm high.
    "NS_Death_Flare": {
        "Eyes": {"material": BREATH, "rate": 44, "life": (0.16, 0.26), "wide": (6, 9), "tall": (6, 9), "at": "float3(9.5, 3.3 * sign(rand(2.0) - 1.0), 0.0)",
                 "speed": "float3(0.0, 0.0, 3.0)", "follows": True, "tilt": 180, "colour": f"{ICE} * 2.0 + 0.4", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.3 * {age}"},
        "Smoke": {"material": BREATH, "rate": 20, "life": (0.24, 0.4), "wide": (4, 7), "tall": (16, 28), "at": "float3(8.5, 3.3 * sign(rand(2.0) - 1.0), 2.0)",
                  "speed": "float3(-20.0, 0.0, 34.0 + rand(30.0))", "along": True, "colour": f"{ICE} * 0.6 + 0.12", "alpha": "0.7 * (1.0 - {age})", "grow": "1.0 - 0.6 * {age}"},
        "Light": {"light": 90.0, "rate": 4, "life": (0.5, 0.5), "wide": (1, 1), "tall": (1, 1), "at": "float3(16, 0, 0)", "colour": f"{ICE} * 1.4", "follows": True,
                  "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    },
    # EARTH FALLS OFF A GUARD that runs, for a body 180 cm high.
    "NS_Death_Sheds": {
        "Clods": {"material": "MI_FX_Chunk", "rate": 46, "life": (0.4, 0.7), "wide": (5, 13), "tall": (6, 16), "at": f"{OUT} * rand(26.0) + float3(0.0, 0.0, -40.0 + rand(115.0))",
                  "speed": f"{OUT} * rand(50.0)", "falls": -780, "tilt": 180, "spin": 300, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}",
                  "grow": "1.0 - 0.1 * {age}"},
        "Dust": {"material": DUSTY, "rate": 16, "life": (0.4, 0.75), "wide": (50, 86), "tall": (40, 68), "at": f"{OUT} * rand(24.0) + float3(0.0, 0.0, -70.0 + rand(90.0))",
                 "speed": "float3(0.0, 0.0, 10.0)", "falls": -40, "tilt": 180, "colour": DUST, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    # THE WAND'S SPLINTER flies along X: a chip of bone 43 cm long, and a cold streak of 150 to 200 cm behind it. In its own space.
    "NS_Death_Splinter": {
        "Bone": {"material": FLYING_BONE, "rate": 40, "life": (0.05, 0.05), "wide": (11, 11), "tall": (43, 43), "at": "float3(0.0, 0.0, 0.0)", "speed": "float3(2.0, 0.0, 0.0)",
                 "follows": True, "along": True, "size": THICK, "colour": "float3(0.640, 0.540, 0.365)", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.02 * {age}"},
        "Streak": {"material": EDGE, "rate": 34, "life": (0.14, 0.2), "wide": (10, 14), "tall": (150, 200), "at": "float3(-78.0 - rand(40.0), 0.0, 0.0)",
                   "speed": "float3(-120.0, 0.0, 0.0)", "follows": True, "along": True, "size": THICK, "colour": f"{COLD} * 1.05", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
    },
    # AND BREAKS TO DUST where it strikes. For a body 180 cm high.
    "NS_Death_Splinter_Breaks": {
        "Dust": dust(9, (0.35, 0.65), (24, 44), f"{OUT} * 8.0 + float3(-10.0, 0.0, 16.0)", f"{OUT} * (50.0 + rand(40.0))", "0.7 * (1.0 - {age})", drag=2.0, falls=-140,
                     colour=f"{BONE} * 0.55"),
        "Bits": {"material": CHIP, "burst": 22, "life": (0.3, 0.6), "wide": (3, 7), "tall": (5, 14), "at": f"{OUT} * 6.0 + float3(-10.0, 0.0, 16.0)",
                 "speed": f"{OUT} * (50.0 + rand(120.0)) + float3(0.0, 0.0, 20.0 + rand(90.0))", "falls": -760, "tilt": 180, "spin": 500, "colour": BONE,
                 "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Line": {"material": EDGE, "burst": 1, "life": (0.12, 0.12), "wide": (7, 7), "tall": (64, 64), "at": "float3(-10.0, 0.0, 16.0)", "speed": "float3(0.0, 3.0, 3.6)",
                 "follows": True, "along": True, "colour": f"{COLD} * 1.1", "alpha": "1.0 - {age}", "grow": "1.0 - 0.3 * {age}"},
    },
    # SOUL SNARE'S LOOP flies 400 cm along X, opens as it flies, and drops onto them. Short strokes laid round, each a little farther round than the last.
    "NS_Death_Loop": {
        "Loop": {"material": EDGE, "burst": 30, "life": (0.3, 0.3), "wide": (5, 5), "tall": (22, 22), "size": THICK, "follows": True, "along": True,
                 "at": f"float3(cos({NUMBER} * 0.20944) * 26.0, sin({NUMBER} * 0.20944) * 26.0, 20.0)",
                 "speed": f"float3(1250.0 + cos({NUMBER} * 0.20944) * 90.0 - sin({NUMBER} * 0.20944) * 14.0, sin({NUMBER} * 0.20944) * 90.0 + cos({NUMBER} * 0.20944) * 14.0, 60.0)",
                 "falls": -420, "colour": "float3(0.420, 0.410, 0.370)", "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 + 0.6 * {age}"},
        "Tail": {"material": BREATH, "burst": 10, "life": (0.22, 0.34), "wide": (8, 14), "tall": (70, 120), "at": f"float3({ALONG} * 120.0, 0.0, 16.0)",
                 "speed": "float3(900.0 + rand(200.0), 0.0, 20.0)", "follows": True, "along": True, "size": THICK, "colour": f"{ICE} * 0.4 + 0.2", "alpha": "0.7 * (1.0 - {age})",
                 "grow": "1.0 - 0.4 * {age}"},
    },
    # HUNGERING SOUL GNAWS in the chest of its host, X toward the user, until the host dies: dry crumbs and dust fall out. For a body 180 cm high.
    "NS_Death_Gnaws": {
        "Crumbs": {"material": CHIP, "rate": 15, "life": (0.4, 0.6), "wide": (3, 7), "tall": (4, 10), "at": "float3(8.0 + rand(5.0), (rand(2.0) - 1.0) * 8.0, 12.0 + rand(10.0))",
                   "speed": "float3(26.0 + rand(46.0), (rand(2.0) - 1.0) * 30.0, rand(40.0))", "falls": -720, "follows": True, "tilt": 180, "spin": 320,
                   "colour": "float3(0.110, 0.104, 0.092)", "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": {"material": DUSTY, "rate": 7, "life": (0.5, 0.85), "wide": (22, 40), "tall": (18, 32), "at": "float3(10.0, 0.0, 14.0)",
                 "speed": "float3(24.0, (rand(2.0) - 1.0) * 14.0, -6.0)", "falls": -110, "follows": True, "tilt": 180, "colour": DUST, "alpha": "0.5 * (1.0 - {age})",
                 "grow": f"0.4 + 0.7 * {EASE}", "behind": True},
    },
    # REQUIEM'S RIDGE BREAKS THE FLOOR where it has come to, 500 cm round the user. THE GAME PLAYS IT AGAIN each few hundredths of a second, as Grim
    # Swath's wave, so that it is seen where it strikes, however far that is.
    "NS_Death_Ridge_Line": {
        "Earth": earth(40, (0.35, 0.65), f"{OUT} * (462.0 + rand(34.0)) + " + effects.on_the_floor("14.0"), f"{OUT} * (70.0 + rand(150.0)) + float3(0.0, 0.0, 110.0 + rand(190.0))",
                       wide=(6, 16), tall=(7, 20), size=THICK),
        "Dust": dust(22, (0.4, 0.75), (80, 136), f"{OUT} * (430.0 + rand(40.0)) + " + effects.on_the_floor("20.0"), f"{OUT} * 60.0 + float3(0.0, 0.0, 20.0 + rand(40.0))",
                     "0.5 * (1.0 - {age})", drag=2.4, colour=f"{DUST} * 0.7", size=THICK),
    },
    # GRAVE RETURN: the grave bursts open, 300 cm, and throws earth back over all who stand round it.
    "NS_Death_Opens": {
        "Column": earth(70, (0.55, 0.95), f"{OUT} * rand(60.0) + " + effects.on_the_floor("8.0"), f"{OUT} * (60.0 + rand(150.0)) + float3(0.0, 0.0, 300.0 + rand(330.0))",
                        wide=(6, 18), tall=(7, 23)),
        "Out": earth(80, (0.4, 0.7), f"{OUT} * (30.0 + rand(40.0)) + " + effects.on_the_floor("12.0"), f"{OUT} * (420.0 + rand(330.0)) + float3(0.0, 0.0, 60.0 + rand(130.0))",
                     drag=1.6, wide=(5, 14), tall=(6, 17)),
        "Dust": dust(34, (0.45, 0.85), (76, 130), f"{OUT} * 50.0 + " + effects.on_the_floor("20.0"), f"{OUT} * (700.0 + rand(90.0)) + float3(0.0, 0.0, 10.0)", "0.65 * (1.0 - {age})",
                     drag=2.8, colour=f"{DUST} * 0.7"),
        "Edge": dust(34, (0.3, 0.55), (40, 68), f"{OUT} * (272.0 + rand(24.0)) + " + effects.on_the_floor("11.0"), f"{OUT} * 14.0", "0.55 * sin({age} * 3.14159)", after=0.2),
    },
    # THE WISP: a small cold light with a tail. It hangs still where nothing carries it on. Its middle is the light's.
    "NS_Death_Wisp": {
        "Heart": {"material": BREATH, "rate": 22, "life": (0.22, 0.34), "wide": (17, 26), "tall": (17, 26), "at": f"{OUT} * rand(2.0)", "speed": "float3(0.0, 0.0, 4.0)",
                  "tilt": 180, "colour": f"{ICE} * 1.1 + 0.3", "alpha": "sin({age} * 3.14159)", "grow": "0.8 + 0.3 * {age}", "follows": True},
        "Tail": {"material": BREATH, "rate": 26, "life": (0.32, 0.55), "wide": (7, 13), "tall": (24, 44), "at": f"{OUT} * rand(4.0) + float3(0.0, 0.0, 4.0)",
                 "speed": "float3((rand(2.0) - 1.0) * 10.0, (rand(2.0) - 1.0) * 10.0, 40.0 + rand(40.0))", "along": True, "colour": f"{ICE} * 0.5 + 0.18",
                 "alpha": "0.8 * (1.0 - {age})", "grow": "1.0 - 0.6 * {age}"},
        "Light": {"light": 130.0, "rate": 4, "life": (0.5, 0.5), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "colour": f"{ICE} * 1.6", "follows": True,
                  "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    },
    # THE STAFF'S. BONE CHOIR, 500 cm: the two mages sing out a ring of rime. A low front of it runs out along the floor, as far as the blow strikes, and lies
    # there a moment as a dirty white crust; loose crystals jump up behind the front.
    "NS_Death_Choir": {
        "Front": dust(58, (0.42, 0.62), (74, 128), f"{OUT} * 70.0 + " + effects.on_the_floor("20.0"), f"{OUT} * (1420.0 + rand(120.0))", "0.6 * (1.0 - {age} * {age})",
                      drag=2.9, colour=RIME, tilt=14),
        "Crust": {"material": TORN, "burst": 60, "after": 0.1, "life": (0.9, 1.5), "wide": (34, 78), "tall": (26, 58), "at": f"{OUT} * (150.0 + 335.0 * sqrt({ALONG})) + float3(0.0, 0.0, 1.5)",
                  "floor": True, "tilt": 180, "colour": RIME, "alpha": "0.8 * min(1.0, {age} * 9.0) * (1.0 - {age} * {age})", "grow": f"0.6 + 0.4 * {EASE}", "behind": True},
        "Crystals": {"material": CHIP, "burst": 84, "after": 0.06, "life": (0.4, 0.75), "wide": (3, 8), "tall": (6, 17), "at": f"{OUT} * (60.0 + 400.0 * {ALONG}) + " + effects.on_the_floor("6.0"),
                     "speed": f"{OUT} * (50.0 + rand(110.0)) + float3(0.0, 0.0, 90.0 + rand(190.0))", "falls": -760, "tilt": 180, "spin": 260, "colour": RIME,
                     "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
        "Edge": dust(44, (0.4, 0.65), (44, 76), f"{OUT} * (466.0 + rand(28.0)) + " + effects.on_the_floor("11.0"), f"{OUT} * 12.0", "0.6 * sin({age} * 3.14159)", colour=RIME, after=0.3),
    },
    # RIME TAKES HOLD of whoever that or its enchantment's strip slows: a puff of it at the legs, from the side it comes from (-X). For a body 180 cm high.
    "NS_Death_Rime_On": {
        "Puff": dust(7, (0.35, 0.6), (28, 48), f"{OUT} * 16.0 + float3(-14.0, 0.0, -66.0 + rand(40.0))", f"{OUT} * 26.0 + float3(30.0, 0.0, 14.0)", "0.55 * (1.0 - {age})", drag=2.2,
                     colour=RIME),
        "Crystals": {"material": CHIP, "burst": 40, "life": (0.35, 0.6), "wide": (3, 8), "tall": (7, 18), "at": f"{OUT} * (16.0 + rand(16.0)) + float3(-10.0, 0.0, -80.0 + rand(62.0))",
                     "speed": f"{OUT} * -22.0 + float3(0.0, 0.0, 26.0 + rand(40.0))", "tilt": 180, "colour": RIME, "alpha": "1.0 - {age} * {age} * {age}", "grow": "0.5 + 0.5 * {age}"},
    },
    # WHAT A SKELETAL MAGE THROWS, along X: a splinter of old bone, a hand long, in the breath it was sung out with. One small cold light. In its own space.
    "NS_Death_Sung_Bone": {
        "Bone": {"material": FLYING_BONE, "rate": 40, "life": (0.05, 0.05), "wide": (6, 6), "tall": (20, 20), "at": "float3(0.0, 0.0, 0.0)", "speed": "float3(2.0, 0.0, 0.0)",
                 "follows": True, "along": True, "size": THICK, "colour": "float3(0.560, 0.460, 0.290)", "alpha": "1.0 - 0.1 * {age}", "grow": "1.0 - 0.02 * {age}"},
        "Breath": {"material": BREATH, "rate": 30, "life": (0.16, 0.28), "wide": (12, 20), "tall": (46, 78), "at": f"float3(-14.0, 0.0, 0.0) + {OUT} * 4.0",
                   "speed": f"float3(-190.0, 0.0, 0.0) + {OUT} * 26.0", "follows": True, "along": True, "size": THICK, "colour": f"{ICE} * 0.35 + 0.16",
                   "alpha": "0.6 * sin((0.2 + 0.8 * {age}) * 3.14159)", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
        "Light": {"light": 90.0, "rate": 5, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "colour": f"{ICE} * 1.1", "follows": True,
                  "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    },
    # AND THE LINE BETWEEN THE TWO, for its enchantment, 600 cm along X from one to the other and on the floor: mist that creeps, and a crust of rime under it. In
    # its own space, because the two walk.
    "NS_Death_Cold_Strip": {
        "Creeps": {"material": DUSTY, "rate": 26, "life": (1.0, 1.7), "wide": (110, 180), "tall": (38, 62), "at": f"float3({ALONG} * 600.0, (rand(2.0) - 1.0) * 24.0 * {effects.BESIDE}, 0.0) + "
                   + effects.on_the_floor(f"18.0 / {S}"), "speed": "float3((rand(2.0) - 1.0) * 24.0, 0.0, 0.0)", "follows": True, "size": THICK, "tilt": 8, "colour": MIST,
                   "alpha": "0.45 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}"},
        "Crust": {"material": TORN, "rate": 24, "life": (0.8, 1.3), "wide": (44, 84), "tall": (28, 50), "at": f"float3({ALONG} * 600.0, (rand(2.0) - 1.0) * 30.0 * {effects.BESIDE}, 1.5)",
                  "floor": True, "follows": True, "size": THICK, "tilt": 180, "colour": RIME, "alpha": "0.85 * sin({age} * 3.14159)", "grow": "0.8 + 0.2 * {age}", "behind": True},
    },
    # THE STAFF'S BASIC BALL flies along X: grey dust pressed into a ball, one small cold light inside, dust left behind. In its own space.
    "NS_Death_Dust_Ball": {
        # WHAT FLIES AND IS MADE OF DUST IS THERE IN ITS FIRST PICTURE: `Body` at once, then `Ball` for as long as it flies. A stream alone began with
        # nothing but the light for a third of a second (the coordinating session, 2026-12-31).
        "Body": {"material": DUSTY, "burst": 6, "life": (0.22, 0.3), "wide": (62, 84), "tall": (56, 76), "at": f"{OUT} * rand(9.0)", "speed": f"{OUT} * -12.0", "follows": True,
                 "size": THICK, "tilt": 180, "colour": f"{DUST} * 1.15", "alpha": "0.5 * (1.0 - {age} * {age})", "grow": "1.0 - 0.1 * {age}"},
        "Ball": {"material": DUSTY, "rate": 34, "life": (0.2, 0.26), "wide": (62, 84), "tall": (56, 76), "at": f"{OUT} * rand(9.0)", "speed": f"{OUT} * -12.0", "follows": True,
                 "size": THICK, "tilt": 180, "colour": f"{DUST} * 1.15", "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"},
        "Heart": {"material": BREATH, "rate": 24, "life": (0.14, 0.2), "wide": (16, 24), "tall": (16, 24), "at": "float3(0.0, 0.0, 0.0)", "speed": "float3(2.0, 0.0, 0.0)", "follows": True,
                  "size": THICK, "tilt": 180, "colour": f"{ICE} * 1.1 + 0.3", "alpha": "sin({age} * 3.14159)", "grow": "0.9 + 0.2 * {age}"},
        "Trail": {"material": DUSTY, "rate": 54, "life": (0.35, 0.7), "wide": (32, 56), "tall": (26, 45), "at": f"{OUT} * rand(13.0)", "speed": f"{OUT} * 12.0", "falls": -90,
                  "size": THICK, "tilt": 180, "colour": DUST, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
        "Light": {"light": 100.0, "rate": 5, "life": (0.4, 0.4), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "colour": f"{ICE} * 1.3", "follows": True,
                  "alpha": "sin({age} * 3.14159)", "grow": "1.0"},
    },
    # AND FALLS APART where it strikes or its way ends: it only sinks, and the light goes out.
    "NS_Death_Ball_Falls": {
        "Dust": dust(14, (0.4, 0.8), (28, 52), f"{OUT} * 10.0", f"{OUT} * (40.0 + rand(60.0))", "0.7 * (1.0 - {age})", drag=2.2, falls=-260, size=THICK),
        "Grit": {"material": CHIP, "burst": 26, "life": (0.4, 0.75), "wide": (3, 8), "tall": (3, 9), "size": THICK, "at": f"{OUT} * rand(26.0) + float3(0.0, 0.0, (rand(2.0) - 1.0) * 20.0)", "speed": f"{OUT} * (30.0 + rand(130.0))",
                 "falls": -820, "tilt": 180, "spin": 300, "colour": f"{DUST} * 1.4", "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Light": {"light": 100.0, "burst": 1, "life": (0.2, 0.2), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 0)", "colour": f"{ICE} * 1.6",
                  "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0 - 0.1 * {age}"},
    },
    # GRASPING DEAD, 300 cm: the floor breaks open all over the circle where the arms come out, and a low line of dust jumps at its edge.
    "NS_Death_Hands_Out": {
        "Open": {"material": TORN, "burst": 26, "life": (1.6, 2.6), "wide": (30, 62), "tall": (24, 48), "size": THICK, "at": f"{OUT} * (285.0 * sqrt({ALONG})) + float3(0.0, 0.0, 1.0)",
                 "floor": True, "tilt": 180, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
        "Earth": earth(110, (0.45, 0.85), f"{OUT} * (285.0 * sqrt({ALONG})) + " + effects.on_the_floor("6.0"), f"{OUT} * rand(70.0) + float3(0.0, 0.0, 130.0 + rand(270.0))", size=THICK),
        "Dust": dust(30, (0.45, 0.85), (60, 104), f"{OUT} * (270.0 * sqrt({ALONG})) + " + effects.on_the_floor("16.0"), f"{OUT} * 24.0 + float3(0.0, 0.0, 40.0 + rand(50.0))",
                     "0.5 * (1.0 - {age})", drag=2.6, size=THICK),
        "Edge": dust(36, (0.3, 0.55), (36, 60), f"{OUT} * (276.0 + rand(20.0)) + " + effects.on_the_floor("10.0"), f"{OUT} * 10.0", "0.55 * sin({age} * 3.14159)", size=THICK),
    },
    # MARROW LANCE, 120 cm to each side, on what flies: the floor breaks open ahead of the bones, and dust is pressed out beside them.
    "NS_Death_Marrow": {
        "Open": {"material": TORN, "rate": 60, "life": (1.2, 1.7), "wide": (50, 90), "tall": (30, 56), "size": THICK, "at": "float3(30.0 - rand(80.0), (rand(2.0) - 1.0) * 60.0, 1.0)",
                 "floor": True, "tilt": 180, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
        "Crumbs": {"material": "MI_FX_Chunk", "rate": 170, "life": (0.4, 0.75), "wide": (5, 14), "tall": (6, 17), "size": THICK,
                   "at": "float3(30.0 - rand(80.0), (rand(2.0) - 1.0) * 90.0, 0.0) + " + effects.on_the_floor("5.0"),
                   "speed": "float3(rand(160.0), (rand(2.0) - 1.0) * 130.0, 130.0 + rand(260.0))", "falls": -980, "drag": 0.3, "tilt": 180, "spin": 420, "colour": EARTH,
                   "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": DUSTY, "rate": 46, "life": (0.5, 0.9), "wide": (70, 120), "tall": (40, 66), "size": THICK,
                 "at": "float3(-rand(90.0), (rand(2.0) - 1.0) * 86.0, 0.0) + " + effects.on_the_floor("18.0"), "speed": "float3(30.0, (rand(2.0) - 1.0) * 90.0, 24.0)", "drag": 2.4,
                 "tilt": 180, "colour": DUST, "alpha": "0.45 * (1.0 - {age})", "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
    },
    # WRAITHWALK, on the user while they are a wraith: threads of black cloth and thin breath stream out behind (-X). For a body 180 cm high.
    "NS_Death_Wraith": {
        "Threads": {"material": BREATH, "rate": 34, "life": (0.35, 0.65), "wide": (5, 10), "tall": (60, 120), "at": f"{OUT} * rand(20.0) + float3(-14.0, 0.0, -80.0 + rand(130.0))",
                    "speed": "float3(-160.0 - rand(130.0), (rand(2.0) - 1.0) * 26.0, -16.0)", "drag": 1.2, "along": True, "colour": "float3(0.016, 0.016, 0.018)",
                    "alpha": "0.9 * (1.0 - {age} * {age})", "grow": "1.0 - 0.4 * {age}", "behind": True},
        "Breath": {"material": BREATH, "rate": 16, "life": (0.5, 0.9), "wide": (24, 44), "tall": (60, 110), "at": f"{OUT} * rand(24.0) + float3(-20.0, 0.0, -84.0 + rand(50.0))",
                   "speed": "float3(-70.0 - rand(60.0), 0.0, 6.0)", "along": True, "colour": f"{ICE} * 0.3 + 0.12", "alpha": "0.4 * sin({age} * 3.14159)",
                   "grow": f"0.6 + 0.6 * {EASE}", "behind": True},
    },
    # GRAVE MOUTH'S EDGE BREATHES, 200 cm: earth crumbles off it inward, and cold breath lies over the opening. For as long as it is open.
    "NS_Death_Mouth_Edge": {
        "Crumbs": {"material": "MI_FX_Chunk", "rate": 30, "life": (0.4, 0.7), "wide": (4, 11), "tall": (5, 13), "size": THICK, "at": f"{OUT} * (150.0 + rand(34.0)) + " + effects.on_the_floor("8.0"),
                   "speed": f"{OUT} * (-40.0 - rand(70.0)) + float3(0.0, 0.0, 40.0 + rand(70.0))", "falls": -760, "tilt": 180, "spin": 260, "colour": EARTH,
                   "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Breath": {"material": DUSTY, "rate": 13, "life": (0.9, 1.5), "wide": (70, 120), "tall": (26, 46), "size": THICK, "at": f"{OUT} * rand(120.0) + " + effects.on_the_floor("12.0"),
                   "speed": f"{OUT} * 20.0 + float3(0.0, 0.0, 14.0)", "tilt": 12, "colour": MIST, "alpha": "0.3 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}"},
        "Light": {"light": 220.0, "rate": 3, "life": (0.8, 0.8), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, -20)", "colour": f"{ICE} * 1.2", "follows": True,
                  "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"},
    },
    # THE SWORD'S BASIC CUT, 220 cm and level, turned half round by the game for the cut back: a narrow dull arc, its edge a thread, fine dust off it.
    "NS_Death_Sword_Cut": {
        "Shade": edge(182.0, 0.96, 0.07, 0.13, 46.0, "float3(0.044, 0.044, 0.047)", 32, behind=True),
        # WIDE IN ITS MIDDLE and thin at both ends: a thread alone is lost on the dark stone.
        "Edge": edge(208.0, 0.96, 0.07, 0.10, 12.0, f"{COLD} * 1.1", 38) | {"size": f"float2({effects.S} * (0.12 + 0.88 * sin({effects.swept(38, 0.96)[0]} * 3.14159)), {effects.S})"},
        "Dust": effects.rising(effects.torn(16, 200.0, 0.9, 0.07, 20.0, 80.0, material=DUSTY, life=(0.3, 0.55), wide=(20, 36), tall=(16, 28), drag=2.4, falls=-120,
                                            colour=DUST, alpha="0.5 * (1.0 - {age})", grow=f"0.4 + 0.7 * {EASE}", behind=True), "rand(30.0) - 5.0"),
    },
    # COLD BLOOD CREEPS UP THE BLADE, 100 cm along X from the grip to the point, once: drops that crawl and stay, near black.
    "NS_Death_Creeps": {
        "Blood": {"material": DROP, "burst": 54, "life": (0.5, 0.9), "wide": (3, 6), "tall": (10, 20), "size": f"float2({THICK}, {THICK})", "at": f"float3({ALONG} * 40.0, (rand(2.0) - 1.0) * 2.6, 0.0)",
                  "speed": f"float3(30.0 + {ALONG} * 95.0, 0.0, 0.0)", "follows": True, "along": True, "colour": BLACK_BLOOD, "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age} * {age} * {age})",
                  "grow": "1.0 - 0.1 * {age}"},
        "Cold": {"material": BREATH, "burst": 10, "after": 0.15, "life": (0.4, 0.7), "wide": (12, 20), "tall": (24, 42), "size": f"float2({THICK}, {THICK})", "at": f"float3({ALONG} * 95.0, 0.0, -2.0)",
                 "speed": "float3(4.0, 0.0, -16.0)", "follows": True, "along": True, "colour": f"{ICE} * 0.35 + 0.14", "alpha": "0.5 * sin({age} * 3.14159)", "grow": "0.7 + 0.5 * {age}"},
    },
    # A KILL FEEDS IT: blood runs over the floor along X, 400 cm, from the dead to the user. IT ARRIVES in half a second.
    "NS_Death_Blood_Runs": {
        "Runs": {"material": DROP, "burst": 34, "life": (0.5, 0.5), "wide": (6, 12), "tall": (30, 60), "at": f"float3({ALONG} * -40.0, (rand(2.0) - 1.0) * 9.0 * {effects.BESIDE}, 2.0)",
                 "speed": "float3(800.0, 0.0, 0.0)", "follows": True, "floor": True, "size": f"float2({THICK}, {THICK})", "along": True, "colour": BLACK_BLOOD,
                 "alpha": "min(1.0, {age} * 9.0)", "grow": "1.0 - 0.3 * {age}"},
        "Wet": {"material": TORN, "burst": 22, "life": (0.7, 1.1), "wide": (22, 40), "tall": (12, 20), "at": f"float3({ALONG} * 390.0, (rand(2.0) - 1.0) * 7.0 * {effects.BESIDE}, 1.0)",
                "floor": True, "follows": True, "size": f"float2({THICK}, {THICK})", "colour": BLACK_BLOOD, "alpha": "0.8 * sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}", "behind": True},
    },
    # MERCY STROKE'S LINE, on the enemy's chest, X out of it: one thin dull stroke from its shoulder down to its hip. It lies still until the blade falls.
    "NS_Death_Line": {
        "Line": {"material": EDGE, "rate": 30, "life": (0.12, 0.12), "wide": (4, 5), "tall": (112, 118), "at": "float3(0.0, 0.0, 0.0)", "speed": "float3(0.0, 0.62, -0.78)", "follows": True,
                 "along": True, "colour": f"{COLD} * 0.8", "alpha": "0.6 * sin({age} * 3.14159)", "grow": "1.0 - 0.01 * {age}"},
        "Shade": {"material": BREATH, "rate": 18, "life": (0.16, 0.16), "wide": (14, 17), "tall": (120, 128), "at": "float3(-1.0, 0.0, 0.0)", "speed": "float3(0.0, 0.62, -0.78)", "follows": True,
                  "along": True, "colour": "float3(0.014, 0.014, 0.016)", "alpha": "0.7 * sin({age} * 3.14159)", "grow": "1.0 - 0.01 * {age}", "behind": True},
    },
    # AND THE BLADE FALLS ON IT, 250 cm: a narrow upright arc from above the head to the floor.
    "NS_Death_Mercy": {
        "Shade": upright(edge(196.0, 0.95, 0.07, 0.16, 56.0, "float3(0.040, 0.040, 0.043)", 30, behind=True)),
        "Edge": upright(edge(232.0, 0.95, 0.07, 0.12, 8.0, f"{COLD} * 1.2", 38)),
        "Dust": dust(12, (0.4, 0.75), (30, 54), "float3(140.0, 0.0, -70.0)", f"{OUT} * (40.0 + rand(50.0))", "0.5 * (1.0 - {age})", follows=True, after=0.06, drag=2.2, falls=-150),
    },
    # PALE STRIDE'S CUT rises as the front foot lands, 180 cm before a body of 180: the same upright arc from below, brighter toward its upper end.
    "NS_Death_Cut_Up": {
        "Shade": upright(edge(150.0, 0.95, 0.08, 0.14, 44.0, "float3(0.044, 0.044, 0.047)", 28, behind=True), rises=True),
        "Edge": upright(edge(174.0, 0.95, 0.08, 0.11, 7.0, f"{COLD} * 1.25", 36), rises=True),
        "Dust": dust(9, (0.35, 0.65), (26, 46), "float3(90.0, 0.0, -80.0)", f"{OUT} * (30.0 + rand(40.0)) + float3(0.0, 0.0, 40.0)", "0.5 * (1.0 - {age})", follows=True, drag=2.2),
    },
    # DANSE MACABRE, on the user: dust is swept off the floor round the two, 150 cm, from the right to the left, and black threads of the cloth with it.
    "NS_Death_Whirls": {
        "Dust": {"material": DUSTY, "rate": 26, "life": (0.4, 0.75), "wide": (50, 90), "tall": (26, 46), "at": f"{OUT} * (80.0 + rand(60.0)) + " + effects.on_the_floor("14.0"),
                 "speed": f"float3(sin({effects.ROUND}), -cos({effects.ROUND}), 0.0) * (110.0 + rand(120.0))", "drag": 1.8, "tilt": 16, "colour": DUST, "alpha": "0.4 * sin({age} * 3.14159)",
                 "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
        "Threads": {"material": BREATH, "rate": 18, "life": (0.25, 0.45), "wide": (5, 9), "tall": (44, 90), "at": f"{OUT} * (50.0 + rand(40.0)) + float3(0.0, 0.0, -60.0 + rand(100.0))",
                    "speed": f"float3(sin({effects.ROUND}), -cos({effects.ROUND}), 0.0) * (170.0 + rand(130.0))", "along": True, "colour": "float3(0.016, 0.016, 0.018)",
                    "alpha": "0.85 * sin({age} * 3.14159)", "grow": "1.0 - 0.1 * {age}"},
    },
    # DEATH WARRANT'S SCRATCH, 200 cm along X from the user toward the enemy: one narrow line torn into the floor, grit off the point.
    "NS_Death_Scratch": {
        "Line": {"material": TORN, "burst": 26, "life": (1.0, 1.5), "wide": (16, 26), "tall": (4, 8), "at": f"float3(50.0 + {ALONG} * 150.0, (rand(2.0) - 1.0) * 1.5 * {effects.BESIDE}, 1.0)", "floor": True,
                 "size": THICK, "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}", "behind": True},
        "Grit": earth(24, (0.3, 0.55), f"float3(50.0 + {ALONG} * 150.0, 0.0, 0.0) + " + effects.on_the_floor("2.0"), f"{OUT} * rand(50.0) + float3(60.0, 0.0, 60.0 + rand(110.0))", wide=(2, 6), tall=(3, 7),
                      size=THICK),
        "Dust": dust(8, (0.35, 0.6), (22, 38), f"float3(50.0 + {ALONG} * 150.0, 0.0, 0.0) + " + effects.on_the_floor("8.0"), "float3(20.0, 0.0, 26.0)", "0.5 * (1.0 - {age})", drag=2.0, size=THICK),
    },
    # AND THE GRAVE THAT FOLLOWS ITS HOLDER, X the way they go: earth crumbles in at the front and falls back in behind. For a body 180 cm high, middle at the body's.
    "NS_Death_Follows": {
        "Tears": {"material": "MI_FX_Chunk", "rate": 26, "life": (0.3, 0.55), "wide": (4, 11), "tall": (5, 13), "at": "float3(-14.0, (rand(2.0) - 1.0) * 22.0, -86.0)",
                  "speed": "float3(20.0 + rand(40.0), (rand(2.0) - 1.0) * 60.0, 60.0 + rand(110.0))", "falls": -900, "tilt": 180, "spin": 320, "colour": EARTH,
                  "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Fills": {"material": DUSTY, "rate": 12, "life": (0.5, 0.9), "wide": (40, 68), "tall": (20, 36), "at": "float3(-110.0 - rand(30.0), (rand(2.0) - 1.0) * 18.0, -80.0)",
                  "speed": "float3(0.0, 0.0, 12.0)", "tilt": 16, "colour": f"{DUST} * 0.7", "alpha": "0.45 * sin({age} * 3.14159)", "grow": f"0.6 + 0.5 * {EASE}", "behind": True},
    },
}

#: THE FIST'S AND THE WHIP'S, 2026-12-25. Juice of nightshade: near black green, wet for a moment.
#: Old bone as the Whip and the Fist show it, YELLOW-GREY: `BONE` with a third of its colour taken out, at the same brightness.
GREY_BONE = "lerp(float3(0.279, 0.243, 0.180), float3(0.663, 0.591, 0.465), rand(1.0))"
#: Bottle green, nearly black.
BOTTLE = "lerp(float3(0.006, 0.020, 0.009), float3(0.022, 0.085, 0.034), rand(1.0))"
JUICE = "lerp(float3(0.008, 0.016, 0.005), float3(0.040, 0.072, 0.016), rand(1.0))"
SYSTEMS |= {
    # THE FIST'S BASIC BLOW, X the way it went: grey dust jumps off the knuckles in a small fan, and one small cold glint.
    "NS_Death_Knuckles": {
        # FOR EVERY BLOW a burst as wide as a chest, pale in its middle, and gone in a quarter of a second.
        "Burst": dust(26, (0.2, 0.3), (40, 66), f"float3(-27.0, 0.0, 24.0) + {OUT} * rand(12.0)", f"float3(-40.0, 0.0, 0.0) + float3(0.0, cos({effects.ROUND}), sin({effects.ROUND})) * (110.0 + rand(130.0))",
                      "0.95 * (1.0 - {age} * {age})", follows=True, drag=3.0),
        "Pale": dust(9, (0.16, 0.24), (30, 46), f"float3(-31.0, 0.0, 24.0) + {OUT} * rand(7.0)", f"float3(-60.0, 0.0, 0.0) + float3(0.0, cos({effects.ROUND}), sin({effects.ROUND})) * 50.0",
                     "0.9 * (1.0 - {age} * {age})", follows=True, drag=3.0, colour="float3(0.440, 0.425, 0.390)", behind=False),
        "Dust": dust(18, (0.28, 0.5), (34, 62), f"float3(-27.0, 0.0, 24.0) + {OUT} * 6.0", f"float3(-60.0 - rand(90.0), 0.0, 0.0) + float3(0.0, cos({effects.ROUND}), sin({effects.ROUND})) * (70.0 + rand(120.0))",
                     "0.95 * (1.0 - {age})", follows=True, drag=4.0, falls=-140),
        "Grit": {"material": CHIP, "burst": 20, "life": (0.25, 0.5), "wide": (4, 8), "tall": (6, 12), "at": f"float3(-27.0, 0.0, 24.0) + {OUT} * 5.0", "follows": True,
                 "speed": f"float3(-80.0 - rand(120.0), 0.0, 40.0) + float3(0.0, cos({effects.ROUND}), sin({effects.ROUND})) * (60.0 + rand(180.0))", "falls": -700, "drag": 1.0,
                 "tilt": 180, "spin": 400, "colour": STONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Glint": {"material": BREATH, "burst": 2, "life": (0.13, 0.13), "wide": (34, 40), "tall": (40, 48), "at": "float3(-31.0, 0.0, 24.0)", "follows": True, "tilt": 90,
                  "colour": f"{COLD} * 1.3", "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
    },
    # STALKS BREAK OUT OF A SKIN, on a body 180 cm high, X out of it: dark drops and bits of dead stalk thrown out of the wound.
    "NS_Death_Drips": {
        "Drops": {"material": DROP, "burst": 30, "life": (0.35, 0.65), "wide": (10, 18), "tall": (20, 40), "at": f"float3(8.0, 0.0, 0.0) + {OUT} * 8.0", "follows": True, "along": True,
                  "speed": "float3(70.0 + rand(140.0), (rand(2.0) - 1.0) * 110.0, 20.0 + rand(120.0))", "falls": -640, "colour": f"{JUICE} * 1.6", "alpha": "1.0 - {age} * {age} * {age} * {age}",
                  "grow": "1.0 - 0.2 * {age}"},
        "Bits": {"material": CHIP, "burst": 18, "life": (0.35, 0.65), "wide": (4, 7), "tall": (12, 28), "at": f"float3(8.0, 0.0, 0.0) + {OUT} * 6.0", "follows": True,
                 "speed": "float3(60.0 + rand(110.0), (rand(2.0) - 1.0) * 130.0, 30.0 + rand(120.0))", "falls": -500, "drag": 1.2, "tilt": 180, "spin": 500, "colour": STRAW,
                 "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(8, (0.25, 0.5), (32, 56), "float3(12.0, 0.0, 0.0)", "float3(60.0 + rand(40.0), (rand(2.0) - 1.0) * 60.0, 0.0)", "0.5 * (1.0 - {age})", follows=True, drag=3.0),
    },
    # THE HEMLOCK LEAVES THE FISTS and runs to one enemy, 400 cm along X: dry crumbs of it, close over the floor and up at the end. Half a second.
    "NS_Death_Hemlock_Goes": {
        "Crumbs": {"material": CHIP, "burst": 46, "life": (0.5, 0.5), "wide": (3, 6), "tall": (8, 18), "at": f"float3({ALONG} * -60.0, (rand(2.0) - 1.0) * 12.0 * {effects.BESIDE}, (rand(2.0) - 1.0) * 9.0)",
                   "speed": "float3(800.0, 0.0, 0.0)", "follows": True, "tilt": 180, "spin": 600, "size": THICK, "colour": STRAW, "alpha": "min(1.0, {age} * 8.0)", "grow": "1.0 - 0.1 * {age}"},
        # ITS GREEN IS FLECKS, not dust: a place this small has no cloud, and with the dust the poison's colour was gone (2026-12-31).
        "Green": {"material": CHIP, "burst": 30, "life": (0.5, 0.6), "wide": (5, 9), "tall": (7, 14), "at": f"float3({ALONG} * -60.0, (rand(2.0) - 1.0) * 10.0 * {effects.BESIDE}, 0.0)",
                  "speed": "float3(760.0, 0.0, 0.0)", "follows": True, "tilt": 180, "spin": 420, "size": THICK, "colour": f"{JUICE} * 2.5", "alpha": "min(1.0, {age} * 8.0)", "grow": "1.0 - 0.1 * {age}"},
    },
    # WHAT FALLS OFF THE STALKS ROUND A FIST where the arm moves fast, along that way.
    "NS_Death_Stalk_Crumbs": {
        "Straw": {"material": CHIP, "burst": 14, "life": (0.4, 0.75), "wide": (3, 6), "tall": (10, 22), "at": f"{OUT} * 11.0 + float3(0.0, 0.0, rand(16.0) - 8.0)",
                  "speed": f"float3(50.0 + rand(80.0), 0.0, 20.0) + {OUT} * (20.0 + rand(50.0))", "falls": -620, "drag": 0.8, "tilt": 180, "spin": 460, "colour": f"{STRAW} * 1.8",
                  "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(5, (0.3, 0.5), (22, 38), f"{OUT} * 8.0", f"{OUT} * 40.0", "0.6 * (1.0 - {age})", drag=2.6, falls=-80),
    },
    # A NOOSE DRAGS OVER THE FLOOR, 100 cm: dust and grit along the whole rope, thrown up and a little inward. Played again for each width it passes.
    "NS_Death_Sweeps": {
        # PALE, AND ON THE ROPE'S OUTER SIDE all round: at 12 metres the dust was as dark as the floor, and nobody saw it (2026-12-25).
        "Ring": dust(150, (0.35, 0.65), (46, 84), f"{OUT} * (99.0 + rand(9.0)) + " + effects.on_the_floor("8.0"), f"{OUT} * (4.0 + rand(16.0)) + float3(0.0, 0.0, 12.0 + rand(26.0))",
                     "0.85 * (1.0 - {age})", drag=2.2, falls=-120, size=THICK, tilt=40, colour="lerp(float3(0.150, 0.144, 0.130), float3(0.420, 0.400, 0.355), rand(1.0))"),
        "Grit": earth(60, (0.3, 0.55), f"{OUT} * (98.0 + rand(6.0)) + " + effects.on_the_floor("3.0"), f"{OUT} * (4.0 + rand(18.0)) + float3(0.0, 0.0, 18.0 + rand(34.0))", size=THICK, wide=(3, 7), tall=(3, 8), falls=-200,
                      material=CHIP, colour=STONE),
    },
    # GRAVETOUCH'S DEAD BURST, 100 cm: bone splinters as far as the burst strikes, low and flat, and they lie there a moment. NO DUST CLOUD hides who is struck.
    "NS_Death_Splinters": {
        # THE SPLINTERS THEMSELVES ARE MODELS (`THROWN` in `generate_death_signs.py`): flat pictures of them looked like leaves (seen 2026-12-25). Here is what flies with them.
        "Blood": {"material": DROP, "burst": 46, "life": (0.4, 0.7), "wide": (12, 24), "tall": (24, 50), "size": THICK, "at": f"{OUT} * 6.0", "along": True,
                  "speed": f"{OUT} * {UNEVEN} * (120.0 + rand(190.0)) + float3(0.0, 0.0, 40.0 + rand(120.0))", "drag": 2.0, "falls": -520, "colour": BLACK_BLOOD,
                  "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Dust": dust(26, (0.35, 0.65), (56, 96), f"{OUT} * 14.0 + " + effects.on_the_floor("14.0"), f"{OUT} * {UNEVEN} * (150.0 + rand(90.0))", "0.7 * (1.0 - {age})", drag=3.0, size=THICK),
    },
    # QUIETUS CLOSES A WOUND, on a body 180 cm high: what was in it runs together at the chest, bursts as grey dust and falls. Drawn together first, so that one sees it END.
    "NS_Death_Closes": {
        "Drawn": {"material": DROP, "burst": 26, "life": (0.13, 0.13), "wide": (5, 10), "tall": (26, 52), "at": f"{OUT} * (52.0 + rand(26.0)) + float3(0.0, 0.0, -30.0 + rand(70.0))",
                  "speed": f"{OUT} * -400.0", "along": True, "colour": BLACK_BLOOD, "alpha": "min(1.0, 0.4 + {age})", "grow": "1.0 - 0.4 * {age}"},
        "Bursts": dust(20, (0.35, 0.75), (34, 62), f"{OUT} * 14.0 + float3(0.0, 0.0, -30.0 + rand(75.0))", f"{OUT} * (120.0 + rand(130.0)) + float3(0.0, 0.0, rand(50.0) - 10.0)",
                       "0.85 * (1.0 - {age})", after=0.13, drag=3.0, falls=-150),
        "Flakes": {"material": CHIP, "burst": 20, "after": 0.13, "life": (0.45, 0.8), "wide": (3, 7), "tall": (5, 12), "at": f"{OUT} * 16.0 + float3(0.0, 0.0, -20.0 + rand(60.0))",
                   "speed": f"{OUT} * (60.0 + rand(130.0)) + float3(0.0, 0.0, 20.0 + rand(90.0))", "falls": -420, "drag": 1.4, "tilt": 180, "spin": 360, "colour": STONE,
                   "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # AND ITS ENCHANTMENT: that dust runs over the floor into the one that was struck, 400 cm along X. IT ARRIVES in four tenths of a second.
    "NS_Death_Dust_Runs": {
        "Runs": {"material": DUSTY, "burst": 90, "life": (0.4, 0.46), "wide": (64, 110), "tall": (44, 76), "at": f"float3({ALONG} * -80.0, (rand(2.0) - 1.0) * 14.0 * {effects.BESIDE}, 0.0) + " + effects.on_the_floor("9.0"),
                 "speed": "float3(1000.0, 0.0, 0.0)", "follows": True, "tilt": 12, "size": THICK, "colour": "lerp(float3(0.170, 0.163, 0.147), float3(0.460, 0.440, 0.390), rand(1.0))", "alpha": "0.95 * min(1.0, {age} * 7.0) * (1.0 - 0.25 * {age})",
                 "grow": "1.0 - 0.3 * {age}"},
        # AND STRIKES into the one it runs to, where it ends.
        "Strikes": dust(26, (0.3, 0.6), (44, 78), f"float3(392.0, 0.0, 0.0) + {OUT} * 14.0 + " + effects.on_the_floor("60.0"), f"{OUT} * (60.0 + rand(90.0)) + float3(-30.0, 0.0, 30.0 + rand(70.0))", "0.9 * (1.0 - {age})", after=0.38,
                        follows=True, drag=3.0, size=THICK, colour="lerp(float3(0.170, 0.163, 0.147), float3(0.460, 0.440, 0.390), rand(1.0))"),
        "Drops": {"material": DROP, "burst": 16, "life": (0.4, 0.4), "wide": (11, 18), "tall": (36, 66), "at": f"float3({ALONG} * -60.0, (rand(2.0) - 1.0) * 10.0 * {effects.BESIDE}, 2.0)",
                  "speed": "float3(1000.0, 0.0, 0.0)", "follows": True, "floor": True, "along": True, "size": THICK, "colour": BLACK_BLOOD, "alpha": "min(1.0, {age} * 9.0)", "grow": "1.0 - 0.3 * {age}"},
    },
    # WHERE THE TWO BLADES OF SEVERING RUSH PASS, 200 cm to both sides (Y) and 130 along X: one line cut into the dust of the floor under each blade's tip, laid down again and
    # again. The blades themselves are a sign (`WING` in `generate_death_signs.py`).
    "NS_Death_Edges": {
        **{f"Cut_{side}": {"material": TORN, "burst": 2, "life": (0.9, 1.3), "wide": (11, 17), "tall": (150, 175), "floor": True, "follows": True, "along": True, "at": f"float3(rand(16.0) - 8.0, {way} * (189.0 + rand(3.0)), 1.2)",
                           "speed": "float3(5.0, 0.0, 0.0)", "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.01 * {age}", "behind": True} for side, way in (("Left", "-1.0"), ("Right", "1.0"))},
        **{f"Dust_{side}": dust(8, (0.3, 0.6), (30, 54), f"float3(rand(120.0) - 60.0, {way} * (186.0 + rand(14.0)), 0.0) + " + effects.on_the_floor("8.0"), f"float3(-50.0, {way} * (20.0 + rand(50.0)), 30.0 + rand(60.0))",
                                "0.7 * (1.0 - {age})", follows=True, drag=2.4, falls=-120, colour="lerp(float3(0.110, 0.105, 0.095), float3(0.340, 0.325, 0.290), rand(1.0))") for side, way in (("Left", "-1.0"), ("Right", "1.0"))},
    },
    # A VIAL OF NIGHTSHADE BREAKS, 100 cm: dark green juice jumps out ragged, lies as wide as it strikes and dries black at once, a thin rime at its rim.
    "NS_Death_Juice": {
        # THE JUICE ON THE FLOOR IS A SIGN (`SPILL_SKIN` in `generate_death_signs.py`): it changes its colour as it dries, which no grain can.
        "Jumps": {"material": DROP, "burst": 70, "life": (0.28, 0.48), "wide": (12, 26), "tall": (30, 66), "size": THICK, "at": f"{OUT} * 4.0 + " + effects.on_the_floor("8.0"), "along": True,
                  "speed": f"{OUT} * {UNEVEN} * (230.0 + rand(120.0)) + float3(0.0, 0.0, 50.0 + rand(130.0))", "drag": 1.6, "falls": -760, "colour": BOTTLE,
                  "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
        "Rim": {"material": CHIP, "burst": 60, "after": 0.12, "life": (1.0, 1.7), "wide": (4, 9), "tall": (7, 17), "size": THICK, "floor": True, "tilt": 180,
                "at": f"{OUT} * {UNEVEN} * (90.0 + rand(9.0)) + float3(0.0, 0.0, 2.0)", "colour": RIME, "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age} * {age} * {age})", "grow": "0.6 + 0.4 * min(1.0, {age} * 5.0)"},
        "Glass": {"material": CHIP, "burst": 18, "life": (0.35, 0.6), "wide": (4, 8), "tall": (6, 13), "size": THICK, "at": effects.on_the_floor("8.0"),
                  "speed": f"{OUT} * (60.0 + rand(160.0)) + float3(0.0, 0.0, 90.0 + rand(120.0))", "falls": -800, "tilt": 180, "spin": 700, "colour": "float3(0.170, 0.200, 0.165)",
                  "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
    },
    # WHERE THE LASH OF VERTEBRAE SNAPS, on a body 180 cm high, X the way it came: bone dust and a few splinters off the tip.
    "NS_Death_Snap": {
        "Dust": dust(16, (0.25, 0.5), (30, 56), f"float3(-27.0, 0.0, 26.0) + {OUT} * 5.0", f"{OUT} * (60.0 + rand(120.0)) + float3(30.0, 0.0, 20.0)", "0.7 * (1.0 - {age})", follows=True, drag=3.6, falls=-150, colour=f"{GREY_BONE} * 0.7"),
        "Splinters": {"material": CHIP, "burst": 22, "life": (0.3, 0.55), "wide": (4, 8), "tall": (11, 26), "at": f"float3(-27.0, 0.0, 26.0) + {OUT} * 4.0", "follows": True,
                      "speed": f"{OUT} * (90.0 + rand(220.0)) + float3(-40.0, 0.0, 40.0 + rand(120.0))", "falls": -700, "drag": 1.2, "tilt": 180, "spin": 600, "colour": GREY_BONE,
                      "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # DEATH GRIP THROWS instead of dragging: a dull gust from the user to the enemy, 400 cm along X and low.
    "NS_Death_Gust": {
        "Runs": {"material": DUSTY, "burst": 26, "life": (0.24, 0.42), "wide": (90, 150), "tall": (34, 58), "at": f"float3(20.0 + {ALONG} * 60.0, (rand(2.0) - 1.0) * 42.0 * {effects.BESIDE}, (rand(2.0) - 1.0) * 26.0)",
                 "speed": "float3(900.0 + rand(500.0), 0.0, 0.0)", "drag": 1.4, "follows": True, "along": True, "size": THICK, "colour": f"{DUST} * 0.9", "alpha": "0.5 * sin({age} * 3.14159)", "grow": f"0.6 + 0.6 * {EASE}",
                 "behind": True},
        "Streaks": {"material": BREATH, "burst": 16, "life": (0.18, 0.3), "wide": (5, 10), "tall": (90, 170), "at": f"float3(20.0 + {ALONG} * 90.0, (rand(2.0) - 1.0) * 46.0 * {effects.BESIDE}, (rand(2.0) - 1.0) * 34.0)",
                    "speed": "float3(1100.0 + rand(500.0), 0.0, 0.0)", "follows": True, "along": True, "size": THICK, "colour": "float3(0.170, 0.172, 0.170)", "alpha": "0.8 * sin({age} * 3.14159)",
                    "grow": "1.0 - 0.1 * {age}"},
    },
    # AND A WALL STOPS IT, X into the wall: broken plaster falls off it. For a body 180 cm high.
    "NS_Death_Plaster": {
        "Plates": {"material": CHIP, "burst": 30, "life": (0.4, 0.75), "wide": (6, 17), "tall": (7, 20), "at": f"float3(-3.0, cos({effects.ROUND}) * rand(46.0), sin({effects.ROUND}) * rand(60.0))", "follows": True,
                   "speed": f"float3(-60.0 - rand(160.0), cos({effects.ROUND}) * 90.0, 20.0 + rand(80.0))", "falls": -900, "tilt": 180, "spin": 360, "colour": f"{STONE} * 1.3", "alpha": "1.0 - {age} * {age} * {age} * {age}",
                   "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(14, (0.4, 0.8), (54, 92), f"float3(-8.0, cos({effects.ROUND}) * 40.0, sin({effects.ROUND}) * 50.0)", f"float3(-90.0, cos({effects.ROUND}) * 90.0, sin({effects.ROUND}) * 60.0)",
                     "0.7 * (1.0 - {age})", follows=True, drag=2.8, falls=-60, colour=f"{STONE} * 0.8"),
    },
    # THE NOOSE HAS SHUT, 100 cm: ONE LOW RING OF DUST JUMPS OFF THE FLOOR in the beat in which they fall. Uneven, and nothing of it is a line.
    "NS_Death_Jumps": {
        "Ring": dust(70, (0.4, 0.8), (54, 96), f"{OUT} * (70.0 + rand(30.0)) + " + effects.on_the_floor("8.0"), f"{OUT} * {UNEVEN} * (70.0 + rand(90.0)) + float3(0.0, 0.0, 70.0 + rand(130.0))",
                     "0.9 * (1.0 - {age})", drag=3.4, falls=-420, size=THICK, tilt=30),
        "Grit": earth(64, (0.35, 0.7), f"{OUT} * (40.0 + rand(60.0)) + " + effects.on_the_floor("3.0"), f"{OUT} * (30.0 + rand(90.0)) + float3(0.0, 0.0, 90.0 + rand(190.0))", size=THICK, wide=(4, 9), tall=(4, 10), material=CHIP, colour=STONE),
    },
    # THE ROT IS TORN OFF LIKE A RAG and slaps onto the next, 400 cm along X, in 0.36 seconds. THE RAG IS A SIGN (`RAG` in `generate_death_signs.py`); these are the shreds and the
    # wet threads behind it, and the dust as it slaps.
    "NS_Death_Rag": {
        "Torn": dust(18, (0.3, 0.55), (34, 60), f"{OUT} * 12.0", f"{OUT} * (50.0 + rand(80.0)) + float3(80.0, 0.0, 30.0)", "0.8 * (1.0 - {age})", follows=True, drag=3.0, size=THICK, colour="lerp(float3(0.100, 0.102, 0.086), float3(0.290, 0.295, 0.250), rand(1.0))"),
        "Shreds": {"material": CHIP, "burst": 26, "life": (0.34, 0.42), "wide": (9, 18), "tall": (16, 34), "at": f"float3({ALONG} * -70.0, cos({effects.ROUND}) * 14.0 * {effects.BESIDE}, sin({effects.ROUND}) * 14.0)",
                   "speed": "float3(1050.0 + rand(60.0), 0.0, 0.0)", "follows": True, "tilt": 180, "spin": 600, "size": THICK, "colour": "lerp(float3(0.090, 0.092, 0.078), float3(0.300, 0.305, 0.260), rand(1.0))",
                   "alpha": "min(1.0, {age} * 12.0)", "grow": "1.0 - 0.3 * {age}"},
        "Threads": {"material": DROP, "burst": 20, "life": (0.36, 0.42), "wide": (7, 13), "tall": (60, 120), "at": f"float3({ALONG} * -90.0, cos({effects.ROUND}) * 10.0 * {effects.BESIDE}, sin({effects.ROUND}) * 10.0)",
                    "speed": "float3(1080.0, 0.0, 0.0)", "follows": True, "along": True, "size": THICK, "colour": "float3(0.036, 0.036, 0.031)", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Slaps": dust(24, (0.3, 0.6), (46, 80), "float3(394.0, 0.0, 0.0)", f"{OUT} * (70.0 + rand(90.0)) + float3(-40.0, 0.0, 10.0)", "0.85 * (1.0 - {age})", after=0.36, follows=True, drag=3.0, size=THICK,
                      colour="lerp(float3(0.100, 0.102, 0.086), float3(0.290, 0.295, 0.250), rand(1.0))"),
    },
    # RUST AND DUST OFF AN IRON COLLAR as it shuts on a neck, for a body 180 cm high.
    "NS_Death_Shuts": {
        "Flakes": {"material": CHIP, "burst": 38, "life": (0.3, 0.6), "wide": (3, 7), "tall": (4, 10), "at": f"{OUT} * 20.0", "speed": f"{OUT} * (70.0 + rand(150.0)) + float3(0.0, 0.0, 30.0 + rand(90.0))",
                   "falls": -620, "drag": 1.0, "tilt": 180, "spin": 420, "colour": RUST, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(7, (0.25, 0.45), (22, 38), f"{OUT} * 20.0", f"{OUT} * 90.0", "0.6 * (1.0 - {age})", drag=3.0, colour=f"{RUST} * 1.6"),
        "Glint": {"material": BREATH, "burst": 2, "life": (0.08, 0.08), "wide": (22, 26), "tall": (30, 38), "at": "float3(16.0, 0.0, 0.0)", "tilt": 90, "colour": f"{COLD} * 1.1", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
    },
    # THE SPEAR'S THRUST, 300 cm along X at the height of the hand: one thin pale streak that is gone at once, and a pinch of dust where its point stops.
    "NS_Death_Stab": {
        "Shade": {"material": BREATH, "burst": 2, "life": (0.16, 0.2), "wide": (22, 28), "tall": (250, 280), "at": "float3(160.0, 0.0, -2.0)", "speed": "float3(40.0, 0.0, 0.0)", "follows": True,
                  "along": True, "size": THICK, "colour": "float3(0.030, 0.030, 0.033)", "alpha": "0.7 * (1.0 - {age})", "grow": "1.0 - 0.3 * {age}", "behind": True},
        "Streak": {"material": EDGE, "burst": 2, "life": (0.12, 0.16), "wide": (9, 12), "tall": (230, 270), "at": "float3(170.0, 0.0, 0.0)", "speed": "float3(60.0, 0.0, 0.0)", "follows": True,
                   "along": True, "size": THICK, "colour": f"{COLD} * 1.3", "alpha": "1.0 - {age}", "grow": "1.0 - 0.5 * {age}"},
        "Trail": {"material": WISP, "burst": 18, "life": (0.16, 0.2), "wide": (9, 14), "tall": (60, 90), "at": f"float3(50.0 + {ALONG} * 230.0, (rand(2.0) - 1.0) * 2.0 * {effects.BESIDE}, (rand(2.0) - 1.0) * 2.0)",
                  "speed": "float3(40.0, 0.0, 0.0)", "follows": True, "along": True, "size": THICK, "colour": TRAIL, "alpha": "0.95 * (1.0 - {age} * {age})", "grow": "1.0 - 0.3 * {age}"},
        "Pinch": dust(9, (0.35, 0.65), (26, 46), "float3(286.0, 0.0, 0.0)", f"{OUT} * (40.0 + rand(60.0)) + float3(80.0, 0.0, 20.0)", "0.7 * (1.0 - {age})", drag=3.0, falls=-140, follows=True, size=THICK),
        "Grit": earth(10, (0.3, 0.5), f"float3(286.0, 0.0, 0.0) + {OUT} * 6.0", f"{OUT} * (50.0 + rand(90.0)) + float3(90.0, 0.0, 60.0)", follows=True, wide=(3, 7), tall=(3, 8), size=THICK),
    },
    # A PUFF OF DUST AT THE BUTT of the spear, 200 cm behind the user along X: short, blunt and low.
    "NS_Death_Butt": {
        "Streak": {"material": EDGE, "burst": 1, "life": (0.12, 0.14), "wide": (9, 11), "tall": (120, 130), "at": "float3(110.0, 0.0, 0.0)", "speed": "float3(60.0, 0.0, 0.0)", "follows": True,
                   "along": True, "size": THICK, "colour": f"{COLD} * 1.1", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
        "Puff": dust(16, (0.35, 0.7), (40, 72), "float3(184.0, 0.0, -6.0)", f"{OUT} * (60.0 + rand(90.0)) + float3(120.0, 0.0, 10.0)", "0.75 * (1.0 - {age})", drag=3.2, falls=-130, follows=True, size=THICK),
        "Grit": earth(16, (0.3, 0.55), f"float3(184.0, 0.0, -6.0) + {OUT} * 8.0", f"{OUT} * (60.0 + rand(110.0)) + float3(120.0, 0.0, 70.0)", follows=True, wide=(3, 8), tall=(4, 9), size=THICK),
    },
    # REAPING ARC, 700 cm: THE BLADE IS A SIGN (`SCYTHES` in `generate_death_signs.py`); this is its cold edge, the dust it mows off the whole floor, and dry grass that falls behind it.
    "NS_Death_Reap": {
        "Edge": edge(684.0, 1.0472, 0.17, 0.12, 13.0, f"{COLD} * 1.2", 64, lift=-52.0),
        # EACH PIECE FOR 0.18 SECONDS from when the blade passes it, as wide as the blade.
        "Trail": {"material": WISP, "life": (0.35, 0.36), "wide": (24, 36), "tall": (66, 100), "along": True, "size": THICK, "colour": TRAIL, "grow": "1.0 - 0.1 * {age}"}
                 | swath(110, 1.0472, 0.17, 630.0, 696.0, "38.0", "WAY * 40.0", alpha=f"0.9 * saturate(1.0 - (Particles.Age - frac({NUMBER} * 0.618034) * 0.17) / 0.18) * (1.0 - 0.1 * {{age}})"),
        # THE ASH THE BLADE DRAGS OFF THE FLOOR lies along the scythe's own path before the user: one sprite that lies level, the user at its pivot, the
        # band's rim under the blade's tip, thin where the sweep began and thicker where it ends (`Drag` in `tools/effect_sheet_table.py`; its 0.08 s of blade are
        # the blade's 0.17 s here, so its 0.24 s are played in 0.48). 70 single clouds were "ten lumps strewn about", and one wave of 120 degrees "a
        # lump that stands 1.5 m beside the player; nothing follows the scythe" (the coordinating session, 2026-12-31).
        "Ash": {"material": "MI_Death_Drag", "burst": 1, "life": (0.48, 0.48), "wide": (DRAG_WIDE, DRAG_WIDE), "tall": (DRAG_WIDE, DRAG_WIDE),
                "at": f"float3({DRAG_AHEAD}, 0.0, 0.0) + " + effects.on_the_floor("40.0"), "flat": True, "follows": True, "colour": f"{GREY_DUST} * (0.92 + rand(0.16))",
                "alpha": effects.thins(0.48), "grow": "1.0 + 0.03 * {age}", "behind": True},
        # HALF AS MANY FLAKES and a third darker than they were: 64 bright ones on the outer edge were "the old row of teeth" (2026-12-31).
        "Chaff": earth(32, (0.45, 0.8), "float3(0.0, 0.0, 0.0)", "float3(0.0, 0.0, 0.0)", size=THICK, wide=(3, 6), tall=(12, 26), colour="lerp(float3(0.040, 0.037, 0.027), float3(0.154, 0.144, 0.110), rand(1.0))")
                 | swath(32, 1.0472, 0.17, 170.0, 690.0, "16.0", "WAY * (120.0 + rand(200.0)) + float3(0.0, 0.0, 130.0 + rand(150.0))", alpha="1.0 - {age} * {age} * {age}"),
    },
    # BEHIND A SPEAR THAT FLIES, along X, 100 cm to each side of it: a straight curtain of dust that falls out of its way. NOT IN ITS OWN SPACE: it hangs where the spear was.
    "NS_Death_Lance_Dust": {
        "Falls": {"material": DUSTY, "rate": 130, "life": (0.45, 0.85), "wide": (26, 48), "tall": (34, 62), "at": f"float3(-20.0 - rand(40.0), 0.0, 0.0) + {OUT} * rand(9.0)", "speed": f"{OUT} * rand(24.0)",
                  "falls": -210, "drag": 0.6, "tilt": 180, "size": THICK, "colour": DUST, "alpha": "0.72 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
        "Grains": {"material": CHIP, "rate": 90, "life": (0.4, 0.7), "wide": (2, 5), "tall": (3, 8), "at": f"float3(-10.0 - rand(50.0), 0.0, 0.0) + {OUT} * rand(8.0)", "speed": f"{OUT} * rand(30.0)",
                   "falls": -560, "tilt": 180, "spin": 300, "size": THICK, "colour": BONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Streak": {"material": EDGE, "rate": 34, "life": (0.12, 0.18), "wide": (9, 12), "tall": (200, 260), "at": "float3(-120.0 - rand(40.0), 0.0, 0.0)", "speed": "float3(-120.0, 0.0, 0.0)",
                   "follows": True, "along": True, "size": THICK, "colour": f"{COLD} * 1.05", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}"},
    },
    # AND WHAT IT LEAVES BEHIND, 200 cm along X: ITS OWN EFFECT, because a shot is taken away 0.01 seconds after it lands and what hangs on it goes with it.
    "NS_Death_Lance_Falls": {
        # ALONG THE FLIGHT, SO IT TURNS WITH IT (`follows`): without that it lay along the world's X, in columns across the way (seen 2026-12-26). It is on the floor after 0.7 seconds.
        "Falls": dust(30, (0.55, 0.7), (18, 34), f"float3({ALONG} * 200.0, 0.0, 0.0) + {OUT} * rand(7.0)", f"{OUT} * rand(12.0)", "0.85 * (1.0 - {age} * {age} * {age})", falls=-380, drag=0.0,
                      follows=True, size=THICK, colour=f"{DUST} * 1.7 + 0.05"),
        "Grains": {"material": CHIP, "burst": 14, "life": (0.5, 0.6), "wide": (3, 6), "tall": (3, 9), "at": f"float3({ALONG} * 200.0, 0.0, 0.0) + {OUT} * rand(6.0)", "speed": f"{OUT} * rand(16.0)",
                   "falls": -540, "follows": True, "tilt": 180, "spin": 300, "size": THICK, "colour": BONE, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        # AND LIES THERE HALF A SECOND, a thin pale line with gaps in it. NOT OF `DUSTY`, which fades out so near to the floor (not seen on 2026-12-26).
        "Lies": {"material": TORN, "burst": 22, "after": 0.35, "life": (0.95, 1.15), "wide": (13, 26), "tall": (34, 66), "at": f"float3({ALONG} * 200.0, (rand(2.0) - 1.0) * 5.0, 3.0)", "speed": "float3(4.0, 0.0, 0.0)",
                 "follows": True, "floor": True, "along": True, "size": THICK, "colour": TRAIL, "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age} * {age} * {age} * {age})", "grow": "1.0 - 0.1 * {age}"},
    },
    # DUST RUNS OFF A SPEAR that stands in the floor, for as long as it does. For a body 180 cm high.
    "NS_Death_Runs_Off": {
        "Runs": {"material": DUSTY, "rate": 26, "life": (0.5, 0.9), "wide": (14, 26), "tall": (24, 44), "at": f"{OUT} * rand(7.0) + float3(0.0, 0.0, -60.0 + rand(120.0))", "speed": f"{OUT} * rand(12.0)",
                 "falls": -150, "tilt": 180, "colour": DUST, "alpha": "0.6 * sin({age} * 3.14159)", "grow": "0.7 + 0.4 * {age}", "behind": True},
    },
    # A BLACK IRON BOLT flies along X, 100 cm to each side: a short pale tail and a thread of dust. THE BOLT IS A SIGN.
    "NS_Death_Bolt_Tail": {
        # SHORT: as long as the bolt, 60 cm, and it begins at the bolt's own end.
        "Tail": {"material": EDGE, "rate": 60, "life": (0.09, 0.13), "wide": (10, 14), "tall": (62, 70), "at": "float3(-52.0 - rand(5.0), 0.0, 0.0)", "speed": "float3(-60.0, 0.0, 0.0)", "follows": True,
                 "along": True, "size": THICK, "colour": f"{COLD} * 0.62", "alpha": "0.9 * (1.0 - {age})", "grow": "1.0 - 0.4 * {age}"},
        "Dust": {"material": WISP, "rate": 150, "life": (0.07, 0.11), "wide": (9, 14), "tall": (24, 36), "at": f"float3(-30.0 - rand(44.0), 0.0, 0.0) + {OUT} * rand(4.0)", "speed": "float3(-60.0, 0.0, 0.0)",
                 "follows": True, "along": True, "size": THICK, "colour": TRAIL, "alpha": "0.8 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    # WHERE THE CROSSBOW'S BASIC BOLT STRIKES a body 180 cm high: a pinch of grave dust knocked out of it, light enough to be seen from the game's camera, that falls to the floor.
    "NS_Death_Bolt_Strikes": {
        "Dust": dust(13, (0.55, 0.95), (30, 56), f"{OUT} * 14.0 + float3(-26.0, 0.0, 26.0)", f"{OUT} * 48.0 + float3(-60.0, 0.0, 30.0)", "0.8 * (1.0 - {age} * {age})", drag=1.4, falls=-230)
                | {"colour": TRAIL, "behind": False},
        "Grains": {"material": DROP, "burst": 18, "life": (0.45, 0.75), "wide": (4, 8), "tall": (5, 10), "at": f"{OUT} * 12.0 + float3(-24.0, 0.0, 18.0 + rand(24.0))",
                   "speed": f"{OUT} * (40.0 + rand(80.0)) + float3(-50.0, 0.0, 30.0 + rand(60.0))", "falls": -760, "tilt": 180, "colour": TRAIL,
                   "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
    },
    # A LONG PALE LINE THROUGH EVERY BODY, 600 cm along X: a bolt that stops at none of them.
    "NS_Death_Bolt_Line": {
        "Line": {"material": EDGE, "burst": 3, "life": (0.22, 0.34), "wide": (6, 9), "tall": (540, 600), "at": "float3(300.0, 0.0, 0.0)", "speed": "float3(30.0, 0.0, 0.0)", "follows": True, "along": True,
                 "size": f"float2({THICK}, 1.0)", "colour": f"{COLD} * 1.1", "alpha": "1.0 - {age}", "grow": "1.0 - 0.2 * {age}"},
        "Dust": dust(26, (0.35, 0.7), (18, 34), f"float3({ALONG} * 600.0, 0.0, 0.0) + {OUT} * rand(8.0)", f"{OUT} * 22.0", "0.5 * (1.0 - {age})", drag=1.5, falls=-130, follows=True, size=THICK),
    },
    # WHERE A CANDLE GOES OUT: one thin pale thread that leans and is torn, and is gone in half a second. For a body 180 cm high.
    "NS_Death_Candle_Goes": {
        "Thread": {"material": BREATH, "burst": 5, "life": (0.35, 0.65), "wide": (5, 11), "tall": (26, 52), "at": "(rand(2.0) - 1.0) * float3(2.0, 2.0, 0.0) + float3(0.0, 0.0, rand(10.0))",
                   "speed": "float3((rand(2.0) - 1.0) * 14.0, (rand(2.0) - 1.0) * 14.0, 60.0 + rand(50.0))", "along": True, "drag": 1.0, "colour": "float3(0.300, 0.310, 0.310)",
                   "alpha": "0.75 * sin({age} * 3.14159)", "grow": "0.7 + 0.8 * {age}"},
    },
    # THE SPLINTERS AND DUST where a coffin nail goes into a body that it pins a board to, X out of it. For a body 180 cm high.
    "NS_Death_Nailed": {
        "Splinters": {"material": CHIP, "burst": 34, "life": (0.35, 0.65), "wide": (3, 8), "tall": (10, 28), "at": f"float3(10.0, 0.0, 0.0) + {OUT} * 8.0", "speed": f"{OUT} * (70.0 + rand(150.0)) + float3(120.0, 0.0, 60.0 + rand(90.0))",
                      "falls": -760, "follows": True, "tilt": 180, "spin": 540, "colour": "lerp(float3(0.060, 0.050, 0.038), float3(0.210, 0.185, 0.145), rand(1.0))", "alpha": "1.0 - {age} * {age} * {age}",
                      "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(9, (0.3, 0.6), (30, 52), "float3(12.0, 0.0, 0.0)", f"{OUT} * 70.0 + float3(90.0, 0.0, 10.0)", "0.7 * (1.0 - {age})", drag=2.8, falls=-130, follows=True),
    },
    # BLACK FEATHERS fly off as a crow drops onto a body, sink slowly and turn; and a pinch of dust. For a body 180 cm high, X out of it.
    "NS_Death_Feathers": {
        "Feathers": {"material": CHIP, "burst": 13, "life": (0.55, 1.15), "wide": (4, 8), "tall": (13, 26), "at": f"float3(8.0, 0.0, 6.0) + {OUT} * rand(12.0)",
                     "speed": f"{OUT} * (60.0 + rand(150.0)) + float3(50.0, 0.0, 70.0 + rand(130.0))", "falls": -210, "drag": 2.2, "tilt": 180, "spin": 260, "colour": FEATHER,
                     "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(6, (0.3, 0.55), (28, 46), "float3(10.0, 0.0, 0.0)", f"{OUT} * 80.0 + float3(60.0, 0.0, 10.0)", "0.6 * (1.0 - {age})", drag=2.8, falls=-130),
    },
    # THE FLOCK'S LAST WHEEL, 500 cm: feathers torn off in the sweep, near and far and never in a ring, each going round the way the wings go; and dust off the floor under them.
    "NS_Death_Wheel": {
        "Feathers": {"material": CHIP, "burst": 46, "life": (0.6, 1.25), "wide": (5, 9), "tall": (15, 30), "at": f"{OUT} * (70.0 + rand(390.0)) + float3(0.0, 0.0, -30.0 + rand(70.0))",
                     "speed": f"float3(-sin({effects.ROUND}), cos({effects.ROUND}), 0.0) * (260.0 + rand(420.0)) + float3(0.0, 0.0, 50.0 + rand(120.0))", "falls": -230, "drag": 2.0, "tilt": 180,
                     "spin": 300, "size": THICK, "colour": FEATHER, "alpha": "min(1.0, {age} * 9.0) * (1.0 - {age} * {age} * {age} * {age})", "grow": "1.0 - 0.1 * {age}"},
        "Dust": dust(22, (0.5, 0.95), (90, 150), f"{OUT} * (280.0 + rand(80.0)) + " + effects.on_the_floor("14.0"),
                     f"float3(-sin({effects.ROUND}), cos({effects.ROUND}), 0.0) * (240.0 + rand(260.0))", "0.5 * sin(3.14159 * min(1.0, {age} * 1.05))", drag=1.8, falls=-30, size=THICK),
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
    if effects.claim("DeathInstances"):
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
        unreal.log_error(f"Building Death's effects raised {type(error).__name__}: {error}")
        sys.exit(1)
