"""Build the ground that Death's skills break. Runs inside the editor, from Unreal 5.9 on:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_grounds.py

NOT RUN YET (2026-12-23). It needs `M_FX_BrokenGround` of `tools/generate_ground_looks.py`, whose instances these are, and the pictures of
`tools/death_ground_pictures.py`, which it runs itself. NOTHING IN IT GLOWS: the pictures hold no heat.
"""
from __future__ import annotations

import pathlib
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import replace  # noqa: E402

#: What differs from the material's defaults. It gives way within a fifth of a second; `Char` turns the grey stone into black earth.
LOOKS = {"OpenGrave": {"Spread": 0.2, "Steps": 48.0, "Char": 0.55}, "OneGrave": {"Spread": 0.12, "Steps": 32.0, "Char": 0.55}}


def pictures() -> dict:
    folder = pathlib.Path(tempfile.mkdtemp(prefix="death_ground_"))
    # BY THE PYTHON OF THIS MACHINE: the editor's own has neither numpy nor Pillow.
    made = subprocess.run(["python", str(pathlib.Path(__file__).with_name("death_ground_pictures.py")), str(folder)], capture_output=True, text=True, check=False)
    if made.returncode:
        fx.stop(f"the pictures were not made: {made.stderr[-600:]}")
    names = [f"T_Ground_Death_{look}_{letter}" for look in LOOKS for letter in "AB"]
    tasks = []
    for name in names:
        replace(f"{fx.TEXTURES}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name, "automated": True,
                           "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in names:
        found[name] = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} was not brought in")
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "address_x": unreal.TextureAddress.TA_CLAMP,
                           "address_y": unreal.TextureAddress.TA_CLAMP}.items():
            fx.set_and_check(found[name], key, value)
        fx.save(found[name])
    return found


def build() -> None:
    parent = unreal.EditorAssetLibrary.load_asset(f"{fx.MATERIALS}/M_FX_BrokenGround") or fx.stop("M_FX_BrokenGround is not there")
    for look in LOOKS:
        replace(f"{fx.MATERIALS}/MI_Death_Ground_{look}")
    found = pictures()
    for look, values in LOOKS.items():
        one = fx.create(f"MI_Death_Ground_{look}", fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, parent)
        for letter in "AB":
            picture = found[f"T_Ground_Death_{look}_{letter}"]
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, letter, picture)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(one, letter) != picture:
                fx.stop(f"MI_Death_Ground_{look}: the picture {letter} was not set")
        for name, value in values.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, name, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, name) - value) > 1e-4:
                fx.stop(f"MI_Death_Ground_{look}: {name} did not take {value}")
        fx.LIBRARY.update_material_instance(one)
        fx.save(one)
    unreal.log(f"Built {len(LOOKS)} of the grounds that Death's skills break.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Death's grounds raised {type(error).__name__}: {error}")
        sys.exit(1)
