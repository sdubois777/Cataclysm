"""Build War's sprite effects: five of its twelve signs, what its traps and gadgets show, and what Sword, Shield and the aura throw up. In the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_war_effects.py

NOT RUN YET (2026-12-23). It runs after `tools/generate_effect_materials.py` and builds with the class of `tools/generate_skill_effects.py`, which says
what each word of an emitter means. It builds what has no file: to build one anew, remove its `.uasset` and run it again.

A MAN COULD HAVE DONE ALL OF IT, so nothing glows (`docs/Skill_Looks.md`, "War"). Light is a spark of a third of a second or the flash of powder. The
colours are our own and not the damage type's: steel, brown earth, dirty smoke, and blood that is nearly black, because red on the floor is a warning.
BLOOD LIES FOR LESS THAN TWO SECONDS; only the drops of an enemy that bleeds go on for as long as it bleeds and walks.

HOW LARGE EACH IS: those named `_Cut`, `_Thrust` and `_Trail` run along their own X, 150, 300 and 400 cm. `_Storm`, `_Half` and `_Round` reach 300, 250 and
250 cm from their middle. `_Jump` throws dust from the floor on a ring of 500 cm. The rest are made for a body 180 cm high and have their middle at its
middle. `CataclysmSkillVisualsWar.cpp` holds these sizes.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402

ALONG, BESIDE, EASE, NUMBER, OUT, PASSED, THICK = (effects.ALONG, effects.BESIDE, effects.EASE, effects.NUMBER, effects.OUT, effects.PASSED, effects.THICK)
on_the_floor = effects.on_the_floor

#: OUR OWN INSTANCES of `M_FX_Sprite`: the shape, the noise, and what differs from its defaults.
STEEL, DROP = "MI_War_Steel", "MI_War_Drop"
INSTANCES = {
    # A BLADE'S STREAK: it covers what is behind it, and its middle is only a little brighter than its edge, so it is metal and no light.
    STEEL: ("T_FX_Comet", "T_FX_Streaks", {"NoiseSpeed": 1.6, "NoiseAmount": 0.8, "Wobble": 0.08, "Softness": 0.2, "Heat": 1.3, "Cover": 0.75, "Slide": 1.0,
                                           "FadeNear": 4.0}),
    # A WET DROP: dull and covering.
    DROP: ("T_FX_Ember", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 0.3, "Heat": 0.6, "Cover": 1.0, "FadeNear": 1.0}),
}

IRON = "float3(0.50, 0.54, 0.60)"
DULL = "float3(0.150, 0.165, 0.190)"
#: White at first and yellow as it cools would need a second colour; a warm white is near enough for a third of a second.
SPARK = "float3(1.0, 0.80, 0.52)"
EARTH = "lerp(float3(0.040, 0.029, 0.019), float3(0.135, 0.100, 0.066), rand(1.0))"
#: Darker and lighter mixed, so that some of it is seen on every floor.
DUST = "lerp(float3(0.055, 0.046, 0.036), float3(0.265, 0.222, 0.168), rand(1.0))"
SMOKE = "lerp(float3(0.045, 0.043, 0.042), float3(0.165, 0.158, 0.148), rand(1.0))"
CHIP = "lerp(float3(0.050, 0.054, 0.060), float3(0.190, 0.205, 0.225), rand(1.0))"
#: A STONE OF THE FLOOR, brown-grey as the floor is and no lighter than it: the game's own pictures of 2026-12-30 showed stones told `CHIP` (which is
#: iron's blue-grey) pale blue at about 150 of 255 over a brown floor of 70. With the chip's material as it is since then, its lit side is seen at
#: about 100 and its shaded side at about 42 (`tools/tests/test_effect_sheets.py`).
STONE = "lerp(float3(0.040, 0.035, 0.030), float3(0.130, 0.115, 0.098), rand(1.0))"
BLOOD = "lerp(float3(0.014, 0.003, 0.003), float3(0.052, 0.008, 0.007), rand(1.0))"
FADES = "1.0 - {age} * {age} * {age} * {age}"
#: WHAT DOES NOT GO ALONG WITH A BODY (no `follows`) stays in the world, and still has to know which way the blow went: the two axes of the effect itself, in
#: the world. FOR PLACES ONLY (`at`). A SPEED IS NEVER BUILT FROM THEM: the engine turns a speed with the effect by itself (`AddVelocity`, whose space is the
#: effect's own), so a speed made of these is turned twice, and at a quarter turn the dust flies back at the player. A speed is a plain
#: float3(ahead, to the right, up). `test_no_speed_is_built_from_the_effects_axes` holds it.
AHEAD, RIGHT = "Engine.Owner.SystemXAxis", "Engine.Owner.SystemYAxis"
#: DARK RED AND NEVER BLACK: what the simulated sheet of blood (`MI_War_Spray`) is told. That material lights it, so it is told lighter than `BLOOD`, and with
#: hardly any green or blue: seen, its shaded side is about (64, 5, 4) of 255, its lit one (104, 12, 8) and the wet light on it at most (116, 15, 10)
#: (`python tools/effect_sheets.py measure`; the coordinating session, 2026-12-31: the brightest place at most (115, 14, 10)).
OLD_BLOOD = "lerp(float3(0.055, 0.0015, 0.0011), float3(0.071, 0.0020, 0.0014), rand(1.0))"
#: HOW FAR THE MIDDLE OF A SHEET OF BLOOD STANDS BEYOND THE WOUND, as a share of the sprite's size: its picture's hind edge is half of it behind the
#: middle and the wound a little inside that edge (`mouth_m` of the sheet's width).
BLOOD_AHEAD = 0.5 - 0.12 / 3.2


def sparks(burst: int, at: str, speed: str, **more) -> dict:
    """Short and hard: metal on metal."""
    return {"material": "MI_FX_Ember", "burst": burst, "life": (0.12, 0.34), "wide": (3, 6), "tall": (18, 40), "at": at, "speed": speed, "drag": 1.6,
            "falls": -900, "along": True, "colour": f"{SPARK} * (3.5 + rand(6.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"} | more


def glint(at: str, wide: float, late: float = 0.0, **more) -> dict:
    """The moment metal meets metal: three frames, small, and it never lights the place."""
    return {"material": "MI_FX_Glow", "burst": 1, "after": late, "life": (0.07, 0.07), "wide": (wide, wide), "tall": (wide, wide), "at": at,
            "colour": f"{SPARK} * 3.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.7 * {age}"} | more


def dust(burst: int, at: str, speed: str, wide: tuple = (70, 120), strong: float = 0.7, **more) -> dict:
    return {"material": "MI_FX_Dust", "burst": burst, "life": (0.4, 0.85), "wide": wide, "tall": (wide[0] * 0.8, wide[1] * 0.8), "at": at, "speed": speed,
            "drag": 3.2, "tilt": 180, "colour": DUST, "alpha": f"{strong} * (1.0 - {{age}})", "grow": f"0.45 + 0.7 * {EASE}", "behind": True} | more


def crumbs(burst: int, at: str, speed: str, colour: str = EARTH, wide: tuple = (6, 15), **more) -> dict:
    return {"material": "MI_FX_Chunk", "burst": burst, "life": (0.4, 0.75), "wide": wide, "tall": (wide[0] * 1.2, wide[1] * 1.3), "at": at, "speed": speed,
            "falls": -980, "drag": 0.3, "tilt": 180, "spin": 460, "colour": colour, "alpha": FADES, "grow": "1.0 - 0.2 * {age}"} | more


def drops(burst: int, at: str, speed: str, **more) -> dict:
    return {"material": DROP, "burst": burst, "life": (0.3, 0.6), "wide": (4, 9), "tall": (11, 26), "at": at, "speed": speed, "falls": -950, "drag": 0.5,
            "along": True, "colour": BLOOD, "alpha": FADES, "grow": "1.0 - 0.3 * {age}"} | more


#: IN A CONE ALONG X, away from the one who struck.
ON = "float3(1.0, (rand(2.0) - 1.0) * 0.55, (rand(2.0) - 0.7) * 0.5)"
#: THE WAY A CUT FROM THE RIGHT GOES where it lands before whoever struck: across him to his left, level. X is away from him, Y his right.
WAY_OF_THE_CUT = "float3(0.0, -1.0, 0.0)"
#: Which side of the bundle a sliver lies on, -0.5 to 0.5, the same at every reading: it leans to that side.
SLIVER_SIDE = f"(frac({effects.NUMBER} * 0.37 + 0.19) - 0.5)"


def sliver(burst: int, wide: tuple, long: str, beside: float, begins: str, life: tuple, colour: str) -> dict:
    """Slivers of a blade's hit: single thin pictures along the blade's way (`WAY_OF_THE_CUT`), each facing the camera.

    `long` is its length in metres (words, so that where it lies can follow from it), `beside` how many cm it may lie off the bundle's line,
    `begins` how many cm along the way its hind end lies from the place struck. One that lies to a side leans to it by up to 7 degrees.
    """
    leans = f"normalize({WAY_OF_THE_CUT} + float3((rand(2.0) - 1.0) * 0.03, 0.0, {SLIVER_SIDE} * 0.24 + (rand(2.0) - 1.0) * 0.02))"
    return {"material": STEEL, "burst": burst, "life": life, "wide": wide, "tall": (100.0, 100.0), "size": f"float2({effects.S}, {effects.S} * {long})", "along": True, "front": True,
            "at": f"float3((rand(2.0) - 1.0) * {beside:.1f}, 0.0, {SLIVER_SIDE} * {2.0 * beside:.1f}) + {WAY_OF_THE_CUT} * ({begins} + 50.0 * {long})",
            "speed": f"{leans} * 160.0", "colour": colour, "alpha": "1.0 - {age} * {age} * {age}", "grow": "1.0 - 0.25 * {age}"}
FLAT = "float3(1.0, (rand(2.0) - 1.0) * 0.8, 0.0)"


def powder(size: float) -> dict:
    """SIGN: an explosion of `size` cm. The smoke is thin after half a second and gone after two, and never as high as an enemy's head for longer."""
    k = size / 250.0
    return {
        "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.08, 0.08), "wide": (300 * k, 300 * k), "tall": (240 * k, 240 * k), "at": on_the_floor("45.0"),
                  "colour": "float3(1.0, 0.86, 0.62) * 7.0", "alpha": "1.0 - 0.6 * {age}", "grow": "1.0 - 0.6 * {age}"},
        "Light": {"light": 330.0 * k, "burst": 1, "life": (0.12, 0.12), "wide": (1, 1), "tall": (1, 1), "at": on_the_floor("70.0"),
                  "colour": "float3(1.0, 0.80, 0.55) * 18.0", "alpha": "1.0 - {age}", "grow": "1.0"},
        "Earth": crumbs(int(34 * k) + 6, f"{OUT} * rand({40.0 * k:.1f}) + " + on_the_floor("8.0"),
                        f"{OUT} * ({90.0 * k:.1f} + rand({310.0 * k:.1f})) + float3(0.0, 0.0, 230.0 + rand(330.0))", wide=(7, 18)),
        "Scraps": crumbs(int(20 * k) + 4, f"{OUT} * 20.0 + " + on_the_floor("20.0"),
                         f"{OUT} * ({330.0 * k:.1f} + rand({330.0 * k:.1f})) + float3(0.0, 0.0, 60.0 + rand(180.0))", CHIP, (5, 12), spin=900),
        "Sparks": sparks(int(22 * k) + 6, f"{OUT} * 20.0 + " + on_the_floor("30.0"), f"{OUT} * ({280.0 * k:.1f} + rand({420.0 * k:.1f})) + float3(0.0, 0.0, 80.0 + rand(240.0))"),
        "Dust": dust(int(16 * k) + 4, f"{OUT} * {40.0 * k:.1f} + " + on_the_floor("22.0"), f"{OUT} * ({560.0 * k:.1f} + rand({160.0 * k:.1f})) + float3(0.0, 0.0, 10.0 + rand(25.0))",
                     (70 * k + 25, 120 * k + 30)),
        "Smoke": {"material": "MI_FX_Smoke", "burst": int(8 * k) + 2, "after": 0.05, "life": (0.9, 1.7), "wide": (80 * k + 20, 130 * k + 30), "tall": (80 * k + 20, 130 * k + 30),
                  "at": f"{OUT} * rand({50.0 * k:.1f}) + " + on_the_floor("40.0"), "speed": f"{OUT} * (30.0 + rand(40.0)) + float3(14.0, 6.0, 55.0 + rand(55.0))",
                  "drag": 0.7, "tilt": 180, "colour": SMOKE, "alpha": "0.6 * exp(-3.2 * Particles.Age) * (1.0 - {age})", "grow": f"0.5 + 0.8 * {EASE}", "behind": True},
    }


def steel_arc(reach: float, half: float, run: float, count: int, wide: float = 13.0, ends: bool = True) -> dict:
    """What a blade leaves in the air: a hard edge, a wider dull streak inside it, and torn ends. No fire, no smoke."""
    edge = effects.sweep(reach, half, run, 0.09, wide, f"{IRON} * 1.1", count, ends=ends)
    body = effects.sweep(reach - 1.6 * wide, half, run, 0.12, 3.2 * wide, DULL, count, behind=True, ends=ends)
    return {"Edge": edge | {"material": STEEL}, "Body": body | {"material": STEEL}}


#: A CUT CAN BE TURNED HALF ROUND for the one from the left, so its height goes from below nought to above it, as `NS_Cut_Demonic`'s does.
#: WHERE THE SWORD'S BAND RUNS, seen from the one who strikes (+X ahead, +Y to the right): a fleck's place on it, from 80 degrees to the right to 30
#: to the left. Each fleck has its own place, by its number, and is seen from when the blade has come that far.
FLECK_SHARE = f"frac({effects.NUMBER} * 0.618034)"
#: WHAT FLIES OFF THE SWORD'S BAND IS MADE IN THE BAND'S OWN TURN: +X points where the blade's tip is when its fast part begins, and the tip
#: turns from there toward -Y (`UCataclysmSwingBandComponent::ThrowTheFlecks` turns the effect so, and changes the sides for the cut from
#: the left). The flecks tear off over the last part of the turn, these degrees on from its beginning.
FLECK_TURN = f"radians(88.0 + 52.0 * {FLECK_SHARE})"
#: THE DUST UNDER THE SLIVERS: six pictures, evenly along the middle and the end of the turn and each a little off its place. THE SAME AT
#: EVERY READING, with no `rand`: its place, its way and the moment it shows are three readings of it, and what fades is read every picture.
DUST_PLACE = f"(frac(({effects.NUMBER} + 0.5) / 6.0) + (frac({effects.NUMBER} * 0.37 + 0.11) * 0.06 - 0.03))"
DUST_TURN = f"radians(34.0 + 92.0 * {DUST_PLACE})"
#: Each is seen from 0.04 s after the blade passed its place, or later. The effect is thrown 0.03 s after the blade became fast, and the
#: slower of the two cuts (the one from the left, `swing_bands.json`) has its blade at a place this long after that.
DUST_FROM = f"(0.045 + 0.09 * {DUST_PLACE})"

CUT = {
    "Edge": effects.CUT["Edge"] | {"material": STEEL, "wide": (11, 11), "colour": f"{IRON} * 1.15"},
    "Body": effects.CUT["Heat"] | {"material": STEEL, "wide": (34, 34), "colour": DULL},
}

SYSTEMS = {
    # ------------------------------------------------------------------------------------------------ THE SIGNS THAT ARE SPRITES
    # AN ENEMY THAT BLEEDS, while it walks: the game starts and stops it. The spots lie for less than two seconds each.
    "NS_War_Drops": {
        "Drops": {"material": DROP, "rate": 6, "life": (0.3, 0.38), "wide": (5, 9), "tall": (12, 20), "at": f"{OUT} * rand(12.0) + float3(0.0, 0.0, -30.0 + rand(24.0))",
                  "speed": "float3(0.0, 0.0, -20.0)", "falls": -720, "along": True, "colour": BLOOD, "alpha": FADES, "grow": "0.6 + 0.4 * min(1.0, {age} * 5.0)"},
        "Spots": {"material": DROP, "rate": 6, "life": (1.4, 1.9), "wide": (11, 23), "tall": (9, 18), "at": f"{OUT} * rand(16.0) + float3(0, 0, 1)", "floor": True,
                  "tilt": 180, "colour": BLOOD, "alpha": FADES, "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    # A BLOW STOPS DEAD on a shield or a weapon: a fan of short sparks back at the one who struck (+X), and grit.
    "NS_War_Stop": {
        "Glint": glint("float3(30, 0, 30)", 120.0, follows=True),
        "Fan": sparks(26, "float3(32.0, 0.0, 30.0)", "float3(120.0 + rand(200.0), (rand(2.0) - 1.0) * 420.0, (rand(2.0) - 0.8) * 330.0)", follows=True, life=(0.1, 0.26)),
        "Grit": crumbs(7, "float3(30.0, 0.0, 26.0)", "float3(60.0 + rand(90.0), (rand(2.0) - 1.0) * 150.0, 40.0 + rand(120.0))", CHIP, (4, 8), follows=True),
    },
    "NS_War_Powder": powder(250.0),
    # A SHOUT OR A SHOCKWAVE REACHED THIS FAR: dust jumps off the floor on a ring of 500 cm and falls back. NO LINE is drawn on the floor.
    "NS_War_Jump": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (240, 240), "tall": (90, 90), "at": on_the_floor("22.0"), "colour": f"{DUST} * 1.2",
                 "alpha": "0.7 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        # ONE FRONT, the wind of the jump (`generate_skill_effects.one_wave`). Fifty-six clouds that jumped at its edge were a second ring.
        "Runs": dust(30, f"{OUT} * 60.0 + " + on_the_floor("16.0"), f"{OUT} * (1500.0 + rand(260.0))", (100, 170), 0.32, life=(0.35, 0.55), drag=3.3, tall=(40, 70), tilt=14),
        "Grit": crumbs(44, f"{OUT} * (450.0 + rand(70.0)) + " + on_the_floor("4.0"), f"{OUT} * rand(50.0) + float3(0.0, 0.0, 130.0 + rand(150.0))", after=0.2, wide=(4, 9)),
    },
    # ------------------------------------------------------------------------------------------------ ANY TRAP AND ANY GADGET
    # IT STRIKES: an iron arm lets go. Grit and splinters of oak off its top, toward what it strikes (+X).
    "NS_War_Device_Strike": {
        "Glint": glint("float3(16, 0, 0)", 90.0, follows=True),
        "Sparks": sparks(12, "float3(15.0, 0.0, 0.0)", "float3(320.0 + rand(380.0), (rand(2.0) - 1.0) * 170.0, rand(170.0) - 30.0)", follows=True),
        "Oak": crumbs(9, "float3(12.0, 0.0, 0.0)", "float3(120.0 + rand(200.0), (rand(2.0) - 1.0) * 150.0, 60.0 + rand(130.0))",
                      "lerp(float3(0.060, 0.038, 0.021), float3(0.190, 0.128, 0.074), rand(1.0))", (4, 9), follows=True, spin=800),
        "Puff": dust(6, "float3(10.0, 0.0, -10.0)", "float3(150.0 + rand(120.0), (rand(2.0) - 1.0) * 70.0, 10.0)", (35, 60), 0.5, follows=True),
    },
    # A SHOT OF SEVERAL TIMES ITS DAMAGE: a charge of powder.
    "NS_War_Device_Flare": powder(150.0),
    # ENEMIES ARE HAULED IN from 500 cm: dust and grit dragged along the floor. `drag` would stop them short.
    "NS_War_Device_Pull": {
        "Drags": {"material": STEEL, "burst": 26, "life": (0.24, 0.36), "wide": (14, 26), "tall": (120, 230), "at": f"{OUT} * (300.0 + rand(200.0)) + " + on_the_floor("6.0 + rand(12.0)"),
                  "speed": f"{OUT} * (-900.0 - rand(300.0))", "along": True, "colour": DUST, "alpha": "sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "burst": 26, "life": (0.3, 0.45), "wide": (70, 120), "tall": (55, 90), "at": f"{OUT} * (260.0 + rand(200.0)) + " + on_the_floor("20.0"),
                 "speed": f"{OUT} * (-620.0 - rand(250.0))", "tilt": 180, "colour": DUST, "alpha": "0.7 * sin({age} * 3.14159)", "grow": "1.0 - 0.4 * {age}"},
        "Jerk": {"material": "MI_FX_Dust", "burst": 1, "after": 0.24, "life": (0.1, 0.1), "wide": (170, 170), "tall": (90, 90), "at": on_the_floor("24.0"), "colour": DUST,
                 "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.5 * {age}"},
        "Grit": crumbs(18, f"{OUT} * rand(40.0) + " + on_the_floor("8.0"), f"{OUT} * (40.0 + rand(110.0)) + float3(0.0, 0.0, 180.0 + rand(200.0))", after=0.24),
    },
    # A SHOCKWAVE OF 1500 cm that arms other traps and harms nobody: thin dust that runs along the floor.
    "NS_War_Device_Wave": {
        "Kick": {"material": "MI_FX_Dust", "burst": 2, "life": (0.12, 0.12), "wide": (300, 360), "tall": (110, 140), "at": on_the_floor("28.0"), "colour": f"{DUST} * 1.2",
                 "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Runs": dust(60, f"{OUT} * 120.0 + " + on_the_floor("18.0"), f"{OUT} * (4600.0 + rand(700.0))", (220, 380), 0.45, life=(0.45, 0.7), drag=3.4, tall=(60, 100), tilt=12),
        "Grit": crumbs(40, f"{OUT} * 120.0 + " + on_the_floor("8.0"), f"{OUT} * (2400.0 + rand(1500.0)) + float3(0.0, 0.0, 120.0 + rand(150.0))", wide=(5, 10), drag=2.6),
    },
    "NS_War_Device_Burst": powder(250.0),
    # A BUFF GOES FROM THE DEVICE TO THE USER: a strip of blue-grey cloth on the wind, 400 cm long.
    "NS_War_Device_Gives": {
        "Snap": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (70, 70), "tall": (60, 60), "at": "float3(10, 0, 0)", "follows": True, "size": THICK, "colour": DUST,
                 "alpha": "0.7 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Cloth": {"material": STEEL, "burst": 5, "life": (0.4, 0.55), "wide": (16, 26), "tall": (110, 170), "at": f"float3({ALONG} * -30.0, (rand(2.0) - 1.0) * 16.0, 10.0 + rand(26.0))",
                  "speed": "float3(820.0 + rand(120.0), (rand(2.0) - 1.0) * 40.0, 30.0 + rand(40.0))", "drag": 0.4, "follows": True, "along": True, "size": THICK,
                  "colour": "float3(0.072, 0.090, 0.120) * (0.8 + rand(0.7))", "alpha": "min(1.0, {age} * 8.0) * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.3 * {age}"},
        "Lint": crumbs(7, "float3(20.0, 0.0, 10.0)", "float3(260.0 + rand(420.0), (rand(2.0) - 1.0) * 70.0, 50.0 + rand(70.0))", "float3(0.090, 0.112, 0.145)", (3, 7),
                       follows=True, falls=-160, size=THICK),
    },
    # AND ARRIVES: dust shaken off the clothes and a few short sparks at the belt.
    "NS_War_Device_Given": {
        "Glint": glint("float3(0, 0, 10)", 80.0, follows=True),
        "Shaken": dust(10, f"{OUT} * 26.0 + float3(0.0, 0.0, -50.0 + rand(100.0))", f"{OUT} * (60.0 + rand(60.0)) + float3(0.0, 0.0, 20.0)", (40, 70), 0.5, follows=True),
        "Lint": crumbs(10, f"{OUT} * 28.0 + float3(0.0, 0.0, 20.0 + rand(50.0))", f"{OUT} * (40.0 + rand(70.0)) + float3(0.0, 0.0, 60.0 + rand(80.0))", "float3(0.090, 0.112, 0.145)",
                       (4, 8), follows=True, falls=-260),
        "Sparks": sparks(8, "float3(0.0, 0.0, 10.0)", f"{OUT} * (100.0 + rand(160.0)) + float3(0.0, 0.0, 40.0 + rand(120.0))", follows=True),
    },
    # A SKILL HELD ROUND A GADGET as an aura, 800 cm: where it ends, dust and gravel tremble on the floor for as long as it is held, and hop every two seconds.
    # That is what the player has to see, so it never goes out between two hops. LOW AND BROWN, because it may lie there for a whole fight. NO LINE.
    "NS_War_Device_Holds": {
        "Creeps": {"material": "MI_FX_Dust", "rate": 84, "life": (0.9, 1.4), "wide": (70, 130), "tall": (26, 46), "at": f"{OUT} * (764.0 + rand(40.0)) + " + on_the_floor("10.0"), "follows": True,
                   "size": THICK, "speed": f"{BESIDE} * ((rand(2.0) - 1.0) * 26.0) + float3(0.0, 0.0, 6.0 + rand(10.0))", "tilt": 14, "colour": f"{DUST} * 1.1",
                   # EACH HOP IS IN THE TIME and not in the particle, as the aura's beat is.
                   "alpha": "(0.42 + 0.4 * exp(-4.0 * 2.0 * frac(Engine.System.Age / 2.0))) * sin({age} * 3.14159)", "grow": "0.8 + 0.4 * {age}"},
        "Hops": {"material": "MI_FX_Chunk", "rate": 120, "life": (0.35, 0.6), "wide": (6, 12), "tall": (7, 14), "at": f"{OUT} * (768.0 + rand(32.0)) + " + on_the_floor("4.0"), "follows": True,
                 "size": THICK, "speed": "float3(0.0, 0.0, 70.0 + rand(90.0))", "falls": -420, "tilt": 180, "spin": 300, "colour": f"{EARTH} * 1.6",
                 "alpha": "(0.55 + 0.45 * exp(-5.0 * 2.0 * frac(Engine.System.Age / 2.0))) * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.2 * {age}"},
    },
    # ------------------------------------------------------------------------------------------------ ANY STRIKE THAT IS WIDENED
    "NS_War_Half": {
        **steel_arc(236.0, 1.5708, 0.1, 34, 15.0),
        "Grit": effects.rising(effects.torn(22, 210.0, 1.5, 0.1, 170.0, 300.0, material="MI_FX_Dust", life=(0.25, 0.5), wide=(28, 60), tall=(24, 48), drag=3.0, colour=DUST,
                                            alpha="0.45 * (1.0 - {age})", grow=f"0.5 + 0.6 * {EASE}", behind=True), "rand(30.0)"),
        "Sparks": effects.rising(effects.torn(16, 238.0, 1.5, 0.1, 300.0, 420.0, material="MI_FX_Ember", life=(0.12, 0.3), wide=(3, 6), tall=(18, 38), drag=1.4, falls=-700,
                                              colour=f"{SPARK} * (3.0 + rand(5.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "30.0 + rand(110.0)"),
        "Glint": glint("float3(236, 0, 0)", 80.0, 0.05, follows=True),
    },
    "NS_War_Round": {
        **steel_arc(236.0, 3.1416, 0.18, 58, 15.0, ends=False),
        "Grit": effects.rising(effects.torn(40, 210.0, 3.0, 0.18, 170.0, 300.0, material="MI_FX_Dust", life=(0.25, 0.5), wide=(28, 60), tall=(24, 48), drag=3.0, colour=DUST,
                                            alpha="0.45 * (1.0 - {age})", grow=f"0.5 + 0.6 * {EASE}", behind=True), "rand(30.0)"),
        "Sparks": effects.rising(effects.torn(26, 238.0, 3.0, 0.18, 300.0, 420.0, material="MI_FX_Ember", life=(0.12, 0.3), wide=(3, 6), tall=(18, 38), drag=1.4, falls=-700,
                                              colour=f"{SPARK} * (3.0 + rand(5.0))", alpha="1.0 - {age} * {age}", grow="1.0 - 0.7 * {age}"), "30.0 + rand(110.0)"),
        "Glint": glint("float3(236, 0, 0)", 80.0, 0.09, follows=True),
    },
    # ------------------------------------------------------------------------------------------------ THE SWORD
    # THE BASIC ATTACK, seen several times a second: a narrow, bright arc, and short white sparks where it met something. A little blood: War shows
    # more of it than the others.
    "NS_War_Cut": CUT,
    # THE SWORD'S SWING IS A BAND THAT THE GAME SHOWS ITSELF (`tools/swing_bands.py`), and it throws this off the band 0.03 s after its blade
    # became fast (`CataclysmSwingBand.cpp`). MADE IN THE BAND'S OWN TURN (`FLECK_TURN`), 145 CM OUT, the one who strikes at its middle and the
    # band's height at nought: the game puts it at the band's height. Nothing falls: a third of a second is too short to be seen falling.
    # Everything goes with the strip it is on.
    # FLECKS: 12 grey ones of 4 to 8 cm torn off the outer edge over the last third of the turn, each seen from when the blade passes its
    # place, flying on the way of the cut and a little outward, unequal, gone within a third of a second.
    # DUST: ONE SOFT LAYER UNDER THE SLIVERS (the coordinating session, 2026-12-31: the approved line names "grey dust along the blade's
    # path", and a swing has a soft and a hard layer at once). Six torn pictures of half a metre, a third to a half over each other along
    # the band's outer half, each seen from 0.04 s after the blade passed it, at most 0.25 opaque, drifting on the way of the cut, gone
    # 0.35 s after the blade became fast. Placed by hand (`effects.BY_HAND`): a row along an arc, and no cloud of its own.
    "NS_War_Sword_Dust": {
        "Flecks": {
            "material": "MI_FX_Chunk", "burst": 12, "life": (0.26, 0.32), "wide": (3.0, 6.0), "tall": (4.0, 8.0), "along": True, "drag": 2.8, "follows": True,
            "at": f"float3(cos({FLECK_TURN}), -sin({FLECK_TURN}), 0.0) * (132.0 + rand(22.0)) + float3(0.0, 0.0, rand(24.0) - 12.0)",
            "speed": f"float3(-sin({FLECK_TURN}), -cos({FLECK_TURN}), 0.0) * (260.0 + rand(520.0)) + float3(cos({FLECK_TURN}), -sin({FLECK_TURN}), 0.0) * (40.0 + rand(150.0))"
                     " + float3(0.0, 0.0, rand(120.0) - 60.0)",
            "colour": CHIP, "alpha": f"(Particles.Age < 0.055 + {FLECK_SHARE} * 0.065 ? 0.0 : 1.0) * ({FADES})", "grow": "1.0 - 0.5 * {age}"},
        "Dust": {
            "material": "MI_FX_Dust", "burst": 6, "life": (0.32, 0.32), "wide": (48.0, 60.0), "tall": (48.0, 60.0), "drag": 2.0, "follows": True, "behind": True,
            # THE BAND FALLS ALONG ITS TURN, by 16 to 30 cm, and the effect stands at the height of its last part: the dust begins higher.
            "at": f"float3(cos({DUST_TURN}), -sin({DUST_TURN}), 0.0) * (116.0 + rand(14.0)) + float3(0.0, 0.0, 14.0 - 22.0 * {DUST_PLACE} + rand(10.0) - 5.0)",
            "speed": f"float3(-sin({DUST_TURN}), -cos({DUST_TURN}), 0.0) * (50.0 + rand(60.0)) + float3(cos({DUST_TURN}), -sin({DUST_TURN}), 0.0) * (10.0 + rand(20.0))",
            "colour": DUST,
            # ITS LIFE IS 0.32 S, so `{{age}} * 0.32` is its age in seconds.
            "alpha": f"0.25 * saturate(({{age}} * 0.32 - {DUST_FROM}) / 0.03) * pow(saturate((0.32 - {{age}} * 0.32) / (0.29 - {DUST_FROM})), 0.7)",
            "grow": f"0.8 + 0.4 * {EASE}"}},
    "NS_War_Nick": {
        "Glint": glint("float3(20, 0, 60)", 90.0, follows=True),
        "Sparks": sparks(12, "float3(22.0, 0.0, 58.0)", f"{ON} * (160.0 + rand(260.0))", follows=True),
        "Drops": drops(7, "float3(10.0, 0.0, 40.0)", f"{ON} * (90.0 + rand(150.0)) + float3(0.0, 0.0, 60.0)", follows=True, life=(0.25, 0.45)),
    },
    # THE SWORD'S BASIC ATTACK, WHERE THE BLADE MEETS THE BODY: A BUNDLE OF SLIVERS ALONG THE BLADE'S WAY (the drawing accepted on 2026-12-31,
    # `hit_bundle_3`), and no star, no ball and no round light. Two long slivers of white steel and six short ones, nearly parallel (within
    # 8 degrees; those that lie to one side lean to that side, so the bundle opens a little ahead), 0.3 to 1.5 m long, up to 12 cm beside
    # each other, each a single picture that faces the camera and lies along the blow; where they lie over each other their light adds up to
    # white. Full for 0.05 s, the short ones gone first, all gone at 0.12 s, sliding on a little. Three thin orange ones beside them. Then
    # the matter flies ON ALONG THE BLOW: orange sparks, two thirds of them within 30 degrees, slowing and falling, the last gone at 0.35 s,
    # and a few chips of the armor. MADE FOR A CUT FROM THE RIGHT, which crosses before whoever struck to his left (-Y; X is away from
    # him): the game changes the sides for a cut from the left. IT STANDS BETWEEN THE BODY AND THE CAMERA (its row's last word), so the
    # body never hides it, and its middle is the place struck.
    "NS_War_Sword_Struck": {
        "Long": sliver(2, (2.2, 2.8), f"(1.0 + 0.45 * {FLECK_SHARE})", 1.6, "rand(27.0) - 5.0", (0.11, 0.12), "float3(1.55, 1.68, 1.85) * 2.2"),
        "Short": sliver(6, (0.9, 2.0), f"(0.3 + 0.6 * {FLECK_SHARE})", 7.0, "rand(75.0) - 30.0", (0.07, 0.12), "float3(1.55, 1.68, 1.85) * (1.0 + rand(1.2))"),
        "Fringe": sliver(3, (0.7, 1.1), f"(0.3 + 0.5 * {FLECK_SHARE})", 11.0, "rand(50.0) - 15.0", (0.08, 0.12), "float3(1.5, 0.62, 0.18) * 1.3"),
        "Sparks": sparks(14, f"{WAY_OF_THE_CUT} * rand(40.0)",
                         f"normalize({WAY_OF_THE_CUT} + float3((rand(2.0) - 1.0) * 0.5, 0.0, (rand(2.0) - 0.4) * 0.5)) * (220.0 + rand(520.0))"),
        "Chips": crumbs(5, f"{WAY_OF_THE_CUT} * rand(20.0)",
                        f"normalize({WAY_OF_THE_CUT} + float3((rand(2.0) - 1.0) * 0.6, 0.0, 0.2 + rand(0.6))) * (110.0 + rand(210.0))", CHIP, (3, 6), spin=900, life=(0.2, 0.35)),
    },
    # WHAT THE SWORD'S BLOW TEARS OUT OF THE BODY: no glow and no light (the blade's own meeting with it is `NS_War_Sword_Struck`). One sheet of thick blood torn out
    # the way the blade went (a simulated one), drops that fly on and spots that lie on the floor for under two seconds, splinters of the armor, and
    # the dust the enemy's feet give up as the blow rocks it. X is away from the one who struck.
    "NS_War_Sword_Bites": {
        # ONE SHEET OF SIMULATED BLOOD, 0.9 TO 1.2 M LONG: 3.2 m of picture drawn at about half its size. The picture holds the flight (half a metre long
        # at once, a metre after a quarter of a second, torn into strings and drops in its second half); the sprite itself hardly moves, and its speed
        # only says which way it lies. IT DOES NOT FOLLOW THE BODY: the blood has left the wound within a twentieth of a second and flies on where it was
        # thrown, whatever the body does. Its middle stands `BLOOD_AHEAD` of its size beyond the wound, which is where the sparks start.
        "Spray": {"material": "MI_War_Spray", "burst": 1, "life": (0.53, 0.59), "wide": (160, 176), "tall": (160, 176),
                  "at": f"{AHEAD} * {22.0 + BLOOD_AHEAD * 168.0:.1f} + float3(0.0, 0.0, 54.0 + rand(6.0))",
                  "speed": "float3(40.0, (rand(2.0) - 1.0) * 7.0, 3.0 + rand(5.0))", "drag": 2.0, "along": True, "colour": OLD_BLOOD,
                  "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 + 0.05 * {age}"},
        "Drops": drops(14, "float3(10.0, 0.0, 40.0)", f"{ON} * (140.0 + rand(260.0)) + float3(0.0, 0.0, 70.0)", follows=True, life=(0.3, 0.55)),
        "Spots": {"material": DROP, "burst": 7, "after": 0.22, "life": (1.4, 1.9), "wide": (12, 30), "tall": (9, 20),
                  "at": f"{AHEAD} * (50.0 + rand(150.0)) + {RIGHT} * ((rand(2.0) - 1.0) * 60.0) + float3(0.0, 0.0, 1.0)", "floor": True,
                  "tilt": 180, "colour": BLOOD, "alpha": FADES, "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
        "Shed": crumbs(6, "float3(18.0, 0.0, 52.0)", f"{ON} * (110.0 + rand(210.0)) + float3(0.0, 0.0, 50.0 + rand(120.0))", CHIP, (3, 7), follows=True, spin=900),
        "Rocked": dust(5, "float3(10.0 + rand(30.0), (rand(2.0) - 1.0) * 24.0, 0.0) + " + on_the_floor("16.0"), "float3(70.0 + rand(120.0), (rand(2.0) - 1.0) * 70.0, 10.0 + rand(24.0))", (45, 80), 0.55,
                       follows=True, life=(0.45, 0.8)),
    },
    # RENDING STRIKE, 300 cm along X: one straight streak at the height of the belly, and dust under the long step.
    "NS_War_Thrust": {
        "Edge": {"material": STEEL, "burst": 1, "life": (0.2, 0.2), "wide": (13, 13), "tall": (330, 330), "at": "float3(150, 0, 12)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
                 "size": f"float2({THICK}, {effects.S})", "colour": f"{IRON} * 1.3", "alpha": effects.HEAD, "grow": "1.0 - 0.3 * {age}"},
        "Body": {"material": STEEL, "burst": 3, "life": (0.24, 0.3), "wide": (24, 40), "tall": (260, 330), "at": "float3(140.0, (rand(2.0) - 1.0) * 7.0, 8.0 + rand(8.0))",
                 "speed": "float3(5, 0, 0)", "follows": True, "along": True, "size": f"float2({THICK}, {effects.S})", "colour": DULL, "alpha": effects.HEAD, "grow": "1.0 - 0.2 * {age}",
                 "behind": True},
        "Step": dust(9, f"float3(95.0, 0.0, 0.0) + {OUT} * 14.0 + " + on_the_floor("14.0"), "float3(110.0 + rand(130.0), (rand(2.0) - 1.0) * 110.0, 12.0 + rand(25.0))", (45, 80), 0.6,
                     follows=True),
        "Grit": crumbs(10, "float3(100.0, 0.0, 0.0) + " + on_the_floor("6.0"), "float3(80.0 + rand(150.0), (rand(2.0) - 1.0) * 120.0, 70.0 + rand(110.0))", wide=(4, 9), follows=True),
    },
    # AND ITS ENEMY: the point comes out of its back. TWICE, the second as the blade is torn free, 0.55 seconds later, toward the user.
    "NS_War_Torn": {
        "Glint": glint("float3(-24, 0, 25)", 100.0, follows=True),
        "Through": drops(18, "float3(24.0, 0.0, 22.0)", f"{ON} * (200.0 + rand(330.0)) + float3(0.0, 0.0, 40.0)", follows=True, wide=(5, 11)),
        "Sparks": sparks(12, "float3(-24.0, 0.0, 25.0)", "float3(-120.0 - rand(200.0), (rand(2.0) - 1.0) * 220.0, 30.0 + rand(160.0))", follows=True),
        "Free": drops(16, "float3(-26.0, 0.0, 20.0)", "float3(-170.0 - rand(230.0), (rand(2.0) - 1.0) * 90.0, 40.0 + rand(130.0))", follows=True, after=0.55, wide=(5, 10)),
        "Plates": crumbs(8, "float3(-26.0, 0.0, 26.0)", "float3(-110.0 - rand(170.0), (rand(2.0) - 1.0) * 170.0, 110.0 + rand(140.0))", CHIP, (6, 13), follows=True, after=0.55,
                         spin=800),
        "Lies": {"material": DROP, "burst": 9, "after": 0.35, "life": (1.0, 1.5), "wide": (10, 22), "tall": (8, 17), "at": "float3(60.0 + rand(130.0), (rand(2.0) - 1.0) * 45.0, 1.0)",
                 "follows": True, "floor": True, "tilt": 180, "colour": BLOOD, "alpha": FADES, "grow": f"0.5 + 0.5 * {EASE}", "behind": True},
    },
    # BLADESTORM, one turn of 300 cm: torn streaks of steel all round, no closed ring, and dust the short steps kick up.
    "NS_War_Storm": {
        **steel_arc(284.0, 3.1416, 0.22, 60, 13.0, ends=False),
        "Torn": effects.rising(effects.torn(26, 262.0, 3.0, 0.22, 60.0, 520.0, material=STEEL, life=(0.14, 0.26), wide=(6, 15), tall=(90, 190), drag=2.0, colour=f"{IRON} * (0.5 + rand(0.6))",
                                            alpha="1.0 - {age}", grow="1.0 - 0.4 * {age}"), "(rand(2.0) - 1.0) * 30.0"),
        "Glint": glint("float3(284, 0, 0)", 90.0, 0.1, follows=True),
        "Steps": dust(12, f"{OUT} * 45.0 + " + on_the_floor("12.0"), f"{OUT} * (170.0 + rand(120.0)) + float3(0.0, 0.0, 8.0 + rand(20.0))", (40, 75), 0.5),
        "Grit": crumbs(12, f"{OUT} * 50.0 + " + on_the_floor("5.0"), f"{OUT} * (120.0 + rand(170.0)) + float3(0.0, 0.0, 60.0 + rand(90.0))", wide=(4, 8)),
    },
    # LUNGE, 400 cm of its way: a narrow trail of dust that hangs, thicker at the three strides.
    "NS_War_Trail": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.12, 0.12), "wide": (110, 110), "tall": (70, 70), "at": "float3(8.0, 0.0, 0.0) + " + on_the_floor("20.0"), "follows": True,
                 "size": THICK, "colour": f"{DUST} * 1.2", "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Hangs": dust(30, f"float3({ALONG} * 385.0, (rand(2.0) - 1.0) * 15.0 * {BESIDE}, 0.0) + " + on_the_floor("14.0 + rand(26.0)"),
                      "float3(60.0 + rand(90.0), (rand(2.0) - 1.0) * 22.0, 10.0 + rand(24.0))", (45, 80), 0.6, follows=True, size=THICK, life=(0.6, 1.1),
                      alpha=f"{PASSED} * 0.6 * (1.0 - {{age}})"),
        "Strides": dust(18, f"float3(60.0 + floor(frac({NUMBER} * 0.3334) * 3.0) * 140.0, 0.0, 0.0) + {OUT} * 12.0 + " + on_the_floor("12.0"),
                        f"{OUT} * (110.0 + rand(90.0)) + float3(-70.0, 0.0, 30.0 + rand(40.0))", (45, 75), 0.75, follows=True, size=THICK),
        "Grit": crumbs(20, f"float3(60.0 + floor(frac({NUMBER} * 0.3334) * 3.0) * 140.0, 0.0, 0.0) + " + on_the_floor("5.0"),
                       "float3(-90.0 - rand(130.0), (rand(2.0) - 1.0) * 110.0, 90.0 + rand(120.0))", wide=(4, 10), follows=True, size=THICK),
    },
    # AND ITS THRUST STOPS DEAD in the belly.
    "NS_War_Halt": {
        "Glint": glint("float3(-20, 0, 10)", 90.0, follows=True),
        "Fan": sparks(16, "float3(-22.0, 0.0, 10.0)", "float3(-50.0 - rand(130.0), (rand(2.0) - 1.0) * 330.0, (rand(2.0) - 0.7) * 260.0)", follows=True, life=(0.1, 0.26)),
        "Drops": drops(12, "float3(22.0, 0.0, 8.0)", f"{ON} * (120.0 + rand(200.0))", follows=True),
        "Shaken": dust(7, "float3(14.0, 0.0, 0.0)", f"{FLAT} * (120.0 + rand(120.0)) + float3(0.0, 0.0, 15.0)", (40, 70), 0.55, follows=True),
        "Heels": dust(8, f"float3(20.0, 0.0, 0.0) + {OUT} * 16.0 + " + on_the_floor("12.0"), f"{FLAT} * (100.0 + rand(140.0))", (40, 70), 0.6, follows=True),
    },
    # SKIRMISH: the short sword flies: a thin dull streak behind it, and a glint now and then as it turns.
    "NS_War_Flies": {
        "Streak": {"material": STEEL, "rate": 26, "life": (0.09, 0.14), "wide": (7, 11), "tall": (90, 140), "at": "float3(-50.0, 0.0, (rand(2.0) - 1.0) * 5.0)", "speed": "float3(-20, 0, 0)",
                   "follows": True, "along": True, "colour": f"{IRON} * 0.55", "alpha": "1.0 - {age}", "grow": "1.0 - 0.4 * {age}", "behind": True},
        "Glints": {"material": "MI_FX_Glow", "rate": 9, "life": (0.04, 0.06), "wide": (24, 40), "tall": (24, 40), "at": "float3(10.0, 0.0, 0.0)", "follows": True,
                   "colour": f"{IRON} * 2.0", "alpha": "1.0 - {age}", "grow": "1.0 - 0.6 * {age}"},
    },
    # AND THE FOOT OF THE THIGH IT STICKS IN DRAGS: scuffs that touch each other while the enemy walks, so that a groove stays behind it for a second.
    "NS_War_Drags": {
        "Groove": {"material": "MI_FX_Chunk", "rate": 22, "life": (0.9, 1.4), "wide": (13, 21), "tall": (11, 18), "at": "float3(0.0, 14.0 + rand(4.0), 0.0) + " + on_the_floor("1.0"),
                   "floor": True, "tilt": 180, "colour": "float3(0.026, 0.021, 0.016) * (0.7 + rand(0.6))", "alpha": "0.8 * (1.0 - {age} * {age} * {age})", "grow": "1.0 - 0.25 * {age}", "behind": True},
        "Grit": {"material": "MI_FX_Dust", "rate": 9, "life": (0.3, 0.55), "wide": (22, 40), "tall": (16, 28), "at": "float3(0.0, 14.0, 0.0) + " + on_the_floor("8.0"),
                 "speed": f"{OUT} * (20.0 + rand(30.0)) + float3(0.0, 0.0, 14.0 + rand(16.0))", "drag": 1.5, "tilt": 180, "colour": DUST, "alpha": "0.4 * (1.0 - {age})",
                 "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
    },
    # COMBAT STANCE: a slap of steel on steel as it begins; and at a blow, sparks off the shield's rim. MADE ABOUT ITS MIDDLE: the game puts it on the rim of
    # whichever shield is held, with +X leading out of the shield (`FCataclysmWarSigns::RimOfTheStance`).
    "NS_War_Rim": {
        "Glint": glint("float3(0, 0, 0)", 70.0, follows=True),
        "Fan": sparks(14, "float3(2.0, 0.0, 0.0)", "float3(140.0 + rand(200.0), (rand(2.0) - 1.0) * 260.0, (rand(2.0) - 1.0) * 260.0)", follows=True, life=(0.1, 0.24)),
        "Grit": crumbs(4, "float3(0.0, 0.0, 0.0)", "float3(30.0 + rand(60.0), (rand(2.0) - 1.0) * 80.0, (rand(2.0) - 1.0) * 80.0)", CHIP, (3, 6), follows=True),
    },
    # ------------------------------------------------------------------------------------------------ THE SHIELD
    # SHIELD BASH: the rim under the chin. Dust is knocked out of the enemy upward and behind it, in the width of the shield.
    "NS_War_Bash": {
        "Glint": glint("float3(-14, 0, 62)", 105.0, follows=True),
        "Clang": sparks(20, "float3(-16.0, 0.0, 60.0)", "float3((rand(2.0) - 1.0) * 160.0, (rand(2.0) - 1.0) * 300.0, 120.0 + rand(330.0))", follows=True),
        "Driven": dust(20, "float3(16.0 + rand(14.0), (rand(2.0) - 1.0) * 32.0, rand(76.0) - 6.0)", "float3(430.0 + rand(130.0), (rand(2.0) - 1.0) * 30.0, 90.0 + rand(60.0))", (45, 70), 0.75,
                       follows=True, drag=3.8),
        "Drops": drops(7, "float3(6.0, 0.0, 66.0)", "float3(60.0 + rand(150.0), (rand(2.0) - 1.0) * 90.0, 160.0 + rand(150.0))", follows=True),
        "Feet": dust(8, f"{OUT} * 18.0 + " + on_the_floor("10.0"), f"{OUT} * (120.0 + rand(90.0)) + float3(0.0, 0.0, 15.0)", (35, 65), 0.6, follows=True),
    },
    # WHAT BRACED GUARD STORED, let go with the next hit.
    "NS_War_Burst": {
        "Glint": glint("float3(-10, 0, 20)", 120.0, follows=True),
        "Chips": crumbs(24, "float3(0.0, 0.0, 20.0)", "float3(160.0 + rand(380.0), (rand(2.0) - 1.0) * 300.0, 60.0 + rand(230.0))", CHIP, (5, 13), follows=True, spin=900),
        "Sparks": sparks(22, "float3(0.0, 0.0, 20.0)", "float3(200.0 + rand(420.0), (rand(2.0) - 1.0) * 330.0, 30.0 + rand(230.0))", follows=True),
        "Dust": dust(14, "float3(6.0, 0.0, 10.0)", f"{FLAT} * (330.0 + rand(190.0)) + float3(0.0, 0.0, rand(70.0))", (60, 105), 0.75, follows=True),
    },
    # FORTRESS THROWS A BLOCKED BLOW BACK: bent scraps, toward the one who struck (+X). The hard stop itself is `NS_War_Stop`.
    "NS_War_Flung": {
        "Scraps": crumbs(16, "float3(60.0, (rand(2.0) - 1.0) * 30.0, 10.0 + rand(30.0))", "float3(760.0 + rand(520.0), (rand(2.0) - 1.0) * 210.0, 60.0 + rand(150.0))", CHIP, (7, 17),
                         follows=True, spin=1100, falls=-520),
        "Sparks": sparks(12, "float3(60.0, 0.0, 26.0)", "float3(520.0 + rand(420.0), (rand(2.0) - 1.0) * 200.0, 40.0 + rand(120.0))", follows=True),
    },
    # AND AT ITS END, with the enchantment, 600 cm: the ring of shields, a model, flies apart; these are the scraps and the dust that go with it.
    "NS_War_Shed": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (330, 330), "tall": (110, 110), "at": on_the_floor("34.0"), "colour": f"{DUST} * 1.2",
                 "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Scraps": crumbs(60, f"{OUT} * 110.0 + " + on_the_floor("30.0"), f"{OUT} * (500.0 + rand(560.0)) + float3(0.0, 0.0, 130.0 + rand(210.0))", CHIP, (8, 21), life=(0.55, 0.85),
                         falls=-640, spin=1000),
        "Sparks": sparks(30, f"{OUT} * 110.0 + " + on_the_floor("40.0"), f"{OUT} * (420.0 + rand(520.0)) + float3(0.0, 0.0, 40.0 + rand(200.0))"),
        "Runs": dust(34, f"{OUT} * 110.0 + " + on_the_floor("16.0"), f"{OUT} * (1450.0 + rand(300.0))", (90, 150), 0.45, life=(0.4, 0.65), tall=(45, 80), tilt=14),
    },
    # RENDING STRIKE'S CRITICAL STRIKES, 600 cm along X: splinters of the enemy's plates go on out of its back. THEY COVER ALL THAT IS STRUCK, a metre to
    # each side.
    "NS_War_Splinters": {
        "Glint": glint("float3(20, 0, 25)", 90.0, follows=True),
        "Streaks": {"material": STEEL, "burst": 7, "life": (0.13, 0.22), "wide": (5, 10), "tall": (190, 330), "at": "float3(60.0 + rand(380.0), (rand(2.0) - 1.0) * 75.0, 5.0 + rand(40.0))",
                    "speed": "float3(700.0 + rand(300.0), 0.0, 0.0)", "drag": 3.0, "follows": True, "along": True, "colour": f"{IRON} * (0.6 + rand(0.5))", "alpha": "1.0 - {age}",
                    "grow": "1.0 - 0.4 * {age}"},
        "Splinters": crumbs(34, "float3(24.0, (rand(2.0) - 1.0) * 22.0, 10.0 + rand(40.0))", "float3(700.0 + rand(1000.0), (rand(2.0) - 1.0) * 190.0, 30.0 + rand(120.0))", CHIP, (5, 15),
                            life=(0.35, 0.55), falls=-420, follows=True, spin=1200),
        "Drops": drops(10, "float3(24.0, 0.0, 20.0)", f"{ON} * (160.0 + rand(280.0))", follows=True),
    },
    # SHIELD BASH'S SHOCKWAVE, 600 cm along X: a low wall of grit, two metres wide, which is what it strikes.
    "NS_War_Grit": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (190, 190), "tall": (90, 90), "at": "float3(50.0, 0.0, 0.0) + " + on_the_floor("26.0"), "follows": True,
                 "colour": f"{DUST} * 1.2", "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Wall": dust(34, "float3(40.0 + rand(30.0), (rand(2.0) - 1.0) * 92.0, 0.0) + " + on_the_floor("16.0 + rand(30.0)"), "float3(1750.0 + rand(330.0), 0.0, 0.0)", (60, 105), 0.75,
                     life=(0.42, 0.6), drag=2.7, follows=True),
        "Stones": crumbs(40, "float3(40.0, (rand(2.0) - 1.0) * 92.0, 0.0) + " + on_the_floor("6.0"), "float3(820.0 + rand(520.0), (rand(2.0) - 1.0) * 40.0, 70.0 + rand(120.0))", wide=(5, 13),
                         follows=True, falls=-520),
        "Left": dust(16, "float3(80.0 + rand(480.0), (rand(2.0) - 1.0) * 80.0, 0.0) + " + on_the_floor("12.0"), "float3(40.0 + rand(60.0), 0.0, 14.0 + rand(26.0))", (45, 80), 0.4,
                     after=0.18, follows=True),
    },
    # IRON OR OAK IS RAMMED INTO THE FLOOR: Fortress' ring of shields, Shield Wall's boards, and War's machines as they stand.
    "NS_War_Rammed": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (150, 150), "tall": (60, 60), "at": on_the_floor("16.0"), "colour": f"{DUST} * 1.2",
                 "alpha": "0.8 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Dust": dust(18, f"{OUT} * 70.0 + " + on_the_floor("12.0"), f"{OUT} * (240.0 + rand(130.0)) + float3(0.0, 0.0, 12.0 + rand(30.0))", (55, 95), 0.75),
        "Grit": crumbs(20, f"{OUT} * 78.0 + " + on_the_floor("5.0"), f"{OUT} * (60.0 + rand(130.0)) + float3(0.0, 0.0, 120.0 + rand(170.0))", wide=(5, 12)),
    },
    # SHIELD CHARGE: what the edge ploughs up ahead of the heap, for as long as the run lasts; and what each body meets.
    "NS_War_Ploughs": {
        "Spray": {"material": "MI_FX_Chunk", "rate": 70, "life": (0.3, 0.6), "wide": (5, 13), "tall": (6, 17), "at": "float3(70.0, (rand(2.0) - 1.0) * 55.0, 0.0) + " + on_the_floor("14.0"),
                  "speed": "float3(150.0 + rand(210.0), (rand(2.0) - 1.0) * 230.0, 130.0 + rand(170.0))", "falls": -980, "follows": True, "tilt": 180, "spin": 500, "colour": EARTH,
                  "alpha": FADES, "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "rate": 34, "life": (0.45, 0.8), "wide": (50, 90), "tall": (40, 70), "at": f"{OUT} * 40.0 + " + on_the_floor("20.0"),
                 "speed": f"{OUT} * (60.0 + rand(60.0)) + float3(0.0, 0.0, 14.0 + rand(26.0))", "drag": 1.8, "tilt": 180, "colour": DUST, "alpha": "0.6 * (1.0 - {age})",
                 "grow": f"0.5 + 0.7 * {EASE}", "behind": True},
        "Scrapes": {"material": "MI_FX_Ember", "rate": 24, "life": (0.1, 0.24), "wide": (3, 5), "tall": (16, 32), "at": "float3(56.0, (rand(2.0) - 1.0) * 26.0, 0.0) + " + on_the_floor("4.0"),
                    "speed": "float3(-60.0 - rand(160.0), (rand(2.0) - 1.0) * 160.0, 50.0 + rand(110.0))", "falls": -700, "follows": True, "along": True,
                    "colour": f"{SPARK} * (2.5 + rand(4.0))", "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.6 * {age}"},
    },
    "NS_War_Heaped": {
        "Kick": {"material": "MI_FX_Dust", "burst": 1, "life": (0.1, 0.1), "wide": (170, 170), "tall": (130, 130), "at": "float3(0.0, 0.0, 0.0) + " + on_the_floor("50.0"), "follows": True,
                 "colour": DUST, "alpha": "0.85 * (1.0 - {age})", "grow": "0.6 + 0.6 * {age}"},
        "Earth": crumbs(34, f"{OUT} * 24.0 + " + on_the_floor("30.0"), "float3(110.0 + rand(270.0), (rand(2.0) - 1.0) * 330.0, 130.0 + rand(270.0))", wide=(7, 19), follows=True),
        "Dust": dust(14, f"{OUT} * 24.0 + " + on_the_floor("34.0"), f"{FLAT} * (170.0 + rand(210.0)) + float3(0.0, 0.0, 40.0 + rand(60.0))", (60, 105), 0.75, follows=True),
    },
    # ------------------------------------------------------------------------------------------------ BLOOD AND IRON
    # EVERY THREE SECONDS the dust jumps at the edge of its 1000 cm and gravel hops on all the floor inside; in between the floor is left alone.
    "NS_War_Beat": {
        "Beats": {"material": "MI_FX_Dust", "rate": 84, "life": (0.9, 1.0), "wide": (130, 230), "tall": (40, 75), "at": f"{OUT} * (950.0 + rand(70.0)) + " + on_the_floor("10.0"), "follows": True,
                  "speed": "float3(0.0, 0.0, 34.0 + rand(46.0))", "falls": -70, "tilt": 14, "colour": f"{DUST} * 1.15",
                  # SEEN ONLY IN THE FIRST THIRD OF A SECOND AFTER EACH BEAT, whenever it was made: the beat is in the time and not in the particle.
                  "alpha": "0.75 * exp(-4.5 * 3.0 * frac(Engine.System.Age / 3.0)) * (1.0 - {age} * {age})", "grow": "0.7 + 0.4 * {age}"},
        # The gravel, on all of the floor inside.
        "Grit": {"material": "MI_FX_Chunk", "rate": 110, "life": (0.5, 0.7), "wide": (6, 13), "tall": (7, 15), "at": f"{OUT} * (1000.0 * sqrt(rand(1.0))) + " + on_the_floor("5.0"), "follows": True, "size": "1.0",
                 "speed": "float3(0.0, 0.0, 60.0 + rand(60.0))", "falls": -260, "tilt": 180, "spin": 300, "colour": EARTH,
                 "alpha": "saturate(1.6 * exp(-5.0 * 3.0 * frac(Engine.System.Age / 3.0))) * (1.0 - {age} * {age})", "grow": "1.0 - 0.2 * {age}"},
    },
    # ITS ENCHANTMENT, every two seconds: a loose plate of the most armoured enemy slams inward.
    "NS_War_Slam": {
        "Glint": glint("float3(-26, 0, 30)", 95.0, follows=True),
        "Sparks": sparks(14, "float3(-26.0, 0.0, 30.0)", "float3(-60.0 - rand(150.0), (rand(2.0) - 1.0) * 300.0, (rand(2.0) - 0.7) * 230.0)", follows=True),
        "Iron": crumbs(5, "float3(-26.0, 0.0, 34.0)", "float3(-40.0 - rand(90.0), (rand(2.0) - 1.0) * 120.0, 60.0 + rand(110.0))", CHIP, (5, 11), follows=True, spin=800),
        "Drops": drops(6, "float3(-20.0, 0.0, 24.0)", "float3(-30.0 - rand(60.0), (rand(2.0) - 1.0) * 60.0, 20.0 + rand(70.0))", follows=True),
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
    """The shared `build` makes what this list holds, a few in one editor, and says at its end how many are left for the next start."""
    # ONE OF SEVERAL EDITORS looks after the instances, as it does an effect (`CATACLYSM_CLAIMS`, `run_editor_shares.py`). It makes only what is
    # missing; an editor that did not take them does not wait for them, so start several only when the instances are there.
    if effects.claim("WarInstances"):
        instances()
    effects.SYSTEMS = SYSTEMS
    effects.build()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's effects raised {type(error).__name__}: {error}")
        sys.exit(1)
