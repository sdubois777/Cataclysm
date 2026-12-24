"""The material of the funeral procession's coffin (`ACataclysmFunerealProcession`), and the two meshes that wear it. Runs inside the editor, from Unreal 5.9 on,
after `tools/models/skill_import.py` has brought SM_Death_coffin_carried and SM_Death_coffin_fallen in:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_coffin.py

THE GAME PUTS NO MATERIAL ON THE COFFIN, so the mesh must bring its own. The materials of the skills' signs cannot serve: they read from the skill when a thing
came and when it goes. This one shows the same three pictures and stands still.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_death_signs as signs  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

NAME, COFFINS = "M_Death_Thing", ("SM_Death_coffin_carried", "SM_Death_coffin_fallen")
#: The third picture's red, green and blue: roughness, the shade in the cracks, and where there is anything at all.
SKIN = """
Rough = max(Mask.r, 0.7);
float3 Skins = Colour * lerp(0.25, 1, saturate(Mask.g / 0.8));
Glow = Skins * Lift;
return Skins;
"""


def build() -> None:
    meshes = [signs.found(f"{signs.MODELS}/{name}") for name in COFFINS]
    replace(f"{fx.MATERIALS}/{NAME}")
    made = fx.create(NAME, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    g = fx.Graph(made)
    pictures = {name: g.node(unreal.MaterialExpressionTextureSample, texture=signs.found(f"{signs.MODELS}/{signs.PICTURES}{name}"),
                             sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
                for name, kind in (("colour", "COLOR"), ("normal", "NORMAL"), ("rough_shade_cover", "MASKS"))}
    seen = code(g, SKIN, {"Colour": pictures["colour"], "Mask": pictures["rough_shade_cover"]} | signs.scalars(g, {"Lift": 0.10}), THREE,
                (("Glow", THREE), ("Rough", ONE)))
    for out, where in (((seen, "return"), unreal.MaterialProperty.MP_BASE_COLOR), ((seen, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ((seen, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS), (pictures["normal"], unreal.MaterialProperty.MP_NORMAL),
                       ((pictures["rough_shade_cover"], "B"), unreal.MaterialProperty.MP_OPACITY_MASK), (g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)):
        g.out(out, where)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    for mesh in meshes:
        slots = len(mesh.get_editor_property("static_materials"))
        if slots != 1:
            fx.stop(f"{mesh.get_name()} has {slots} materials, not one")
        mesh.set_material(0, made)
        fx.save(mesh)
    unreal.log(f"The coffin's material is on {', '.join(COFFINS)}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the coffin's material raised {type(error).__name__}: {error}")
        sys.exit(1)
