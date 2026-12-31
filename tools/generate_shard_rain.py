"""Build the black glass of Shard Rain: `SM_Void_Glass` with its material. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_shard_rain.py

`--allow-rendering` is required from Unreal 5.9: without a renderer it refuses to compile a material.

It replaces what it built before. The shape is in `shard_rain_shapes.py`, what the material works out in `shard_rain_texts.py`, and
`CataclysmShardRainLook.cpp` puts the pieces where they belong.
"""
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_void_forms as forms  # noqa: E402
import shard_rain_shapes as shapes  # noqa: E402
import shard_rain_texts as texts  # noqa: E402


def build() -> None:
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    forms.model("SM_Void_Glass", shapes.glass(), forms.material("Glass", texts.MOVES, forms.WET + texts.SKIN, False, noise))
    unreal.log("Built the glass of Shard Rain.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the glass of Shard Rain raised {type(error).__name__}: {error}")
        sys.exit(1)
