"""Build what tells the Reaper from every other Wraith: a cold light on its outline, and pale mist and light round it. Issue #3502.

    python tools/run_editor_python.py --allow-rendering tools/generate_reaper_glow.py

`--allow-rendering` is needed from Unreal 5.9, which compiles no material without a renderer
(`run_editor_python.ALLOW_RENDERING`).

This runs inside the editor's interpreter, not the system Python (`tools/run_editor_python.py`), after
`tools/generate_effect_materials.py`. It builds what has no file: to build one anew, remove `M_FX_ReaperGlow.uasset` or
`MI_FX_ColdLight.uasset` from `game/Content/Effects/Materials/`, or `NS_Reaper_Glow.uasset` from `game/Content/Effects/Systems/Enemies/`.

`ACataclysmWraithCharacter::BecomeTheReaper` puts both on. One hit of its scythe kills, so the glow has to be seen before the
Reaper is near: the light on the floor reaches 4.5 m, further than the scythe.

COLD AND QUIET, no flame and no spark. Nothing here begins or ends while it is watched: every sprite swells and sinks.

M_FX_ReaperGlow lies over the Reaper's own materials, the pack's fourth skin. It darkens them, because that skin is dark grey under a
dungeon's light, and adds light: on the outline, and in thin veins that drift slowly.
NS_Reaper_Glow has its middle at the capsule's middle and plays until the game stops it. `User.Floor` says how far below that the
floor lies, and `User.ElementColour` is the glow's colour.
"""
from __future__ import annotations

import pathlib
import sys
import time

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_skill_effects as effects  # noqa: E402

FOLDER = "/Game/Effects/Systems/Enemies"
#: One hit kills, so it is never left out to save time (`docs/Niagara_Conventions.md` section 4).
EFFECT_TYPE = "/Game/Effects/EffectTypes/FXT_MustBeSeen.FXT_MustBeSeen"
SYSTEM, MATERIAL = "NS_Reaper_Glow", "M_FX_ReaperGlow"
SCALARS = {"Outline": 1.5, "Veins": 0.7, "Dark": 0.92}
#: The light on the floor. IT COVERS AND NOT ONLY ADDS: blue light added to a bright floor was seen as white (2026-12-23).
POOL_MATERIAL = "MI_FX_ColdLight"
POOL_NUMBERS = {"NoiseAmount": 0.45, "NoiseSpeed": 0.12, "NoiseScale": 0.8, "Wobble": 0.1, "Softness": 1.0, "Heat": 0.6, "Cover": 0.8,
                "Falloff": 1.5, "FadeNear": 0.5}

ICE = "User.ElementColour.rgb"
OUT = effects.OUT
#: TWO AT A TIME, each half a life behind the other: their two strengths add up to the same at every moment.
STEADY = {"rate": 1.0, "life": (2.0, 2.0), "alpha": "sin({age} * 3.14159) * sin({age} * 3.14159)", "follows": True}
SWELL = "sin({age} * 3.14159)"

GLOW = {
    # THE LIGHT ON THE FLOOR, which is seen before the Reaper itself. A sprite, so that a bright floor shows it too.
    "Pool": {**STEADY, "material": POOL_MATERIAL, "wide": (900, 900), "tall": (900, 900), "at": "float3(0, 0, 2)", "floor": True,
             "colour": f"{ICE} * {ICE} * 0.8", "grow": "0.94 + 0.12 * {age}", "behind": True},
    # AND A REAL ONE, on walls and on whoever stands near. It throws no shadow.
    "Light": {**STEADY, "light": 650.0, "wide": (1, 1), "tall": (1, 1), "at": "float3(0, 0, 70)", "colour": f"{ICE} * 7.0",
              "grow": "1.0"},
    # Round the helm.
    "Halo": {**STEADY, "material": "MI_FX_Glow", "wide": (150, 150), "tall": (150, 150), "at": "float3(0, 0, 75)",
             "colour": f"{ICE} * 1.3", "grow": "0.92 + 0.16 * {age}", "behind": True},
    # Low mist that creeps outward and stays a little behind a Reaper that walks.
    "Mist": {"material": "MI_FX_Smoke", "rate": 13, "life": (1.8, 3.0), "wide": (170, 270), "tall": (90, 150),
             "at": f"{OUT} * rand(130.0) + float3(0.0, 0.0, 22.0 - User.Floor)", "speed": f"{OUT} * (18.0 + rand(30.0))",
             "tilt": 12, "colour": f"{ICE} * 0.55", "alpha": f"0.55 * {SWELL}", "grow": "0.7 + 0.5 * {age}", "behind": True},
    # Thin breath that leaves the shoulders.
    "Breath": {"material": "MI_FX_Smoke", "rate": 6, "life": (1.1, 1.9), "wide": (40, 70), "tall": (70, 120),
               "at": f"{OUT} * (18.0 + rand(18.0)) + float3(0.0, 0.0, 10.0 + rand(60.0))",
               "speed": f"{OUT} * 8.0 + float3(0.0, 0.0, 22.0 + rand(26.0))", "tilt": 20, "colour": f"{ICE} * 0.7",
               "alpha": f"0.4 * {SWELL}", "grow": "0.6 + 0.7 * {age}", "behind": True},
}

#: The effect's last part, which makes no particle (`system`).
NOTHING = "Nothing"


class Graph(fx.Graph):
    def scalar(self, name: str):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])


class System(effects.System):
    def save(self) -> None:
        if not unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False):
            fx.stop(f"Could not save {self.path}")
        content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
        file = content / "Effects" / "Systems" / "Enemies" / f"{self.name}.uasset"
        if not file.is_file() or time.time() - file.stat().st_mtime > 120:
            fx.stop(f"{file} was not written")
        unreal.log(f"Built {self.path}: {len(GLOW)} emitters, {file.stat().st_size} bytes.")


def material() -> None:
    made = fx.create(MATERIAL, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise")
    g = Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    where = g.node(unreal.MaterialExpressionTextureCoordinate)
    one = g.picture("Noise", noise, g.add(g.times(where, 3.0), g.pair(g.times(now, 0.03), g.times(now, 0.05))))
    other = g.picture("Noise", noise, g.add(g.times(where, 5.3), g.pair(g.times(now, -0.04), g.times(now, 0.02))))
    # A VEIN where the two noises are nearly the same: a thin line that bends and never stands still.
    apart = g.node(unreal.MaterialExpressionAbs)
    g.wire(g.minus(one, other), apart, "")
    vein = g.held(g.minus(1.0, g.times(apart, 38.0)))
    edge = g.node(unreal.MaterialExpressionFresnel, exponent=4.2, base_reflect_fraction=0.0)
    colour = (g.node(unreal.MaterialExpressionVectorParameter, parameter_name="ElementColour",
                     default_value=unreal.LinearColor(0.25, 0.65, 1.0, 1.0)), "")
    light = g.add(g.times(edge, g.scalar("Outline")), g.times(g.times(vein, one), g.scalar("Veins")))
    g.out(g.times(colour, light), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.scalar("Dark"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    unreal.log(f"Built {fx.MATERIALS}/{MATERIAL}")


def pool() -> None:
    made = fx.create(POOL_MATERIAL, fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    fx.LIBRARY.set_material_instance_parent(made, unreal.EditorAssetLibrary.load_asset(f"{fx.MATERIALS}/M_FX_Sprite"))
    for name, value in POOL_NUMBERS.items():
        fx.LIBRARY.set_material_instance_scalar_parameter_value(made, name, value)
        if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(made, name) - value) > 0.0001:
            fx.stop(f"{POOL_MATERIAL}: {name} was not set")
    fx.LIBRARY.update_material_instance(made)
    fx.save(made)


def system() -> None:
    # THE CLASS BUILDS INTO THE FOLDER AND WITH THE EFFECT TYPE ITS MODULE NAMES, which are the player's skills'.
    effects.FOLDER, effects.EFFECT_TYPE = FOLDER, EFFECT_TYPE
    made = System(SYSTEM)
    for name, spec in GLOW.items():
        made.emitter(name, spec)
    # THE LAST EMITTER A SCRIPT ADDS IS LEFT NOT COMPILED, white, not placed and never fading, and here taking a further one
    # away again did not help (`generate_skill_effects.build` does that): on two films, 2026-12-23, whichever part was then the
    # last stood as a line of white shapes behind a Reaper that walked. No still picture showed it. So the last one stays,
    # and makes nothing.
    made.emitter(NOTHING, {**GLOW["Pool"], "rate": 0.0})
    made.save()


def build() -> None:
    for path, make in ((f"{fx.MATERIALS}/{MATERIAL}", material), (f"{fx.MATERIALS}/{POOL_MATERIAL}", pool),
                       (f"{FOLDER}/{SYSTEM}", system)):
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.log(f"{path} is there already.")
        else:
            make()


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the Reaper's glow raised {type(error).__name__}: {error}")
        sys.exit(1)
