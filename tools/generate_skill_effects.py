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
    """A point inside a circle of this radius, between two heights. The same number twice would be a line, so two are drawn."""
    return (f"float3((rand(2.0) - 1.0) * {radius * 0.8}, (rand(2.0) - 1.0) * {radius * 0.8}, "
            f"{low} + rand({high - low}))")


#: One emitter: how many, how long, how large, from where, how fast, in what colour, and how it changes.
#: `burst` makes them at once, `rate` so many a second for as long as the effect lasts. `follows` keeps them on the body.
LAYER = {
    # CORE FLASH: gone before the eye rests on it.
    "Flash": {"material": "MI_FX_Glow", "burst": 1, "life": (0.12, 0.12), "wide": (190, 190), "tall": (190, 190),
              "at": "float3(0, 0, 35)", "colour": "User.ElementColour.rgb * 14.0", "alpha": "1.0 - {age}",
              "grow": "0.6 + 0.6 * {age}"},
    # ENERGY AND GLOW, the primary shape: tongues of flame that stand up and are eaten away.
    "Flames": {"material": "MI_FX_Flame", "burst": 11, "life": (0.4, 0.75), "wide": (45, 75), "tall": (90, 160),
               "at": disc(65, 15, 40), "speed": "float3(0, 0, 60 + rand(110.0))",
               "colour": "User.ElementColour.rgb * (5.0 + rand(4.0))", "alpha": "1.0 - {age} * {age}",
               "grow": "0.55 + 0.65 * {age}"},
    # DARK SMOKE behind the flames, so they show on a light floor.
    "Smoke": {"material": "MI_FX_Smoke", "burst": 5, "life": (0.7, 1.1), "wide": (80, 120), "tall": (80, 120),
              "at": disc(60, 25, 55), "speed": "float3(0, 0, 50 + rand(50.0))",
              "colour": "User.ElementColourDark.rgb * 1.5", "alpha": "0.75 * (1.0 - {age})",
              "grow": "0.6 + 0.8 * {age}", "behind": True},
    # SPARKS: outlive the flash, thrown up and falling back.
    "Embers": {"material": "MI_FX_Ember", "burst": 26, "life": (0.45, 1.0), "wide": (4, 7), "tall": (14, 26),
               "at": disc(55, 10, 40), "speed": "float3((rand(2.0) - 1.0) * 170, (rand(2.0) - 1.0) * 170, 170 + rand(260.0))",
               "falls": -520, "along": True, "colour": "User.ElementColour.rgb * (12.0 + rand(14.0))",
               "alpha": "1.0 - {age}", "grow": "1.0 - 0.7 * {age}"},
    # DISTORTION: heat above it.
    "Haze": {"material": "M_FX_Haze", "burst": 2, "life": (0.5, 0.7), "wide": (150, 170), "tall": (170, 200),
             "at": "float3(0, 0, 60)", "speed": "float3(0, 0, 60)", "colour": "float3(1, 1, 1)",
             "alpha": "1.0 - {age}", "grow": "0.8 + 0.4 * {age}"},
}
GLOW = {
    # A soft light around the body, two or three over each other, so that it swells and sinks and never stands still.
    "Aura": {"material": "MI_FX_Glow", "rate": 2.5, "life": (0.9, 1.2), "wide": (150, 170), "tall": (210, 230),
             "at": "float3(0, 0, 5)", "follows": True, "colour": "User.ElementColour.rgb * 1.6",
             "alpha": "0.5 * min(1.0, {age} * 4.0) * (1.0 - {age})", "grow": "0.9 + 0.2 * {age}"},
    # Tongues that lick up the outline.
    "Licks": {"material": "MI_FX_Flame", "rate": 16, "life": (0.45, 0.8), "wide": (22, 34), "tall": (55, 95),
              "at": disc(34, -80, 35), "speed": "float3(0, 0, 60 + rand(50.0))", "follows": True,
              "colour": "User.ElementColour.rgb * (4.0 + rand(3.0))", "alpha": "0.9 * (1.0 - {age} * {age})",
              "grow": "0.5 + 0.6 * {age}"},
    # Embers that stay behind where the body was, which shows the speed.
    "Embers": {"material": "MI_FX_Ember", "rate": 14, "life": (0.5, 0.9), "wide": (3, 5), "tall": (10, 18),
               "at": disc(36, -70, 60), "speed": "float3((rand(2.0) - 1.0) * 30, (rand(2.0) - 1.0) * 30, 70 + rand(90.0))",
               "along": True, "colour": "User.ElementColour.rgb * (10.0 + rand(10.0))", "alpha": "1.0 - {age}",
               "grow": "1.0 - 0.6 * {age}"},
}
SYSTEMS = {"NS_Layer_Demonic": LAYER, "NS_Body_Glow": GLOW}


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
                 Sprite_Size=f"=float2({between(spec['wide'])}, {between(spec['tall'])}) * {S}")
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
