"""Brings the Voidling's own bodies into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by the environment variable `CATACLYSM_MODEL_FOLDER`, which `voidling_game.py` and
`voidling_export.py` filled, and writes everything into `/Game/ParagonMade/Voidling`. THAT FOLDER IS NOT IN GIT AND MUST NOT
BE: the bodies hang on the pack's skeleton and the clips are the pack's, with one bone turned.

WHAT IT MAKES: the three pictures; one material; the bodies, on the skeleton of today's body, with that body's physics
parts and two simpler levels for the distance; and a copy of each of today's clips in which the head is tipped, so that the
mouth, whose upper lip hangs on the head and whose lower lip on the neck, is nearly shut while the creature stands or runs,
opens as it strikes, and falls open as it dies.
"""

import math
import os

import unreal

FOLDER = os.environ["CATACLYSM_MODEL_FOLDER"].replace("\\", "/")
SEEDS = [int(n) for n in os.environ.get("CATACLYSM_MODEL_SEEDS", "1 2 3 4 5 6 7 8").split()]
PACK = "/Game/ParagonMinions/Characters/Minions/"
TODAY = PACK + "Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk"
SKELETON = PACK + "Down_Minions/Meshes/Minion_Lane_Core_Skeleton"
CLIPS = PACK + "Down_Minions/Animations/Melee/"
HERE = "/Game/ParagonMade/Voidling"
#: How far the head is tipped, in degrees: below nought the mouth shuts, above it opens.
SHUT, STANDING, OPEN = -24.0, -10.0, 26.0
#: When each swing strikes, as a share of its 0.8 seconds (`CataclysmImpCharacter.h`). The mouth is widest just before it.
STRIKES = {"Attack_A_SetA": 0.30, "Attack_B_SetA": 0.345, "Attack_C_SetA": 0.345, "Attack_D_SetA": 0.35, "Attack_E_SetA": 0.385}

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary


def say(text):
    unreal.log(f"VOIDLING IMPORT: {text}")


def editor_tool(kind):
    """An editor subsystem. A script run of Unreal 5.9 has no instance of the two for meshes, whose module is loaded too late: the class's own
    object answers instead, and the functions used here need no instance (found by void-looks on 2026-12-23)."""
    return unreal.get_editor_subsystem(kind) or unreal.get_default_object(kind)


def bring(source, name, options=None, factory=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = source, HERE, name
    task.automated = task.replace_existing = task.save = True
    if options:
        task.options = options
    if factory:
        task.factory = factory
    tools.import_asset_tasks([task])
    made = unreal.load_asset(f"{HERE}/{name}")
    if not made:
        raise RuntimeError(f"{source} was not imported")
    return made


def pictures(thing="voidling", title="Voidling", third="rough_shade_glow"):
    out = {}
    for name in ("colour", "normal", third):
        made = bring(f"{FOLDER}/{thing}_{name}.png", f"T_{title}_{name}")
        made.set_editor_property("srgb", name == "colour")
        kind = {"normal": unreal.TextureCompressionSettings.TC_NORMALMAP, third: unreal.TextureCompressionSettings.TC_MASKS}
        made.set_editor_property("compression_settings", kind.get(name, unreal.TextureCompressionSettings.TC_DEFAULT))
        assets.save_loaded_asset(made)
        out[name] = made
    return out


def material(made, title="Voidling", moves=5.0, tones=True):
    path = f"{HERE}/M_{title}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    m = tools.create_asset(f"M_{title}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", title == "Voidling")

    def node(kind, **settings):
        one = edit.create_material_expression(m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(a, pin, b, into):
        if not edit.connect_material_expressions(a, pin, b, into):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{into}'")

    def two(kind, a, b, a_pin="", b_pin=""):
        one = node(kind)
        link(a, a_pin, one, "A")
        link(b, b_pin, one, "B")
        return one

    def number(value):
        return node("Constant", r=value)

    def picture(name, kind):
        return node("TextureSample", texture=made[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    colour, normal, rest = picture("colour", "COLOR"), picture("normal", "NORMAL"), picture("rough_shade_glow", "MASKS")
    into = unreal.MaterialProperty
    shade = node("LinearInterpolate", const_a=0.35, const_b=1.0)
    link(rest, "G", shade, "Alpha")
    skin = two("Multiply", colour, shade, "RGB")
    if tones:
        # EACH CREATURE ITS OWN TONE, from the blue of its corners' colour: from darker and colder to paler and warmer.
        tint = node("LinearInterpolate")
        link(node("Constant3Vector", constant=unreal.LinearColor(0.60, 0.56, 0.66, 1.0)), "", tint, "A")
        link(node("Constant3Vector", constant=unreal.LinearColor(1.40, 1.25, 1.10, 1.0)), "", tint, "B")
        link(node("VertexColor"), "B", tint, "Alpha")
        skin = two("Multiply", skin, tint)
    edit.connect_material_property(skin, "", into.MP_BASE_COLOR)
    edit.connect_material_property(normal, "RGB", into.MP_NORMAL)
    edit.connect_material_property(rest, "R", into.MP_ROUGHNESS)
    edit.connect_material_property(rest, "G", into.MP_AMBIENT_OCCLUSION)
    violet = node("Constant3Vector", constant=unreal.LinearColor(0.36, 0.09, 1.0, 1.0))
    glow = node("ScalarParameter", parameter_name="Glow", default_value=6.0)
    edit.connect_material_property(two("Multiply", two("Multiply", violet, glow), rest, "", "B"), "", into.MP_EMISSIVE_COLOR)

    # THE TENTACLES SWAY WITHOUT BONES: the red of a corner's colour says how far it may go, the green when it begins.
    corner, clock = node("VertexColor"), node("Time")
    sway = node("ScalarParameter", parameter_name="Sway", default_value=moves)

    def wave(speed, share):
        begins = two("Multiply", corner, number(share), "G")
        turn = node("Sine", period=1.0)
        link(two("Add", two("Multiply", clock, number(speed)), begins), "", turn, "")
        return turn

    flat = two("AppendVector", wave(0.55, 1.0), wave(0.41, 3.0))
    whole = two("AppendVector", flat, wave(0.73, 2.0))
    edit.connect_material_property(two("Multiply", two("Multiply", whole, sway), corner, "", "R"), "", into.MP_WORLD_POSITION_OFFSET)
    edit.recompile_material(m)
    assets.save_loaded_asset(m)
    return m


def body(seed, wears, skeleton, today):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = ui.create_physics_asset = False
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_SKELETAL_MESH, skeleton
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = bring(f"{FOLDER}/voidling_{seed}.fbx", f"SK_Voidling_{seed}", ui, unreal.FbxFactory())
    slot = made.get_editor_property("materials")[0]
    slot.set_editor_property("material_interface", wears)
    made.set_editor_property("materials", [slot])
    made.set_editor_property("physics_asset", today.get_editor_property("physics_asset"))
    meshes = editor_tool(unreal.SkeletalMeshEditorSubsystem)
    meshes.regenerate_lod(made, 3, False, False)
    assets.save_loaded_asset(made)
    if made.skeleton != skeleton:
        raise RuntimeError("the body is on another skeleton")
    return [meshes.get_num_verts(made, level) for level in range(meshes.get_lod_count(made))]


def ease(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def mouth(name, share):
    """How far the head is tipped at this share of the clip."""
    if name in STRIKES:
        strike = STRIKES[name]
        if share < strike:
            return SHUT + (OPEN - SHUT) * ease(share / (strike * 0.8))
        return OPEN + (SHUT - OPEN) * ease((share - strike) / 0.12)
    if name.startswith("Death"):
        return STANDING + (OPEN - STANDING) * ease(share * 1.6)
    if name.startswith("NonCombat_Jog"):
        return SHUT
    return STANDING + 5.0 * math.sin(2 * math.pi * share)


def clip(name):
    path = f"{HERE}/Clips/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    made = assets.duplicate_asset(CLIPS + name, path)
    count = unreal.AnimationLibrary.get_num_frames(made) + 1
    poses, how = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions()
    space = unreal.AnimPoseSpaces
    places, turns, sizes = [], [], []
    for k in range(count):
        pose = poses.get_anim_pose_at_frame(made, k, how)
        # THE CREATURE'S LEFT-RIGHT LINE AS THE HEAD SEES IT in the pose it was made in: tipping about it opens the mouth.
        rest = poses.get_ref_bone_pose(pose, "head", space.WORLD).rotation
        line = rest.inversed().rotate_vector(unreal.Vector(1, 0, 0))
        now = poses.get_bone_pose(pose, "head", space.LOCAL)
        half = math.radians(mouth(name, k / max(count - 1, 1))) / 2
        tip = unreal.Quat(line.x * math.sin(half), line.y * math.sin(half), line.z * math.sin(half), math.cos(half))
        places.append(now.translation)
        turns.append(now.rotation.multiply(tip) if hasattr(now.rotation, "multiply") else now.rotation * tip)
        sizes.append(now.scale3d)
    control = made.controller
    control.open_bracket(unreal.Text("the mouth"), False)
    done = control.set_bone_track_keys("head", places, turns, sizes, False)
    control.close_bracket(False)
    assets.save_loaded_asset(made)
    if not done:
        raise RuntimeError(f"the head of {name} was not turned")
    return count


def main():
    skeleton, today = unreal.load_asset(SKELETON), unreal.load_asset(TODAY)
    if not skeleton or not today:
        raise RuntimeError("the pack Paragon: Minions is not installed here")
    wears = material(pictures())
    meshes = editor_tool(unreal.SkeletalMeshEditorSubsystem)
    say(f"today's body: corners at each distance {[meshes.get_num_verts(today, n) for n in range(meshes.get_lod_count(today))]}")
    for seed in SEEDS:
        say(f"body {seed}: corners at each distance {body(seed, wears, skeleton, today)}")
    for name in ("NonCombat_Idle", "NonCombat_JogFwd_B", *STRIKES, *(f"Death_{x}" for x in "ABCDE")):
        say(f"clip {name}: {clip(name)} pictures")
    say("done")


if __name__ == "__main__":
    main()
