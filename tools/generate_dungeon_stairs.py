"""The stairs of the dungeons with walls, and the grate over them while they are shut. Runs inside the editor:

    blender --background --factory-startup --python tools/models/dungeon_stairs.py -- <folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_dungeon_stairs.py

`CATACLYSM_DUNGEON_STAIRS` names the folder that the first one filled. `ACataclysmDungeonStairs` shows both. The stairs wear the stone of the walls' tops, but
lighter, a little lighter than the floor beside them, so that they are found. The grate wears dark brown rust, made here of the pictures of War's iron
(`import_machines.py`): War's own material leaves half of its rusted iron bare, which is nearly white in the sun.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_dungeon_stone as stone  # noqa: E402
import generate_effect_materials as fx  # noqa: E402

#: What `M_Dungeon_WallTop` is multiplied by; the walls' tops have 0.5. In the pictures of 2026-12-24 the floor had 69 of 255, the steps 96.
BRIGHT = 0.84
WAR = "/Game/Models/War"

#: Rust all over. Where the picture has bare iron the crust is older and nearly black. Tone holds what `stairs_grate.py` wrote on each corner: green is an edge
#: that is rubbed bright where the crust is thin, blue the piece's own shade. Told is open, rough and metal.
RUST = """
float Grain = dot(Iron, float3(0.3333, 0.3333, 0.3333));
float Bright = 0.65 * Tone.g * smoothstep(0.3, 0.85, Told.b);
Metal = Bright;
Rough = lerp(0.92, 0.5, Bright);
float3 Crust = lerp(float3(0.066, 0.040, 0.026), float3(0.033, 0.025, 0.020), saturate(Told.b)) * (0.3 + 14 * Grain) * (0.85 + 0.3 * Tone.b);
return lerp(Crust, float3(0.17, 0.155, 0.14), Bright);
"""


def there(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def rust():
    made, g = stone.begun("Rust", True)
    at = unreal.MaterialSamplerType
    seen = {name: g.node(unreal.MaterialExpressionTextureSample, texture=there(f"{WAR}/T_War_{name}"), sampler_type=kind)
            for name, kind in (("colour", at.SAMPLERTYPE_COLOR), ("orm", at.SAMPLERTYPE_MASKS), ("normal", at.SAMPLERTYPE_NORMAL))}
    all_ = stone.code(g, RUST, {"Iron": seen["colour"], "Told": seen["orm"], "Tone": g.node(unreal.MaterialExpressionVertexColor)}, stone.THREE,
                      (("Rough", stone.ONE), ("Metal", stone.ONE)))
    g.out((all_, "Metal"), unreal.MaterialProperty.MP_METALLIC)
    stone.finish(g, made, {"return": (all_, "return"), "Rough": (all_, "Rough"), "Skin": seen["normal"]})
    return made


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_DUNGEON_STAIRS") or fx.stop("CATACLYSM_DUNGEON_STAIRS does not name the models' folder"))
    missing = [name for name in ("stairs", "stairs_grate") if not (folder / f"{name}.fbx").is_file()]
    if missing:
        fx.stop(f"not in {folder}: {', '.join(missing)}")
    top = there(f"{stone.HERE}/M_Dungeon_WallTop")
    stone.replace(f"{stone.HERE}/MI_Dungeon_Stairs")
    lighter = fx.create("MI_Dungeon_Stairs", stone.HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    fx.LIBRARY.set_material_instance_parent(lighter, top)
    if not fx.LIBRARY.set_material_instance_scalar_parameter_value(lighter, "Bright", BRIGHT) \
            and abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(lighter, "Bright") - BRIGHT) > 0.001:
        fx.stop("the stairs' stone did not take its brightness")
    fx.save(lighter)
    stone.model(folder, "stairs", lighter)
    stone.model(folder, "stairs_grate", rust())
    unreal.log("Made the dungeon's stairs and their grate.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the dungeon's stairs raised {type(error).__name__}: {error}")
        sys.exit(1)
