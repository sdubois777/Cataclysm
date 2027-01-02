"""Gives the materials that lie on a body, and that exist already, the two usages a body of our own needs.

    python tools/run_editor_python.py --allow-rendering tools/set_body_layer_usage.py

The player's own body, head, hair and clothes are moved by morph targets. A material that was not made for
skeletal meshes AND for morph targets is replaced by the engine's grey material on such a mesh in a packaged
game (`SkeletalMeshSceneProxy.cpp`, 1836 to 1862). The scripts that make these materials ask for both since
2026-12-31, but running them again would make every sign, model and layer of Death, War and the Void anew, and
some of them need models that are not in git. This script changes the one setting in the files that exist and
nothing of their look: it loads each material, sets both usages, compiles it and saves it.

A material that is not there is named and left out. One that has both already is not saved again.
`tools/tests/test_body_layers_ask_for_morph_targets.py` holds this list against the scripts.
"""

from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402

LAID_ON_BODIES = (
    "/Game/Effects/Materials/M_Death_Body", "/Game/Effects/Materials/M_Death_Shroud",
    "/Game/Effects/Materials/M_Death_Soul",
    "/Game/Effects/Materials/M_Death_Bare",
    "/Game/Effects/Materials/M_Void_Slime",
    "/Game/Effects/Materials/M_Void_Swells",
    "/Game/Effects/Materials/M_Void_Outline",
    "/Game/Effects/Materials/M_Void_FarEdge",
    "/Game/Effects/Materials/M_Void_WetAll",
    "/Game/Effects/Materials/M_FX_TestFloor",
    "/Game/Effects/Materials/M_War_Stripe",
    "/Game/Effects/Materials/M_War_Dents",
    "/Game/Effects/Materials/M_FX_ReaperGlow",
    "/Game/Effects/Materials/M_FX_BodyEmbers",
    "/Game/Effects/Materials/M_FX_BodyHeat",
    "/Game/Effects/M_EchoGhost",
    "/Game/Models/DeathServants/M_Death_Body",
)
USAGES = ("used_with_skeletal_mesh", "used_with_morph_targets")


def build() -> None:
    changed, had, missing = [], [], []
    for path in LAID_ON_BODIES:
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            missing.append(path)
            unreal.log(f"BODY LAYERS: {path} is not here")
            continue
        made = unreal.EditorAssetLibrary.load_asset(path)
        if not isinstance(made, unreal.Material):
            fx.stop(f"{path} is not a material")
        if all(made.get_editor_property(usage) for usage in USAGES):
            had.append(path)
            unreal.log(f"BODY LAYERS: {path} had both usages")
            continue
        for usage in USAGES:
            fx.set_and_check(made, usage, True)
        unreal.MaterialEditingLibrary.recompile_material(made)
        fx.save(made)
        changed.append(path)
        unreal.log(f"BODY LAYERS: {path} has both usages now")
    unreal.log(f"BODY LAYERS: {len(changed)} changed, {len(had)} had both, {len(missing)} not here")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Setting the usages of the bodies' layers raised {type(error).__name__}: {error}")
        sys.exit(1)
