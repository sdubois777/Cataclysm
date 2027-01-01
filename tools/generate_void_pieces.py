"""The pieces of the Void's town in the engine: houses, chapel, black arms and what they leave. Runs inside the editor:

    blender --background --factory-startup --python tools/models/void_town_export.py -- <pieces>
    python tools/run_editor_python.py --allow-rendering tools/generate_void_pieces.py

`CATACLYSM_VOID_PIECES` names the folder the first wrote. `CATACLYSM_VOID_SETS` names the folders that hold the three picture sets (`house_colour.png` and so
on), with `;` between them. Everything is made again from scratch into `/Game/Models/VoidTown/Pieces`; the ground's own things beside it are not touched.
`CATACLYSM_VOID_PIECES_ONLY=materials` leaves pictures and models as they are and makes the materials alone.

ONE MATERIAL FOR STONE AND WOOD, `M_Void_Stone`, worn with the houses' or the chapel's pictures. ONE FOR WHAT LIVES, `M_Void_Living`, and the same without
its movement, `M_Void_Growth`, so that what lies still costs no more than stone. All three go on instanced models.

WHAT LIVES MOVES AT ITS CORNERS (`MOVES`): `tools/models/void_town_export.py` says what each corner carries, and its `seen_by_the_game` takes the same steps in
Python, which the tests hold beside the drawing's own eye. An arm sways by what it is along its length; lids shut for a quarter of a second every 4 to 9;
the ball turns toward the player, whose place is the one vector of `MPC_Void_Town`: the game writes it each frame (`CataclysmTownPieces::TellThePlayersPlace`).
EVERY WORD THAT TIMES AN ARM OR AN EYE COMES FROM ITS PLACE IN THE WORLD, so no two go together and no number has to be given to an instance.
"""
from __future__ import annotations

import json
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402
from generate_void_town import finish, lit, number, there  # noqa: E402

HERE = "/Game/Models/VoidTown/Pieces"
SETS = ("house", "chapel", "living", "things")
KINDS = ("colour", "normal", "orm")
#: The look of a row of the table (`ECataclysmTownPieceLook`): the material it is made from, its pictures, and its numbers.
LOOKS = {
    "House": ("Stone", "house", {}),
    "Chapel": ("Stone", "chapel", {}),
    "Arm": ("Living", "living", {"Sway": 12.0}),
    "ArmLying": ("Living", "living", {"Sway": 4.0}),
    "ArmToCity": ("Living", "living", {"Sway": 12.0, "HazeFrom": 200.0, "HazeLong": 9000.0, "HazeMost": 0.42}),
    "Growth": ("Growth", "living", {}),
    "Things": ("Stone", "things", {}),
    # WHAT HAS GONE DOWN is a dark shape in the haze, and hangs where everything else is gone already.
    "Sunken": ("Stone", "things", {"FadeFrom": 200.0, "FadeTo": 2300.0, "FadeMost": 0.94}),
    "City": ("City", "city", {}),
}

#: What every pixel needs: the picture's colour, darkened in its joints, its own relief, and how much of it the haze below the ground has taken.
SKIN = """
float3 Open = Orm.Sample(OrmSampler, UV).rgb;
float2 Bent = Normals.Sample(NormalsSampler, UV).rg * 2 - 1;
Skin = float3(Bent, sqrt(saturate(1 - dot(Bent, Bent))));
Rough = Open.g;
float3 Seen = Colour.Sample(ColourSampler, UV).rgb * Mark.r * 2 * (0.65 + 0.35 * Open.r) * Bright;
float Below = max(FloorAt - Where.z, 0);
"""

STONE = SKIN + """
float Hazy = FadeMost * smoothstep(FadeFrom, FadeTo, Below);
Glow = HAZE * Hazy;
return Seen * (1 - Hazy);
"""

#: THE GLOW is the pictures' own, violet where it shines through skin and paler in an eye. Below the ground an arm fades into the haze, and only its rim stands in violet light.
LIVING = SKIN + """
float Hazy = HazeMost * (1 - exp(-max(Below - HazeFrom, 0) / HazeLong));
float Side = smoothstep(0.50, 1.0, 1 - saturate(dot(normalize(N), normalize(V))));
Glow = lerp(Violet, Pale, smoothstep(0.12, 0.45, Open.b)) * Open.b * Shine * (1 - Hazy) + (HAZE + VEIN * Side) * Hazy;
return Seen * (1 - Hazy);
"""

MOVES = """
// WHAT THE CORNER CARRIES. The engine turns the second number of every place over.
float3 R = float3(A.x, 1 - A.y, B.x) * 100, H = float3(1 - B.y, C.x, 1 - C.y), Q = R;
float Lid = round(Mark.b * 2 - 1), Long = length(H), Share = Mark.a;
// THE PIECE'S OWN PLACE, the same for all its corners, and the eye's.
float3 Origin = Where - X * At.x - Y * At.y - Z * At.z, Middle = At - R;
if (Long > 0.5)
{
	float3 Eye = Origin + X * Middle.x + Y * Middle.y + Z * Middle.z, Axle = H / Long;
	float Turn = 0;
	if (abs(Lid) > 0.5)
	{
		// THE TIME BETWEEN TWO BLINKS swings between 4 and 9 seconds; Off is how many seconds the next or the last is away.
		float Own = dot(Eye, float3(0.0213, 0.0171, 0.0119)), Slow = Now * 0.23 + Own * 1.7;
		float Off = abs(frac(Now / 5.54 + 0.28 * sin(Slow) + Own) - 0.5) / (1 / 5.54 + 0.0644 * cos(Slow));
		float Open = Hold < 0 ? smoothstep(0.125, 0.21, Off) : Hold;
		// THE GAME'S AXES ARE A MIRROR of the drawing's, so every turn goes the other way round.
		Turn = -Lid * (Long - 0.86) * (1 - Open);
		Q = Q * cos(Turn) + cross(Axle, Q) * sin(Turn) + Axle * dot(Axle, Q) * (1 - cos(Turn));
	}
	else if (Player.w > 0.5)
	{
		float3 Way = Player.xyz - Eye, To = float3(dot(Way, X), dot(Way, Y), dot(Way, Z));
		float3 Up = abs(Axle.z) < 0.94 ? float3(0, 0, 1) : float3(1, 0, 0), Across = normalize(cross(Up, Axle)), Over = cross(Axle, Across);
		float Ahead = dot(To, Axle), Beside = dot(To, Across), High = dot(To, Over);
		// WHO STANDS BEHIND THE EYE is not looked for, or it would jump from one corner to the other.
		float Cares = smoothstep(-0.5, 0.1, Ahead / max(length(To), 1));
		float Side = clamp(atan2(Beside, Ahead), -0.55, 0.55) * Cares, Lift = -clamp(atan2(High, length(float2(Ahead, Beside))), -0.25, 0.25) * Cares;
		Q = Q * cos(Lift) + cross(Across, Q) * sin(Lift) + Across * dot(Across, Q) * (1 - cos(Lift));
		Q = Q * cos(Side) + cross(Over, Q) * sin(Side) + Over * dot(Over, Q) * (1 - cos(Side));
	}
}
float3 Goes = Q - R;
// THE SWAY: two slow waves of 7.3 and 8.9 seconds that run up the arm, each arm at another point of them. Never more than Sway at the tip.
float Beat = dot(Origin.xy, float2(0.0131, 0.0173));
float2 Waves = float2(sin(6.28319 * Now / 7.3 + Beat - 1.6 * Share), 0.6 * sin(6.28319 * Now / 8.9 + 1.9 * Beat - 2.1 * Share)) / 1.17;
return X * Goes.x + Y * Goes.y + Z * Goes.z + float3(Waves * Sway * Share * Share, 0);
"""


#: THE CITY gives its own light: the picture's, which holds up to MOST of it, and the engine doubles what glows (docs/Void_Town_Plan.md). Only what is warm in it flickers, slowly.
CITY = """
float3 Seen = Colour.Sample(ColourSampler, UV).rgb;
float Warm = saturate((Seen.r - 1.15 * Seen.b) * 9);
float Flicker = sin(UV.x * 371 + Now * 2.1) * sin(UV.y * 409 - Now * 1.7) + 0.6 * sin((UV.x + UV.y) * 233 + Now * 3.3);
return Seen * Bright * (1 + 0.20 * Warm * Flicker);
"""


def imported(file: pathlib.Path, name: str, options=None) -> None:
    replace(f"{HERE}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": str(file), "destination_path": HERE, "destination_name": name, "automated": True, "save": False, "replace_existing": True, "options": options}.items():
        if value is not None:
            task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def pictures(found: dict) -> None:
    kinds = unreal.TextureCompressionSettings
    for (which, kind), path in found.items():
        name = f"T_Void_{which}_{kind}"
        imported(path, name)
        made = there(f"{HERE}/{name}")
        # THE PICTURES HAVE GREEN UP, the engine wants it down.
        asked = {"srgb": kind == "colour", "compression_settings": kinds.TC_NORMALMAP if kind == "normal" else kinds.TC_BC7, "flip_green_channel": kind == "normal", "never_stream": True}
        for key, value in asked.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        unreal.log(f"VOID PIECE PICTURE {name}: {made.blueprint_get_size_x()} by {made.blueprint_get_size_y()}")


def collection() -> None:
    """Where the player stands: one vector for all eyes of the town. Its fourth number is 1 while there is a player."""
    replace(f"{HERE}/MPC_Void_Town")
    made = fx.create("MPC_Void_Town", HERE, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    player = unreal.CollectionVectorParameter()
    player.set_editor_property("parameter_name", "Player")
    player.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    made.set_editor_property("vector_parameters", [player])
    fx.save(made)


def axis(g, x: float, y: float, z: float):
    """One of the piece's own axes in the world, as long as the piece is large."""
    made = g.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.wire(g.triple(x, y, z), made, "")
    return made


def moves(g, mark):
    places = {letter: g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=number) for letter, number in (("A", 1), ("B", 2), ("C", 3))}
    # BEFORE THE CORNERS MOVED, or the movement would feed itself.
    where = g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    player = g.node(unreal.MaterialExpressionCollectionParameter, collection=there(f"{HERE}/MPC_Void_Town"), parameter_name="Player")
    asked = places | {"Where": where, "At": g.node(unreal.MaterialExpressionPreSkinnedPosition), "Mark": mark, "Now": g.node(unreal.MaterialExpressionTime), "Player": player,
                      "X": axis(g, 1, 0, 0), "Y": axis(g, 0, 1, 0), "Z": axis(g, 0, 0, 1), "Sway": number(g, "Sway", 12.0), "Hold": number(g, "Hold", -1.0)}
    return code(g, MOVES, asked, THREE)


def material(name: str, words: str, lives: bool, moved: bool):
    replace(f"{HERE}/M_Void_{name}")
    made = fx.create(f"M_Void_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    g = fx.Graph(made)
    colour = g.node(unreal.MaterialExpressionVertexColor)
    mark = g.pair(colour, (colour, "A"))
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Mark": mark, "Where": g.node(unreal.MaterialExpressionWorldPosition), "FloorAt": number(g, "FloorAt", 0.0), "Bright": number(g, "Bright", 1.0)}
    samplers = unreal.MaterialSamplerType
    for parameter, kind, sampler in (("Colour", "colour", samplers.SAMPLERTYPE_COLOR), ("Normals", "normal", samplers.SAMPLERTYPE_NORMAL), ("Orm", "orm", samplers.SAMPLERTYPE_LINEAR_COLOR)):
        asked[parameter] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=parameter, texture=there(f"{HERE}/T_Void_{'living' if lives else 'house'}_{kind}"), sampler_type=sampler)
    if not lives:
        asked |= {"FadeFrom": number(g, "FadeFrom", 120.0), "FadeTo": number(g, "FadeTo", 640.0), "FadeMost": number(g, "FadeMost", 1.0)}
    if lives:
        asked |= {"N": g.node(unreal.MaterialExpressionVertexNormalWS), "V": g.node(unreal.MaterialExpressionCameraVectorWS), "Shine": number(g, "Shine", 0.5),
                  "HazeFrom": number(g, "HazeFrom", 45.0), "HazeLong": number(g, "HazeLong", 520.0), "HazeMost": number(g, "HazeMost", 0.93)}
        # VIOLET, NEVER PINK: red stays well under half of blue.
        for parameter, light in {"Violet": (0.27, 0.13, 1.0), "Pale": (0.42, 0.34, 1.0)}.items():
            whole = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=parameter, default_value=unreal.LinearColor(*light, 1.0))
            only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
            g.wire(whole, only, "")
            asked[parameter] = only
    seen = code(g, lit(words), asked, THREE, (("Skin", THREE), ("Rough", ONE), ("Glow", THREE)))
    if moved:
        g.out(moves(g, mark), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    finish(g, made, {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", (seen, "Rough"): "ROUGHNESS", (seen, "Glow"): "EMISSIVE_COLOR"}, 0.62 if lives else 0.38)
    return made


def city():
    """A sheet that is seen 65 m below the floor: no light falls on it, no haze is added, both are in its picture."""
    made = fx.create("M_Void_City", HERE, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"used_with_instanced_static_meshes": True, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    colour = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Colour", texture=there(f"{HERE}/T_Void_city_colour"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Colour": colour, "Now": g.node(unreal.MaterialExpressionTime), "Bright": number(g, "Bright", 1.0)}
    finish(g, made, {code(g, CITY, asked, THREE, ()): "EMISSIVE_COLOR"}, None)
    return made


def materials() -> None:
    for look in LOOKS:
        replace(f"{HERE}/MI_Void_{look}")
    for which in ("Stone", "Living", "Growth", "City"):          # before the collection they read: a material that loses it is compiled again and fails aloud
        replace(f"{HERE}/M_Void_{which}")
    collection()
    made = {"Stone": material("Stone", STONE, False, False), "Living": material("Living", LIVING, True, True), "Growth": material("Growth", LIVING, True, False), "City": city()}
    for look, (parent, which, numbers) in LOOKS.items():
        one = fx.create(f"MI_Void_{look}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made[parent])
        for parameter, kind in (("Colour", "colour"), ("Normals", "normal"), ("Orm", "orm"))[: 1 if parent == "City" else 3]:
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, parameter, there(f"{HERE}/T_Void_{which}_{kind}"))
        for key, value in numbers.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, key, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, key) - value) > 1e-3:
                fx.stop(f"MI_Void_{look}: {key} did not take {value}")
        fx.save(one)
        unreal.log(f"VOID PIECE LOOK {look}: {parent} with the pictures of {which} {numbers or ''}")


def model(folder: pathlib.Path, name: str, told: dict) -> None:
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    imported(folder / f"{name}.fbx", f"SM_Void_{name}", ui)
    made = there(f"{HERE}/SM_Void_{name}")
    if len(made.static_materials) != 1:
        fx.stop(f"SM_Void_{name} has {len(made.static_materials)} slots")
    made.set_material(0, there(f"{HERE}/MI_Void_{told['look']}"))
    if LOOKS[told["look"]][0] == "Living":
        # WHAT SWAYS reaches out of the box it was made with.
        for key in ("positive_bounds_extension", "negative_bounds_extension"):
            made.set_editor_property(key, unreal.Vector(14.0, 14.0, 4.0))
    fx.save(made)
    # A mesh does not say it itself in Python; a script's run has no instance of the subsystem, so its default object is asked (`generate_war_signs.py`).
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    sets = meshes.get_num_uv_channels(made, 0)
    if sets < (4 if LOOKS[told["look"]][0] in ("Living", "Growth") else 1):
        fx.stop(f"SM_Void_{name} kept {sets} sets of places: its eyes would not know where they are")
    size, many = made.get_bounding_box(), made.get_num_triangles(0)
    wrong = max(abs(a - b) for a, b in zip((size.min.x, size.min.y, size.min.z, size.max.x, size.max.y, size.max.z), (*told["low"], *told["high"]), strict=True))
    if wrong > (15.0 if LOOKS[told["look"]][0] == "Living" else 1.0):
        fx.stop(f"SM_Void_{name} reaches from {size.min} to {size.max}, and its file says from {told['low']} to {told['high']}")
    if many != told["triangles"]:
        unreal.log_warning(f"VOID PIECE MODEL {name}: {many} triangles in the engine, {told['triangles']} in its file")
    unreal.log(f"VOID PIECE MODEL {name}: {many} triangles, {sets} sets of places, {told['look']}")


def models(folder: pathlib.Path) -> None:
    """Every model. One that cannot be made does not take the later ones with it: the end names all that failed."""
    known, failed = json.loads((folder / "void_pieces.json").read_text()), []
    for name, told in known.items():
        try:
            model(folder, name, told)
        except (SystemExit, Exception) as why:  # noqa: BLE001 - whatever stops one model is said, and the next is made
            unreal.log_error(f"VOID PIECE MODEL {name}: NOT MADE: {type(why).__name__}: {why}")
            failed.append(name)
    if failed:
        fx.stop(f"{len(failed)} of {len(known)} pieces of the Void's town were NOT MADE: {', '.join(failed)}")
    unreal.log(f"VOID PIECES: {len(known)} models")


def build() -> None:
    whole = os.environ.get("CATACLYSM_VOID_PIECES_ONLY") != "materials"
    if whole:
        folder = pathlib.Path(os.environ.get("CATACLYSM_VOID_PIECES") or fx.stop("CATACLYSM_VOID_PIECES does not name the folder of the pieces"))
        places = [pathlib.Path(one) for one in (os.environ.get("CATACLYSM_VOID_SETS") or fx.stop("CATACLYSM_VOID_SETS does not name the folders of the pictures")).split(";")]
        found = {(which, kind): next((place / f"{which}_{kind}.png" for place in places if (place / f"{which}_{kind}.png").is_file()), None) for which, kind in (*((which, kind) for which in SETS for kind in KINDS), ("city", "colour"))}
        missing = [f"{which}_{kind}.png" for (which, kind), path in found.items() if path is None] + ([] if (folder / "void_pieces.json").is_file() else ["void_pieces.json"])
        if missing:
            fx.stop(f"not there: {', '.join(missing)}")
        pictures(found)
    materials()
    if whole:
        models(folder)
    unreal.log("VOID PIECES: DONE.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the pieces of the Void's town raised {type(error).__name__}: {error}")
        sys.exit(1)
