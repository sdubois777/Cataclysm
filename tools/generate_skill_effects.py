"""Build our own two skill effects: the Demonic layer and the glow on the body.

    python tools/run_editor_python.py tools/generate_skill_effects.py

This runs inside the editor's interpreter, not the system Python (`tools/run_editor_python.py`), after
`tools/generate_effect_materials.py`. It only builds from nothing: remove
`game/Content/Effects/Systems/Skills/NS_Layer_Demonic.uasset` and `NS_Body_Glow.uasset` and run it again.

HOW A SCRIPT CAN BUILD A NIAGARA SYSTEM. Python has no library for it. The engine's tool registry has: the tools the open
editor offers over its server are run here by `unreal.ToolsetRegistry.execute_tool`, with the same names and the same
arguments. Found 2026-12-22 by reading the engine's plugin.

THE NUMBERS BELOW ARE THE EFFECT. Every emitter says which of the four layers of `docs/Niagara_Conventions.md` section 5A it
is. Sizes are in cm at scale 1, and every size and distance is multiplied by the scale the game spawns the effect with
(`Engine.Owner.Scale.x`), because a sprite's size does not follow it by itself.

NS_Layer_Demonic is made 200 cm across and lies on a floor or on what was struck. NS_Body_Glow is made for a body 180 cm
high, with its middle at the body's middle, and plays until the game stops it. `CataclysmSkillVisuals.cpp` holds both sizes.
"""
from __future__ import annotations

import json
import pathlib
import sys
import time

import unreal

FOLDER = "/Game/Effects/Systems/Skills"
EFFECT_TYPE = "/Game/Effects/EffectTypes/FXT_PlayerSkill.FXT_PlayerSkill"
MATERIALS = "/Game/Effects/Materials"
SYSTEM_TOOLS, INFO_TOOLS = "NiagaraToolsets.NiagaraToolset_System", "NiagaraToolsets.NiagaraToolset_Info"
MINIMAL = "/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"
START, EMITTER, SPAWN, UPDATE = ("", "EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript")
S = "Engine.Owner.Scale.x"
AGE = "Particles.NormalizedAge"


def disc(radius: float, low: float, high: float) -> str:
    """EVERY NUMBER INSIDE `rand` MUST HAVE A POINT: `rand(25)` is another function than `rand(25.0)`, and what it answers put
    every particle ten thousand kilometres up (seen 2026-12-22).

    A point inside a circle of this radius, between two heights. The same number twice would be a line, so two are drawn."""
    return (f"float3((rand(2.0) - 1.0) * {radius * 0.8}, (rand(2.0) - 1.0) * {radius * 0.8}, "
            f"{float(low)} + rand({float(high - low)}))")


#: One emitter: how many, how long, how large, from where, how fast, in what colour, and how it changes.
#: `burst` makes them at once, `rate` so many a second for as long as the effect lasts. `follows` keeps them on the body.
LAYER = {
    # CORE FLASH: gone before the eye rests on it.
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.14, 0.14), "wide": (330, 330), "tall": (330, 330),
              "at": "float3(0, 0, 35)", "colour": "User.ElementColour.rgb * 9.0", "alpha": "1.0 - {age}",
              "grow": "0.6 + 0.6 * {age}"},
    # LIGHT ON THE FLOOR under the flames, which ties them to it.
    "Glow": {"material": "MI_FX_Glow", "burst": 2, "life": (0.55, 0.75), "wide": (300, 340), "tall": (240, 270),
             "at": "float3(0, 0, 10)", "colour": "User.ElementColour.rgb * 1.6", "alpha": "1.0 - {age} * {age}",
             "grow": "0.8 + 0.3 * {age}", "behind": True},
    # ENERGY AND GLOW, the primary shape: tongues of flame that stand up and are eaten away.
    "Flames": {"material": "MI_FX_Flame", "burst": 18, "life": (0.4, 1.1), "wide": (70, 115), "tall": (100, 185),
               "at": disc(80, 10, 45), "speed": "float3((rand(2.0) - 1.0) * 40.0, (rand(2.0) - 1.0) * 40.0, 60.0 + rand(130.0))",
               "tilt": 22, "colour": "User.ElementColour.rgb * (0.7 + rand(1.1))", "alpha": "1.0 - {age} * {age}",
               "grow": "0.5 + 0.7 * {age}"},
    # DARK SMOKE behind the flames, so they show on a light floor.
    "Smoke": {"material": "MI_FX_Smoke", "burst": 12, "life": (1.0, 1.7), "wide": (170, 250), "tall": (170, 250),
              "at": disc(75, 20, 60), "speed": "float3(0.0, 0.0, 60.0 + rand(60.0))",
              "colour": "User.ElementColourDark.rgb * 1.5", "alpha": "1.0 - {age} * {age}",
              "grow": "0.6 + 0.7 * {age}", "behind": True},
    # SPARKS: outlive the flash, thrown up and falling back.
    "Embers": {"material": "MI_FX_Ember", "burst": 40, "life": (0.5, 1.4), "wide": (8, 13), "tall": (30, 55),
               "at": disc(65, 10, 50),
               "speed": "float3((rand(2.0) - 1.0) * 260.0, (rand(2.0) - 1.0) * 260.0, 180.0 + rand(300.0))",
               "falls": -620, "along": True, "colour": "User.ElementColour.rgb * (5.0 + rand(6.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
    # DISTORTION: heat above it.
    "Haze": {"material": "M_FX_Haze", "burst": 2, "life": (0.5, 0.8), "wide": (240, 270), "tall": (260, 300),
             "at": "float3(0, 0, 60)", "speed": "float3(0.0, 0.0, 60.0)", "colour": "float3(1, 1, 1)",
             "alpha": "1.0 - {age}", "grow": "0.8 + 0.4 * {age}"},
}
GLOW = {
    # A soft light around the body, three or four over each other, so that it swells and sinks and never stands still.
    "Aura": {"material": "MI_FX_Glow", "rate": 3.5, "life": (0.9, 1.2), "wide": (230, 260), "tall": (310, 350),
             "at": "float3(0, 0, 5)", "follows": True, "colour": "User.ElementColour.rgb * 1.3",
             "alpha": "min(1.0, {age} * 4.0) * (1.0 - {age} * {age})", "grow": "0.9 + 0.2 * {age}"},
    # Tongues that lick up the outline.
    "Licks": {"material": "MI_FX_Flame", "rate": 26, "life": (0.45, 0.85), "wide": (38, 62), "tall": (80, 140),
              "at": disc(42, -80, 30), "speed": "float3(0.0, 0.0, 60.0 + rand(60.0))", "follows": True,
              "tilt": 14, "colour": "User.ElementColour.rgb * (0.7 + rand(1.0))", "alpha": "0.95 * (1.0 - {age} * {age})",
              "grow": "0.5 + 0.6 * {age}"},
    # Embers that stay behind where the body was, which shows the speed.
    "Embers": {"material": "MI_FX_Ember", "rate": 20, "life": (0.5, 1.0), "wide": (6, 9), "tall": (22, 36),
               "at": disc(48, -70, 60),
               "speed": "float3((rand(2.0) - 1.0) * 45.0, (rand(2.0) - 1.0) * 45.0, 80.0 + rand(110.0))",
               "along": True, "colour": "User.ElementColour.rgb * (4.0 + rand(5.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "1.0 - 0.6 * {age}"},
}
# FROM ONE POINT TO ANOTHER, along the effect's own X, 400 cm long at scale one. The length follows the scale and the
# thickness only a little, so a thrust of 2.5 m and a dash of 14 m are both as thick as a body is wide.
# As many as a way of 14 m needs. A count worked out from the length drew the flames and lost the smoke and the embers
# (seen 2026-12-22, not explained).
THICK = f"pow({S}, 0.4)"
WAY = {
    # The stroke itself: one bright line, gone at once.
    "Stroke": {"material": "MI_FX_Ember", "burst": 2, "life": (0.16, 0.26), "wide": (34, 60), "tall": (400, 430),
               "at": "float3(200, 0, 5)", "speed": "float3(5, 0, 0)", "follows": True, "along": True,
               "size": f"float2({THICK}, {S})", "colour": "User.ElementColour.rgb * 7.0", "alpha": "1.0 - {age}",
               "grow": "1.0"},
    # Flames that lie along the way and are swept forward.
    "Flames": {"material": "MI_FX_Flame", "burst": 44, "life": (0.3, 0.75), "wide": (46, 80), "tall": (120, 210),
               "at": "float3(rand(400.0), (rand(2.0) - 1.0) * 18.0, rand(25.0) - 15.0)",
               "speed": "float3(60.0 + rand(120.0), (rand(2.0) - 1.0) * 14.0, 10.0 + rand(25.0))", "follows": True,
               "along": True, "size": THICK, "colour": "User.ElementColour.rgb * (0.6 + rand(1.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "0.6 + 0.5 * {age}"},
    "Smoke": {"material": "MI_FX_Smoke", "burst": 24, "life": (0.6, 1.1), "wide": (100, 150), "tall": (100, 150),
              "at": "float3(rand(400.0), (rand(2.0) - 1.0) * 15.0, rand(25.0) - 15.0)",
              "speed": "float3(20.0, 0.0, 20.0 + rand(20.0))", "follows": True, "size": THICK,
              "colour": "User.ElementColourDark.rgb * 1.5", "alpha": "1.0 - {age} * {age}",
              "grow": "0.6 + 0.6 * {age}", "behind": True},
    "Embers": {"material": "MI_FX_Ember", "burst": 50, "life": (0.35, 1.0), "wide": (7, 11), "tall": (28, 48),
               "at": "float3(rand(400.0), (rand(2.0) - 1.0) * 20.0, rand(30.0) - 10.0)",
               "speed": "float3(60.0 + rand(160.0), (rand(2.0) - 1.0) * 90.0, 40.0 + rand(110.0))", "falls": -260,
               "follows": True, "along": True, "size": THICK, "colour": "User.ElementColour.rgb * (5.0 + rand(5.0))",
               "alpha": "1.0 - {age} * {age}", "grow": "1.0 - 0.7 * {age}"},
}
SYSTEMS = {"NS_Layer_Demonic": LAYER, "NS_Body_Glow": GLOW, "NS_Way_Demonic": WAY}


def stop(why: str) -> None:
    unreal.log_error(why)
    raise SystemExit(1)


def tool(name: str, tools: str = SYSTEM_TOOLS, **arguments):
    """Run one of the engine's tools and answer what it returned."""
    call = unreal.ToolsetRegistry.execute_tool(tools, name, json.dumps(arguments))
    if call is None:
        stop(f"{name}: the registry answered nothing")
    give_up = time.monotonic() + 30.0
    while not call.is_complete and time.monotonic() < give_up:
        time.sleep(0.05)
    if not call.is_complete:
        stop(f"{name}: no answer in 30 seconds")
    if call.error:
        stop(f"{name}: {call.error}\n  asked: {json.dumps(arguments)[:1500]}")
    answer = call.value
    answer = json.loads(answer) if isinstance(answer, str) and answer.strip() else answer
    return answer.get("returnValue") if isinstance(answer, dict) else answer


def asset(path: str) -> dict[str, str]:
    return {"refPath": path}


class System:
    def __init__(self, name: str):
        path = f"{FOLDER}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            stop(f"{path} already exists. Remove its file and run this again.")
        self.name, self.path = name, f"{path}.{name}"
        tool("CreateNiagaraSystem", assetName=name, assetPath=FOLDER,
             templateSystem=asset("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
        # THE TEMPLATE BRINGS AN EMITTER, and nothing reports it as an issue.
        tool("RemoveEmitter", emitterToRemove=self.at("Fountain"))
        colour = asset("/Script/CoreUObject.LinearColor")
        tool("AddUserVariables", system=asset(self.path), variablesToAdd=[
            {"name": f"User.{user}", "type": {"classStructOrEnum": colour}, "description": why,
             "defaultValue": {"struct": colour, "value": dict(zip("rgba", default, strict=True))}}
            for user, default, why in (
                ("ElementColour", (1, 1, 1, 1), "The damage type's main colour, set by the game. White: nothing set it."),
                ("ElementColourDark", (0, 0, 0, 1), "The damage type's dark colour, set by the game."))])
        tool("SetSystemData", system=asset(self.path),
             systemData={"propertyValues": json.dumps({"EffectType": asset(EFFECT_TYPE)})})

    def at(self, emitter="", script="", module="", renderer=-1, inputs=()):
        return {"system": asset(self.path), "emitterName": emitter, "scriptName": script, "moduleName": module,
                "rendererIndex": renderer, "inputNameStack": list(inputs)}

    def module(self, emitter: str, script: str, path: str, **inputs) -> None:
        """Add a module and set its inputs, each named with _ for a space."""
        name = path.rsplit("/", 1)[-1]
        said = tool("AddModule", moduleLocationRef=self.at(emitter, script), moduleAsset=asset(f"{path}.{name}"))
        self.set(emitter, script, said["moduleName"], **inputs)

    def set(self, emitter: str, script: str, module: str, **inputs) -> None:
        for name, value in inputs.items():
            name = name.replace("_", " ")
            tool("SetStackInputData", stackInputRef=self.at(emitter, script, module, inputs=[name]),
                 inputData=self.value(emitter, script, module, name, value))

    def value(self, emitter: str, script: str, module: str, name: str, value) -> dict:
        extra = "/Script/NiagaraEditor.NiagaraExt_StackInputData_"
        if isinstance(value, bool):
            # TRUE IS -1 to Niagara.
            return {"struct": asset("/Script/Niagara.NiagaraBool"), "value": {"value": -1 if value else 0}}
        if isinstance(value, int):
            return {"struct": asset("/Script/Niagara.NiagaraInt32"), "value": {"value": value}}
        if isinstance(value, float):
            return {"struct": asset("/Script/Niagara.NiagaraFloat"), "value": {"value": value}}
        if value.startswith("="):
            return {"struct": asset(extra + "HlslExpression"), "value": {"hlslExpression": value[1:]}}
        # A CHOICE, by the words the editor shows: the names behind them are not in the order shown.
        now = tool("GetStackInputData", stackInputRef=self.at(emitter, script, module, inputs=[name]))
        kind = now["value"]["enum"]
        told = tool("UEnum_Info", INFO_TOOLS, enum=kind)
        told = json.loads(told) if isinstance(told, str) else told
        for one in told["Values"]:
            if one["DisplayName"] == value:
                return {"struct": asset(extra + "Enum"),
                        "value": {"enum": kind, "enumName": one["Name"], "displayName": value}}
        return stop(f"{module}, {name}: no choice {value!r} among {[one['DisplayName'] for one in told['Values']]}")

    def emitter(self, name: str, spec: dict) -> None:
        tool("AddEmitter", system=asset(self.path), templateEmitter=asset(MINIMAL), emitterName=name)
        lasts = "rate" in spec
        if spec.get("follows"):
            tool("SetEmitterData", emitter=self.at(name),
                 emitterData={"propertyValues": json.dumps({"bLocalSpace": True})})
        self.set(name, EMITTER, "EmitterState", Life_Cycle_Mode="Self", Loop_Behavior="Infinite" if lasts else "Once",
                 Loop_Duration=1.0 if lasts else float(spec["life"][1]))
        if lasts:
            self.module(name, EMITTER, "/Niagara/Modules/Emitter/SpawnRate", SpawnRate=float(spec["rate"]))
        else:
            self.module(name, EMITTER, "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous", Spawn_Count=spec["burst"])

        def between(pair) -> str:
            return f"{float(pair[0])} + rand({float(pair[1] - pair[0])})"

        # A PARTICLE THAT FOLLOWS THE BODY IS PLACED IN THE BODY'S OWN SPACE, which the scale has already stretched.
        far = "1.0" if spec.get("follows") else S
        self.set(name, SPAWN, "InitializeParticle", Lifetime=f"={between(spec['life'])}", Color_Mode="Direct Set",
                 Color=f"=float4({spec['colour']}, 1.0)", UsePositionOffset=True,
                 Position_Offset=f"=({spec['at']}) * {far}", Sprite_Size_Mode="Non-Uniform",
                 Sprite_Size=f"=float2({between(spec['wide'])}, {between(spec['tall'])}) * {spec.get('size', S)}")
        if "tilt" in spec:
            self.set(name, SPAWN, "InitializeParticle", Sprite_Rotation_Mode="Direct Angle (Degrees)",
                     Sprite_Rotation_Angle=f"=(rand(2.0) - 1.0) * {float(spec['tilt'])}")
        if "speed" in spec:
            self.module(name, SPAWN, "/Niagara/Modules/Spawn/Velocity/AddVelocity", Velocity=f"=({spec['speed']}) * {far}")
        if "falls" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Update/Forces/GravityForce",
                        Gravity=f"=float3(0, 0, {spec['falls']}) * {S}")
        if "speed" in spec:
            self.module(name, UPDATE, "/Niagara/Modules/Solvers/SolveForcesAndVelocity")
        self.module(name, UPDATE, "/Niagara/Modules/Update/Color/ScaleColor", ScaleA=True,
                    Scale_Alpha=f"={spec['alpha'].format(age=AGE)}")
        self.module(name, UPDATE, "/Niagara/Modules/Update/Size/ScaleSpriteSize",
                    Scale_Sprite_Size_Mode="Uniform", Uniform_Scale_Factor=f"={spec['grow'].format(age=AGE)}")
        tool("SetRendererData", renderer=self.at(name, renderer=0), rendererData={"propertyValues": json.dumps({
            "Material": asset(f"{MATERIALS}/{spec['material']}.{spec['material']}"), "bCastShadows": False,
            "Alignment": "VelocityAligned" if spec.get("along") else "Automatic",
            "SortOrderHint": -1 if spec.get("behind") else 0})})

    def save(self) -> None:
        summary = json.dumps(tool("GetSystemSummary", system=asset(self.path)))
        for emitter in SYSTEMS[self.name]:
            if f'"{emitter}"' not in summary:
                stop(f"{self.name} has no emitter {emitter}")
        # THE TOOLS DO NOT ALWAYS MARK WHAT THEY CHANGED, so it is saved regardless, and the file is looked at.
        if not unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False):
            stop(f"Could not save {self.path}")
        content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
        file = content / "Effects" / "Systems" / "Skills" / f"{self.name}.uasset"
        if not file.is_file() or time.time() - file.stat().st_mtime > 120:
            stop(f"{file} was not written")
        unreal.log(f"Built {self.path}: {len(SYSTEMS[self.name])} emitters, {file.stat().st_size} bytes.")


def build() -> None:
    for name, emitters in SYSTEMS.items():
        system = System(name)
        for emitter, spec in emitters.items():
            system.emitter(emitter, spec)
        system.save()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the skill effects raised {type(error).__name__}: {error}")
        sys.exit(1)
