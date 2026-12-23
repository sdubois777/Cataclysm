"""The stone floor and the block wall of the films (`tools/skill_film.py`), of our own pictures. Runs inside the editor, from Unreal 5.9 on:

    python tools/run_editor_python.py --allow-rendering tools/generate_film_stone.py

`CATACLYSM_FILM_STONE` names the folder that `tools/models/stone_pictures.py` filled: stone_floor_ and stone_wall_, each with colour (the shade of the joints is in
it already), normal (green down) and rough_shade_height (red is roughness, green how much light reaches a place, blue the height, which is not used).

FOR FILMS ONLY, so `/Game/Film` is not among the folders the packaged game always takes in. NO BOUGHT PACK: until 2026-12-23 the films stood on MysticDungeon,
whose seller forbids its use with AI, and the coordinator took it out.

THE PICTURE IS LAID BY THE PLACE IN THE WORLD and not by the mesh: the dungeon's floor and walls are one cube, stretched to every length. The camera shows about
twice as much floor as one picture covers, so a wide noise makes the stone lighter and darker, and the same slab is not seen to come again.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Film"
#: What is made, and how many centimetres of the world its picture covers.
STONES = {"Floor": 800.0, "Wall": 400.0}
KINDS = ("colour", "normal", "rough_shade_height")
#: The pictures reflect a seventh of the light. A dungeon's stone is darker, and pale signs have to be read on it.
BRIGHT = 0.5

#: Seen from above, right is +X and down is +Y. On a wall down is down, and right is whichever of +X and +Y runs along it.
STONE = """
float3 Up = abs(N);
bool Level = Up.z > max(Up.x, Up.y), AlongY = Up.x > Up.y;
float3 Right = Level || !AlongY ? float3(1, 0, 0) : float3(0, 1, 0), Down = Level ? float3(0, 1, 0) : float3(0, 0, -1);
float2 UV = float2(dot(Where, Right), dot(Where, Down)) / Tile;
float2 Told = Mask.Sample(MaskSampler, UV).rg;
float2 Tilt = (Normals.Sample(NormalsSampler, UV).rg * 2 - 1);
Skin = normalize(Right * Tilt.x + Down * Tilt.y + N * sqrt(saturate(1 - dot(Tilt, Tilt))));
Rough = Told.r;
Open = Told.g;
float Wide = Noise.Sample(NoiseSampler, float2(dot(Where, Right), dot(Where, Down)) / 1700).r;
return Colour.Sample(ColourSampler, UV).rgb * Bright * lerp(0.75, 1.2, saturate(Wide));
"""


def pictures(folder: pathlib.Path) -> dict[str, unreal.Texture2D]:
    names = {f"T_Film_{stone}_{kind}": folder / f"stone_{stone.lower()}_{kind}.png" for stone in STONES for kind in KINDS}
    missing = [file.name for file in names.values() if not file.is_file()]
    if missing:
        fx.stop(f"not in {folder}: {', '.join(missing)}")
    tasks = []
    for name, file in names.items():
        replace(f"{HERE}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(file), "destination_path": HERE, "destination_name": name, "automated": True, "save": False,
                           "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    kinds, wrap, found = unreal.TextureCompressionSettings, unreal.TextureAddress.TA_WRAP, {}
    for name in names:
        made = unreal.EditorAssetLibrary.load_asset(f"{HERE}/{name}") or fx.stop(f"{name} was not imported")
        squeezed = kinds.TC_NORMALMAP if name.endswith("_normal") else kinds.TC_MASKS if name.endswith("_height") else kinds.TC_BC7
        for key, value in {"srgb": name.endswith("_colour"), "compression_settings": squeezed, "address_x": wrap, "address_y": wrap}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        found[name] = made
    return found


def material(name: str, tile: float, found: dict[str, unreal.Texture2D]) -> None:
    replace(f"{HERE}/M_Film_{name}")
    made = fx.create(f"M_Film_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    seen = code(g, STONE, {
        "Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Tile": g.number(tile),
        "Bright": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Bright", default_value=BRIGHT)} | {
        asked: g.node(unreal.MaterialExpressionTextureObject, texture=found[f"T_Film_{name}_{kind}" if kind in KINDS else kind],
                      sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}"))
        for asked, kind, sampler in (("Colour", "colour", "COLOR"), ("Normals", "normal", "NORMAL"), ("Mask", "rough_shade_height", "MASKS"),
                                     ("Noise", "noise", "MASKS"))},
        THREE, (("Skin", THREE), ("Rough", ONE), ("Open", ONE)))
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Skin", unreal.MaterialProperty.MP_NORMAL),
                       ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("Open", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)):
        g.out((seen, out), where)
    g.out(g.number(0.3), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    found = pictures(pathlib.Path(os.environ.get("CATACLYSM_FILM_STONE") or fx.stop("CATACLYSM_FILM_STONE does not name the pictures' folder")))
    found["noise"] = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    for name, tile in STONES.items():
        material(name, tile, found)
    unreal.log(f"Made the films' stone: {', '.join(STONES)}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the films' stone raised {type(error).__name__}: {error}")
        sys.exit(1)
