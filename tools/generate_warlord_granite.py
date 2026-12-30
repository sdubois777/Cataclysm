"""Build the stone War's boss turns to in Reforged: one dark gray granite with a fine grain and cracks that open and smoulder as he breaks out.

    python tools/run_editor_python.py --allow-rendering tools/generate_warlord_granite.py

**`--allow-rendering` is required from Unreal 5.9**: without a renderer its `recompile_material` refuses to compile a material in a commandlet. See
`run_editor_python.ALLOW_RENDERING`. This runs inside the editor's interpreter, not the system Python.

AFTER A CHANGE OF ITS WORDS, RUN IT AGAIN AND COMMIT THE FILE it makes, `game/Content/Effects/M_WarlordGranite.uasset`, which the game names
(`ACataclysmWarlordCharacter::StoneMaterialPath`).

**Remove the asset first when it is there**, as `tools/generate_stone_material.py` asks for its own: the boss's class holds the material from the
editor's start, and `tools/generate_telegraph_material.py`'s `build()` records why a delete or an edit inside the editor both fail then.

    rm game/Content/Effects/M_WarlordGranite.uasset

WHAT IT MAKES. One material, lit and opaque, MARKED FOR SKELETAL MESHES (his body is one; without the mark a packaged game draws it with the engine's
default material, the owner's play of 2026-12-12). Its look is the shader words of `tools/warlord_granite.py`, which says what they draw and why, worked
out from where a point lies on his body as it was made. One number the game sets: `Breaks`, 0 to 1.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import warlord_granite as granite  # noqa: E402
from generate_ground_looks import ONE, THREE, code  # noqa: E402

ASSET_PATH = f"{granite.FOLDER}/{granite.NAME}"


def build() -> None:
    made = fx.create(granite.NAME, granite.FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    # DRAWN ON HIS BODY, A SKELETAL MESH. See the module docstring.
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    g = fx.Graph(made)
    # WHERE THE POINT LIES ON THE BODY AS IT WAS MADE. Known at the corners only, so it is carried to the pixels, as Death's servants do theirs.
    carried = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(g.node(unreal.MaterialExpressionPreSkinnedPosition), carried, "")
    # AND WHICH WAY IT FACES THERE, for the edges that are worn: from how fast this turns from pixel to pixel.
    faces = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(g.node(unreal.MaterialExpressionPreSkinnedNormal), faces, "")
    asked = {"P": carried, "N": faces, "Now": g.node(unreal.MaterialExpressionTime),
             granite.BREAKS: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=granite.BREAKS, default_value=0.0)}
    look = code(g, granite.words(), {name: asked[name] for name in granite.ASKS}, THREE,
                tuple((name, {1: ONE, 3: THREE}[many]) for name, many in granite.GIVES.items()))
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("Tilt", unreal.MaterialProperty.MP_NORMAL)):
        g.out((look, out), where)
    g.out(g.number(0.0), unreal.MaterialProperty.MP_METALLIC)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    unreal.log(f"Built {ASSET_PATH}: lit, opaque, used with skeletal meshes, the number {granite.BREAKS!r}, {len(granite.words())} letters of shader words.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_PATH} raised {type(error).__name__}: {error}")
        sys.exit(1)
