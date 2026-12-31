"""One of Death's servants on real bones (own-dead's bodies): brings the body and its own three pictures in, and dresses it. Inside the editor:

    CATACLYSM_MODEL_FOLDER=<folder> CATACLYSM_SERVANT=SkeletalMage:mage python tools/run_editor_python.py --allow-rendering generate_death_body.py

`CATACLYSM_LIGHTER=0.85` makes the painted colour of that body darker by 15 percent; without it the picture stays as it was painted. The first word names the body (`<first>.fbx`), the second its pictures (`<second>_colour.png`, `_normal.png`,
`_rough_shade_cover_metal.png`); `<first>_places.json` lies beside them.

`CATACLYSM_ONLY_THE_MESH=1` brings the mesh in again and leaves its pictures and its material as they are.

EACH BODY HAS PICTURES OF ITS OWN, so one material, `M_Death_Body`, holds the shader and each body an instance of it with its pictures and the
place of its eyes. The shader is death-looks' `M_Death_Servant` with metal added and the eyes' place as a parameter.

METAL LIES IN THE ALPHA AND STARTS AT 4 OF 255: the engine writes over red, green and blue where a PNG's alpha is exactly 0.
"""
import json
import os
import pathlib
import sys

import unreal

HERE = pathlib.Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE / "models")]
import death_servant_import as bodies  # noqa: E402
import generate_death_servants as old  # noqa: E402
import generate_death_signs as signs  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import own_movements  # noqa: E402
import voidling_import as shared  # noqa: E402
from generate_ground_looks import ONE, THREE, code  # noqa: E402

FOLDER, PARENT = "/Game/Models/DeathServants", "M_Death_Body"
KINDS = {"colour": "COLOR", "normal": "NORMAL", "rough_shade_cover_metal": "MASKS"}
NO_METAL = 4.0 / 255.0

SKIN = old.SKIN.replace("float3(abs(P.x) - SIDE, P.y - AHEAD, P.z - UP)", "float3(abs(P.x) - Eyes.x, P.y - Eyes.y, P.z - Eyes.z)").replace(
    "Rough = max(Mask.r, 0.7);", f"Metal = saturate((Mask.a - {NO_METAL:.5f}) / {1.0 - NO_METAL:.5f}) * (1 - Told.z);\nRough = max(Mask.r, lerp(0.7, 0.3, Metal));")
#: THE EYES ARE BALLS OF 0.28 CM RADIUS, 0.7 of a pixel wide at 8 m on a screen of 1920. So they grow with the distance, to 1 cm radius at 8 m and never by more than
#: 1.2 cm: only corners with blue in them move, and theirs are the eyes alone. `Where` is the place seen from the camera.
MOVES = old.MOVES.replace("return float3(By * Far, -0.06 * dot(By, By) * Far);",
                          "return float3(By * Far, -0.06 * dot(By, By) * Far) + N * step(0.5, Eye) * clamp(length(Where) * 0.00125 - 0.28, 0, 1.2);")
if "Where" not in MOVES or "SIDE" in SKIN or "Metal =" not in SKIN:
    raise ValueError("the shader of generate_death_servants.py has other words than this script replaces")


def three_of(g, vector):
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(vector, only, "")
    return only


def parent(pictures):
    """The shader, made once. A body that comes later finds it."""
    path = f"{FOLDER}/{PARENT}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return signs.found(path)
    made = fx.create(PARENT, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    g = fx.Graph(made)
    told, now = signs.scalars(g, old.SCALARS), g.node(unreal.MaterialExpressionTime)
    corner, uv = g.node(unreal.MaterialExpressionVertexColor), g.node(unreal.MaterialExpressionTextureCoordinate)
    seen = {name: g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=pictures[name],
                         sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}")) for name, kind in KINDS.items()}
    eyes = three_of(g, g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Eyes", default_value=unreal.LinearColor(0.0, 0.0, 0.0, 1.0)))
    at = g.node(unreal.MaterialExpressionPreSkinnedPosition)
    moved = code(g, MOVES, {
        "P": at, "Loose": (corner, "R"), "Eye": (corner, "B"), "Now": now, "Seed": told["Seed"], "N": g.node(unreal.MaterialExpressionVertexNormalWS),
        "Where": g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)}, THREE)
    skin = code(g, SKIN, {
        "UV": uv, "P": signs.carried(g, at), "Told": corner, "Colour": seen["colour"], "Mask": (seen["rough_shade_cover_metal"], "RGBA"), "Eyes": eyes, "Now": now,
        "FallsAt": told["FallsAt"], "Seed": told["Seed"], "Lift": told["Lift"], "Deep": told["Deep"], "Least": told["Least"], "Lighter": told["Lighter"],
        "Noise": signs.picture(g, signs.found(f"{fx.TEXTURES}/T_FX_Noise"), "MASKS")}, THREE, (("Glow", THREE), ("Rough", ONE), ("Cover", ONE), ("Metal", ONE)))
    g.out(moved, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    g.out(seen["normal"], unreal.MaterialProperty.MP_NORMAL)
    for out, where in (("return", "BASE_COLOR"), ("Glow", "EMISSIVE_COLOR"), ("Rough", "ROUGHNESS"), ("Cover", "OPACITY_MASK"), ("Metal", "METALLIC")):
        g.out((skin, out), getattr(unreal.MaterialProperty, f"MP_{where}"))
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def dressed(name, pictures, eyes):
    path = f"{FOLDER}/MI_Death_{name}"
    made = signs.found(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else fx.create(
        f"MI_Death_{name}", FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    fx.LIBRARY.set_material_instance_parent(made, parent(pictures))
    for word, picture in pictures.items():
        fx.LIBRARY.set_material_instance_texture_parameter_value(made, word, picture)
        if fx.LIBRARY.get_material_instance_texture_parameter_value(made, word) != picture:
            fx.stop(f"{name}: {word} was not set")
    fx.LIBRARY.set_material_instance_vector_parameter_value(made, "Eyes", unreal.LinearColor(*eyes, 1.0))
    fx.LIBRARY.set_material_instance_scalar_parameter_value(made, "Lighter", float(os.environ.get("CATACLYSM_LIGHTER", "1.0")))
    fx.LIBRARY.update_material_instance(made)
    fx.save(made)
    return made


def main():
    folder = pathlib.Path(os.environ["CATACLYSM_MODEL_FOLDER"])
    name, picture = os.environ["CATACLYSM_SERVANT"].split(":")
    places = json.loads((folder / f"{name}_places.json").read_text(encoding="utf-8"))["sockets"]
    left, right = places["eye_l"]["at"], places["eye_r"]["at"]
    if max(abs(left[0] + right[0]), abs(left[1] - right[1]), abs(left[2] - right[2])) > 0.05:
        fx.stop(f"the eyes at {left} and {right} do not stand opposite each other")
    shared.HERE = bodies.HERE
    skeleton, physics = unreal.load_asset(bodies.PLAYER + "Meshes/SK_Mannequin"), unreal.load_asset(bodies.PLAYER + "Rigs/PA_Mannequin")
    if not skeleton or not physics:
        fx.stop("the player's skeleton or its physics parts are missing")
    only_the_mesh = os.environ.get("CATACLYSM_ONLY_THE_MESH") == "1"
    pictures = None if only_the_mesh else shared.pictures(picture, f"Death_{name}", "rough_shade_cover_metal")
    bodies.body(name, skeleton, physics)
    body = signs.found(f"{FOLDER}/SK_{name}")
    # ONE MODEL FOR EVERY DISTANCE: at 8 m a thinned one would be drawn, and thinning takes the two small balls of the eyes away first.
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    meshes.regenerate_lod(body, 1, False, False)
    if meshes.get_lod_count(body) != 1:
        fx.stop(f"{name} still has {meshes.get_lod_count(body)} models for distance")
    unreal.log(f"DEATH BODY| {name}: {meshes.get_num_verts(body, 0)} corners, one model for every distance.")
    slots = list(body.get_editor_property("materials"))
    if len(slots) != 1:
        fx.stop(f"{name} has {len(slots)} materials, not one")
    slots[0].set_editor_property("material_interface", signs.found(f"{FOLDER}/MI_Death_{name}") if only_the_mesh else dressed(name, pictures, (abs(left[0]), left[1], left[2])))
    body.set_editor_property("materials", slots)
    editor = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    stands = unreal.AnimPoseExtensions.get_reference_pose(skeleton)
    for socket, says in places.items():
        bone = unreal.AnimPoseExtensions.get_ref_bone_pose(stands, says["bone"], unreal.AnimPoseSpaces.WORLD)
        at, q = bone.translation, bone.rotation
        seen = old.against((at.x, at.y, at.z), (q.x, q.y, q.z, q.w), says["at"])
        if own_movements.size(seen) > 60.0:
            fx.stop(f"{name}: {socket} lies {own_movements.size(seen):.0f} cm from its bone")
        # A SOCKET OF THE FORMER BODY stands where that one's eyes were.
        there = body.find_socket(socket)
        if there:
            there.set_editor_property("relative_location", unreal.Vector(*seen))
        else:
            editor.add_socket(body, socket, says["bone"], unreal.Transform(location=unreal.Vector(*seen)))
        now = body.find_socket(socket)
        if not now or (now.get_editor_property("relative_location") - unreal.Vector(*seen)).length() > 0.01:
            fx.stop(f"{name}: {socket} was not set")
    fx.save(body)
    unreal.log(f"DEATH BODY| DONE: {name} wears MI_Death_{name}, {len(places)} places on its bones.")


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing a servant's body in raised {type(error).__name__}: {error}")
        sys.exit(1)
