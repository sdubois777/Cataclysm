"""Build the parts of Death's signs that are sprites: drops, the pale breath, thrown earth and a minion's burst. Inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_effects.py

NOT RUN YET (2026-12-23). It runs after `tools/generate_effect_materials.py` and builds with the class of `tools/generate_skill_effects.py`, which says
what each word of an emitter means. It builds what has no file: to build one anew, remove its `.uasset` and run it again.

DEATH HAS NO FIRE, NO SPARK AND NO FLASH. So nothing here begins white and nothing glows, but the pale breath and the smallest lights. What is
thrown is dry and heavy and lies where it fell. Everything still begins hard, in its first tenth of a second, or it would not look like a blow.

THE COLOURS ARE OUR OWN: Death's two in `game/Data/ElementVisuals.csv` are an ice blue and a near black. Only the breath takes the ice blue.

NS_Death_Poison, NS_Death_Blood and NS_Death_Rime_Off are made for a body 180 cm high, have their middle at the body's middle. The first two play until the game stops
them, the blood only while its enemy walks, which the game says by starting and stopping it. NS_Death_Breath runs 400 cm along its own X, from the
enemy to the user. NS_Death_Earth throws black earth 100 cm wide out of the floor. NS_Death_Burst reaches 100 cm from its middle.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402

ALONG, EASE, ICE, NUMBER, OUT, S, THICK = (effects.ALONG, effects.EASE, effects.FIRE, effects.NUMBER, effects.OUT, effects.S, effects.THICK)

#: OUR OWN INSTANCES of `M_FX_Sprite`: the shape, the noise, and what differs from its defaults. All of them cover what is behind them.
DROP, BREATH = "MI_Death_Drop", "MI_Death_Breath"
INSTANCES = {
    # A DROP IS DULL: the ember's shape without its heat.
    DROP: ("T_FX_Ember", "T_FX_Noise", {"NoiseAmount": 0.0, "Wobble": 0.0, "Softness": 0.3, "Heat": 0.5, "Cover": 1.0, "FadeNear": 1.0}),
    # THIN BREATH, torn into strings by the noise and never a cloud.
    BREATH: ("T_FX_Soft", "T_FX_Streaks", {"NoiseScale": 0.8, "NoiseSpeed": 0.5, "NoiseAmount": 0.9, "Wobble": 0.3, "Softness": 0.5, "Heat": 0.8,
                                           "Cover": 0.55}),
}

GREEN = "lerp(float3(0.030, 0.052, 0.014), float3(0.075, 0.115, 0.030), rand(1.0))"
BLACK_BLOOD = "float3(0.010, 0.007, 0.007)"
EARTH = "lerp(float3(0.012, 0.009, 0.007), float3(0.050, 0.039, 0.029), rand(1.0))"
#: Dry dust, darker and lighter mixed, so that some of it is seen on every floor.
DUST = "lerp(float3(0.050, 0.047, 0.043), float3(0.230, 0.212, 0.180), rand(1.0))"
BONE = "lerp(float3(0.200, 0.155, 0.085), float3(0.420, 0.335, 0.200), rand(1.0))"
#: Dirty white, as in `generate_death_signs.py`: no ice blue, and never pure white.
RIME = "lerp(float3(0.130, 0.128, 0.118), float3(0.360, 0.365, 0.350), rand(1.0))"
#: How long a minion is pulled together before it flies apart.
PULLED = 0.12

SYSTEMS = {
    "NS_Death_Poison": {
        "Drops": {"material": DROP, "rate": 7, "life": (0.45, 0.55), "wide": (5, 8), "tall": (10, 17),
                  "at": f"{OUT} * (14.0 + rand(10.0)) + float3(0.0, 0.0, -30.0 + rand(35.0))", "speed": "float3(0.0, 0.0, -12.0)", "falls": -640,
                  "along": True, "colour": GREEN, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "0.55 + 0.45 * min(1.0, {age} * 5.0)"},
        # WHERE THEY FELL, for a moment.
        "Spots": {"material": DROP, "rate": 5, "life": (0.7, 1.1), "wide": (9, 16), "tall": (9, 16), "at": f"{OUT} * (12.0 + rand(20.0)) + float3(0, 0, 1)",
                  "floor": True, "colour": GREEN, "alpha": "1.0 - {age} * {age} * {age}", "grow": f"0.4 + 0.6 * {EASE}", "behind": True},
    },
    "NS_Death_Blood": {
        "Drops": {"material": DROP, "rate": 6, "life": (0.3, 0.38), "wide": (5, 8), "tall": (11, 18),
                  "at": f"{OUT} * rand(12.0) + float3(0.0, 0.0, -45.0 + rand(20.0))", "speed": "float3(0.0, 0.0, -20.0)", "falls": -700, "along": True,
                  "colour": BLACK_BLOOD, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "0.6 + 0.4 * min(1.0, {age} * 5.0)"},
        # THE TRAIL IT LEAVES, which says more than the drops: it lies for three seconds.
        "Trail": {"material": DROP, "rate": 6, "life": (2.6, 3.4), "wide": (12, 24), "tall": (10, 19), "at": f"{OUT} * rand(16.0) + float3(0, 0, 1)",
                  "floor": True, "tilt": 180, "colour": BLACK_BLOOD, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": f"0.5 + 0.5 * {EASE}",
                  "behind": True},
    },
    "NS_Death_Breath": {
        # IT LEAVES THE ENEMY, is drawn out and arrives at the user one after another, so that the way it goes is seen.
        "Breath": {"material": BREATH, "burst": 12, "life": (0.5, 0.66), "wide": (15, 26), "tall": (90, 150),
                   "at": f"float3({ALONG} * -40.0, (rand(2.0) - 1.0) * 14.0, (rand(2.0) - 1.0) * 16.0 + 10.0)",
                   "speed": "float3(560.0 + rand(130.0), (rand(2.0) - 1.0) * 26.0, 20.0 + rand(26.0))", "drag": 0.25, "follows": True, "along": True,
                   "size": f"float2({THICK}, {THICK})", "colour": f"{ICE} * 0.5 + 0.22", "alpha": "min(1.0, {age} * 7.0) * (1.0 - {age} * {age} * {age})",
                   "grow": "1.0 - 0.45 * {age}"},
        "Mist": {"material": BREATH, "burst": 5, "life": (0.35, 0.6), "wide": (50, 80), "tall": (60, 95), "at": f"{OUT} * 14.0",
                 "speed": "float3(150.0 + rand(120.0), (rand(2.0) - 1.0) * 30.0, 25.0)", "drag": 1.5, "follows": True, "size": THICK, "tilt": 40,
                 "colour": f"{ICE} * 0.25 + 0.12", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    "NS_Death_Earth": {
        "Crumbs": {"material": "MI_FX_Chunk", "burst": 30, "life": (0.4, 0.75), "wide": (6, 15), "tall": (7, 19),
                   "at": f"{OUT} * rand(34.0) + " + effects.on_the_floor("6.0"),
                   "speed": f"{OUT} * (50.0 + rand(120.0)) + float3(0.0, 0.0, 170.0 + rand(190.0))", "falls": -980, "drag": 0.3, "tilt": 180, "spin": 420,
                   "colour": EARTH, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.2 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "burst": 9, "life": (0.5, 0.95), "wide": (70, 115), "tall": (55, 90),
                 "at": f"{OUT} * 26.0 + " + effects.on_the_floor("20.0"), "speed": f"{OUT} * (120.0 + rand(90.0)) + float3(0.0, 0.0, 15.0 + rand(30.0))",
                 "drag": 3.2, "tilt": 180, "colour": f"{DUST} * 0.6", "alpha": "0.6 * (1.0 - {age})", "grow": f"0.4 + 0.7 * {EASE}", "behind": True},
    },
    "NS_Death_Rime_Off": {
        # THE RIME CRACKS OFF THE LEGS as the slow ends, for as long as the material lets plate after plate go, and lies on the floor a moment.
        "Plates": {"material": "MI_FX_Chunk", "burst": 16, "life": (0.4, 0.62), "wide": (4, 9), "tall": (5, 12),
                   "at": f"{OUT} * (9.0 + rand(8.0)) + float3(0.0, 0.0, -78.0 + rand(48.0))", "speed": f"{OUT} * (20.0 + rand(45.0)) + float3(0.0, 0.0, rand(35.0))",
                   "falls": -520, "tilt": 180, "spin": 300, "colour": RIME, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.3 * {age}"},
        "Powder": {"material": "MI_FX_Dust", "burst": 5, "life": (0.35, 0.6), "wide": (26, 42), "tall": (20, 34),
                   "at": f"{OUT} * 12.0 + float3(0.0, 0.0, -72.0 + rand(30.0))", "speed": f"{OUT} * 30.0", "drag": 2.0, "tilt": 180, "colour": RIME,
                   "alpha": "0.35 * (1.0 - {age})", "grow": f"0.5 + 0.6 * {EASE}", "behind": True},
    },
    "NS_Death_Burst": {
        # PULLED TOGETHER FOR A BLINK: dust and splinters run INTO the body.
        "Pulled": {"material": DROP, "burst": 18, "life": (PULLED, PULLED), "wide": (4, 7), "tall": (26, 46), "at": f"{OUT} * 62.0",
                   "speed": f"{OUT} * -430.0", "along": True, "colour": DUST, "alpha": "min(1.0, 0.3 + {age})", "grow": "1.0 - 0.5 * {age}"},
        # THEN AS FAR AS THE EXPLOSION REACHES: 100 cm at scale 1, which the game stretches to its radius.
        "Splinters": {"material": "MI_FX_Chunk", "burst": 40, "after": PULLED, "life": (0.45, 0.7), "wide": (3, 7), "tall": (14, 34), "at": f"{OUT} * 8.0",
                      "speed": f"{OUT} * (220.0 + rand(150.0)) + float3(0.0, 0.0, 30.0 + rand(170.0))", "drag": 3.0, "falls": -520, "tilt": 180, "spin": 620,
                      "colour": BONE, "alpha": "1.0 - {age} * {age} * {age} * {age}", "grow": "1.0 - 0.15 * {age}"},
        "Dust": {"material": "MI_FX_Dust", "burst": 20, "after": PULLED, "life": (0.4, 0.8), "wide": (45, 75), "tall": (35, 60),
                 "at": f"{OUT} * 10.0 + " + effects.on_the_floor("18.0"), "speed": f"{OUT} * (250.0 + rand(60.0)) + float3(0.0, 0.0, 8.0 + rand(22.0))", "drag": 3.2,
                 "tilt": 180, "colour": DUST, "alpha": "0.75 * (1.0 - {age})", "grow": f"0.4 + 0.6 * {EASE}", "behind": True},
        # ONE SMALL COLD LIGHT goes out where it stood. A light and not a flash.
        "Light": {"light": 160.0, "burst": 1, "after": PULLED, "life": (0.18, 0.18), "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 20)",
                  "colour": f"{ICE} * 6.0", "alpha": "(1.0 - {age}) * (1.0 - {age})", "grow": "1.0"},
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


def build() -> None:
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
