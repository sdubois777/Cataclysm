"""The stone of the dungeons with walls: floor, walls and the broken tops of the walls, all our own. Runs inside the editor:

    python tools/models/stone_pictures.py <folder>
    blender --background --factory-startup --python tools/models/dungeon_wall_tops.py -- <folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_dungeon_stone.py

`CATACLYSM_DUNGEON_STONE` names the folder that the first two filled. Everything is made again from scratch into `/Game/Models/Dungeon`, which the packaged
game takes in; `ACataclysmDungeonFloor` wears it.

THE PICTURE IS LAID BY THE PLACE IN THE WORLD and not by the mesh: the dungeon's floor and walls are one cube, stretched to every length.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Models/Dungeon"
#: What is made, and how many centimetres of the world its picture covers.
STONES = {"Floor": 1200.0, "Wall": 400.0}
KINDS = ("colour", "normal", "rough_shade_height")
#: The broken tops of the walls (`tools/models/dungeon_wall_tops.py`), and the size of the two pictures of `stone_pictures.fields` and `soil`.
CAPS = (*(f"cap_{k}" for k in range(1, 7)), "corner_1", "corner_2")
FIELDS_CM, SOIL_CM = 4800.0, 660.0
#: The pictures reflect a seventh of the light. A dungeon's stone is darker, and pale signs have to be read on it.
BRIGHT = 0.5

#: Seen from above, right is +X and down is +Y. On a wall down is down, and right is whichever of +X and +Y runs along it.
WALL = """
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
return Colour.Sample(ColourSampler, UV).rgb * Bright * lerp(0.75, 1.2, saturate(Wide)) * (Level ? 0.6 : 1.45);
"""

#: The floor lies under earth that fills the joints and covers whole fields. How high a slab lies decides where the earth ends. What is larger than a slab
#: is a picture of its own, `stone_pictures.fields`.
FLOOR = """
float2 At = float2(Where.x, Where.y);
float3 Field = Fields.Sample(FieldsSampler, At / FieldsCm).rgb;
float2 Soil = Soils.Sample(SoilsSampler, At / SoilCm).rg;
float2 UV = At / Tile;
float3 Told = Mask.Sample(MaskSampler, UV).rgb;
float Dirt = Field.g, Worn = Field.b;
float Cover = smoothstep(-0.08, 0.08, 0.12 + 0.60 * Dirt + (Soil.r - 0.5) * 0.8 - Told.b);
float2 Tilt = (Normals.Sample(NormalsSampler, UV).rg * 2 - 1) * (1 - 0.7 * Cover);
Skin = normalize(float3(Tilt, 0) + N * sqrt(saturate(1 - dot(Tilt, Tilt))));
Rough = lerp(Told.r - 0.12 * Worn, 0.95, Cover);
Open = lerp(Told.g, 1, Cover * 0.7);
float3 Stone = Colour.Sample(ColourSampler, UV).rgb * lerp(float3(1, 1, 1), float3(0.84, 0.74, 0.63), Dirt) * (1 + 0.15 * Worn) * (0.875 + 0.25 * Field.r);
return lerp(Stone, float3(0.099, 0.083, 0.066) * (0.65 + 0.9 * Soil.r) * (0.85 + 0.3 * Soil.g), Cover) * Bright * 0.56;
"""

#: The tops of the walls, about a third darker than the floor, so that the eye goes to the way. Tone holds what `dungeon_wall_tops.py` wrote on each corner: brightness, light, earth.
TOP = """
float2 Seen = Mask.Sample(MaskSampler, UV).rg;
Rough = lerp(Seen.r, 0.95, Tone.b);
Open = Seen.g * Tone.g;
float3 Stone = Colour.Sample(ColourSampler, UV).rgb;
float Lump = dot(Stone, float3(2, 2, 2));
return lerp(Stone * Tone.r * 2, float3(0.099, 0.083, 0.066) * (0.55 + 0.45 * Lump) * Tone.r * 2, Tone.b) * Tone.g * Bright * TOP_LEVEL;
""".replace("TOP_LEVEL", "0.31")


def pictures(folder: pathlib.Path) -> dict[str, unreal.Texture2D]:
    names = {f"T_Dungeon_{stone}_{kind}": folder / f"stone_{stone.lower()}_{kind}.png" for stone in (*STONES, "Plain") for kind in KINDS}
    names |= {f"T_Dungeon_{one}": folder / f"stone_{one.lower()}.png" for one in ("Fields", "Soil")}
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
        squeezed = kinds.TC_NORMALMAP if name.endswith("_normal") else kinds.TC_VECTOR_DISPLACEMENTMAP if name.endswith(("_Fields", "_Soil")) else kinds.TC_BC7
        for key, value in {"srgb": name.endswith("_colour"), "compression_settings": squeezed, "address_x": wrap, "address_y": wrap,
                           # THE ENGINE CANNOT TELL how large a picture laid by the place in the world is seen, and showed a small one (2026-12-23).
                           "never_stream": True}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        found[name] = made
    return found


def finish(g, made, seen) -> None:
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Skin", unreal.MaterialProperty.MP_NORMAL),
                       ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("Open", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)):
        if out in seen:
            g.out(seen[out], where)
    g.out(g.number(0.3), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def begun(name: str, tangent: bool):
    replace(f"{HERE}/M_Dungeon_{name}")
    made = fx.create(f"M_Dungeon_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", tangent)
    return made, fx.Graph(made)


def picture(g, found, kind: str, sampler: str):
    return g.node(unreal.MaterialExpressionTextureObject, texture=found[kind], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}"))


def material(name: str, words: str, stone: str, more: tuple, numbers: dict, found: dict[str, unreal.Texture2D]) -> None:
    """A surface laid by the place in the world."""
    made, g = begun(name, False)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS),
             "Bright": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Bright", default_value=BRIGHT)}
    asked |= {key: g.number(value) for key, value in numbers.items()}
    asked |= {key: picture(g, found, f"T_Dungeon_{stone}_{kind}", sampler) for key, kind, sampler in
              (("Colour", "colour", "COLOR"), ("Normals", "normal", "NORMAL"), ("Mask", "rough_shade_height", "LINEAR_COLOR"))}
    asked |= {key: picture(g, found, kind, sampler) for key, kind, sampler in more}
    seen = code(g, words, asked, THREE, (("Skin", THREE), ("Rough", ONE), ("Open", ONE)))
    finish(g, made, {out: (seen, out) for out in ("return", "Skin", "Rough", "Open")})


def top_material(found) -> None:
    made, g = begun("WallTop", True)
    place = g.node(unreal.MaterialExpressionTextureCoordinate)
    tone = g.node(unreal.MaterialExpressionVertexColor)
    # ONLY RED, GREEN AND BLUE of a corner's colour; its first way out of the node holds those three.
    seen = code(g, TOP, {"UV": place, "Tone": tone, "Bright": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Bright", default_value=BRIGHT),
                         "Colour": picture(g, found, "T_Dungeon_Plain_colour", "COLOR"), "Mask": picture(g, found, "T_Dungeon_Plain_rough_shade_height", "LINEAR_COLOR")},
                THREE, (("Rough", ONE), ("Open", ONE)))
    bent = g.node(unreal.MaterialExpressionTextureSample, texture=found["T_Dungeon_Plain_normal"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.wire(place, bent, "UVs")
    finish(g, made, {"return": (seen, "return"), "Rough": (seen, "Rough"), "Open": (seen, "Open"), "Skin": bent})


def model(folder: pathlib.Path, name: str, wears) -> None:
    """One model out of `folder` into the game's files, wearing the material it is given."""
    replace(f"{HERE}/SM_Dungeon_{name}")
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        data.set_editor_property(key, value)
    task = unreal.AssetImportTask()
    for key, value in {"filename": str(folder / f"{name}.fbx"), "destination_path": HERE, "destination_name": f"SM_Dungeon_{name}", "automated": True,
                       "save": False, "replace_existing": True, "options": ui, "factory": unreal.FbxFactory()}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.EditorAssetLibrary.load_asset(f"{HERE}/SM_Dungeon_{name}") or fx.stop(f"{name} was not imported")
    made.set_material(0, wears)
    fx.save(made)
    size = made.get_bounding_box()
    unreal.log(f"DUNGEON MODEL {name}: {made.get_num_triangles(0)} triangles, from {size.min} to {size.max}")


def caps(folder: pathlib.Path) -> None:
    wears = unreal.EditorAssetLibrary.load_asset(f"{HERE}/M_Dungeon_WallTop") or fx.stop("M_Dungeon_WallTop is not there")
    for name in CAPS:
        model(folder, name, wears)


def build() -> None:
    found = pictures(pathlib.Path(os.environ.get("CATACLYSM_DUNGEON_STONE") or fx.stop("CATACLYSM_DUNGEON_STONE does not name the pictures' folder")))
    folder = pathlib.Path(os.environ["CATACLYSM_DUNGEON_STONE"])
    found["noise"] = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    noise = (("Noise", "noise", "MASKS"),)
    material("Floor", FLOOR, "Floor", (("Fields", "T_Dungeon_Fields", "LINEAR_COLOR"), ("Soils", "T_Dungeon_Soil", "LINEAR_COLOR")),
             {"Tile": STONES["Floor"], "FieldsCm": FIELDS_CM, "SoilCm": SOIL_CM}, found)
    material("Wall", WALL, "Wall", noise, {"Tile": STONES["Wall"]}, found)
    top_material(found)
    caps(folder)
    unreal.log(f"Made the dungeon's stone: {', '.join(STONES)}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the dungeon's stone raised {type(error).__name__}: {error}")
        sys.exit(1)
