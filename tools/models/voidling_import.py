"""Brings the Voidling's own bodies and movements into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by the environment variable `CATACLYSM_MODEL_FOLDER`, which `voidling_game.py bake` and
`voidling_export.py fbx` and `clips` filled, and writes everything into `/Game/Creatures/Voidling`. NOTHING OF IT COMES FROM AN
ART PACK: the bodies, their skeleton and every movement are made by the scripts beside this one.

WHAT IT MAKES: the three pictures; two materials, the second for one that has let go of the player and falls apart; the bodies
with two simpler levels for the distance, on one skeleton with one set of physics parts; and the movements in `Clips`.

`CATACLYSM_MODEL_MOVEMENTS`, names with spaces between, brings in those movements alone, for the skeleton that is there.
Move their old files away before the editor starts: over a movement that exists, Unreal 5.9 uses its other importer and none of the
settings below (measured on 2026-12-24).
"""

import json
import os
import pathlib

import unreal

FOLDER = os.environ["CATACLYSM_MODEL_FOLDER"].replace("\\", "/")
SEEDS = [int(n) for n in os.environ.get("CATACLYSM_MODEL_SEEDS", "1 2 3 4 5 6 7 8").split()]
HERE = "/Game/Creatures/Voidling"
#: Later than any game lasts, in seconds: the moment of a death that has not happened.
NEVER = 1000000.0

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary


def say(text):
    unreal.log(f"VOIDLING IMPORT: {text}")


def editor_tool(kind):
    """An editor subsystem. A script run of Unreal 5.9 has no instance of the two for meshes, whose module is loaded too late: the class's own
    object answers instead, and the functions used here need no instance (found by void-looks on 2026-12-23)."""
    return unreal.get_editor_subsystem(kind) or unreal.get_default_object(kind)


def bring(source, name, options=None, factory=None, folder=None):
    """Into `folder`, or into `HERE` AS IT IS WHEN THIS IS CALLED: a script for another creature sets that to its own."""
    folder = folder or HERE
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = source, folder, name
    task.automated = task.replace_existing = task.save = True
    if options:
        task.options = options
    if factory:
        task.factory = factory
    tools.import_asset_tasks([task])
    made = unreal.load_asset(f"{folder}/{name}")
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


def material(made, title="Voidling", moves=5.0, tones=True, dries=False, bones=False, glows=6.0, instances=False,
             pale=None, light=(0.36, 0.09, 1.0), shows=0.0):
    """With `dries` it is the skin of one that let go of the player: from the moment `DriedAt` it turns grey and falls apart.
    With `moves` 0 nothing sways: corners without a colour are white for Unreal, and the whole body would wave.
    `pale` is a grey picture and a strength: where it is white the skin gives back that share of its own colour as light, so that this part
    is still seen in a wall's shadow. It ends with the creature's life. `light` is the colour of what glows, the Void's violet.
    `shows` is the same for the whole picture, less where its own shade lies: teeth are seen in a mouth no light reaches, and black skin stays black."""
    path = f"{HERE}/M_{title}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    m = tools.create_asset(f"M_{title}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", bones or title.startswith("Voidling"))
    if instances:
        m.set_editor_property("used_with_instanced_static_meshes", True)
    if dries:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)

    def node(kind, **settings):
        one = edit.create_material_expression(m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(a, pin, b, into):
        if not edit.connect_material_expressions(a, pin, b, into):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{into}'")

    def out(a, pin, what):
        if not edit.connect_material_property(a, pin, what):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {what}")

    def two(kind, a, b, a_pin="", b_pin=""):
        one = node(kind)
        link(a, a_pin, one, "A")
        link(b, b_pin, one, "B")
        return one

    def number(value):
        return node("Constant", r=value)

    def picture(name, kind):
        return node("TextureSample", texture=made[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    clock = node("Time")

    def since(name, seconds, after=0.0):
        """0 before the moment `name`, and 1 from `seconds` after it on."""
        gone = two("Subtract", clock, node("ScalarParameter", parameter_name=name, default_value=NEVER))
        share = node("Saturate")
        link(two("Divide", two("Subtract", gone, number(after)), number(seconds)), "", share, "")
        return share

    def less(one):
        rest_ = node("OneMinus")
        link(one, "", rest_, "")
        return rest_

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
    rough, rough_pin = rest, "R"
    if dries:
        grey = since("DriedAt", 0.45)
        dry = node("LinearInterpolate")
        link(skin, "", dry, "A")
        link(two("Multiply", node("Constant3Vector", constant=unreal.LinearColor(0.0115, 0.0104, 0.0098, 1.0)), shade), "", dry, "B")
        link(grey, "", dry, "Alpha")
        skin = dry
        dull = node("LinearInterpolate", const_b=0.97)
        link(rest, "R", dull, "A")
        link(grey, "", dull, "Alpha")
        rough, rough_pin = dull, ""
        # IT FALLS APART IN LUMPS once it lies still, so the lumps are looked for where they are on the body.
        inside = node("TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                      transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        link(node("WorldPosition"), "", inside, "")
        lumps = node("Noise", scale=0.16, levels=3, output_min=0.0, output_max=1.0)
        # NO NAME MEANS THE FIRST INPUT, the position. The engine names it after the kind of position it takes.
        link(inside, "", lumps, "")
        left = two("Subtract", two("Add", lumps, number(0.5)), two("Multiply", since("DriedAt", 1.0, 0.75), number(1.2)))
        out(left, "", into.MP_OPACITY_MASK)
    out(skin, "", into.MP_BASE_COLOR)
    out(normal, "RGB", into.MP_NORMAL)
    out(rough, rough_pin, into.MP_ROUGHNESS)
    out(rest, "G", into.MP_AMBIENT_OCCLUSION)
    hue = node("Constant3Vector", constant=unreal.LinearColor(*light, 1.0))
    glow = node("ScalarParameter", parameter_name="Glow", default_value=glows)
    # THE LIGHT GOES OUT when it dies, and when it dries.
    glow = two("Multiply", glow, less(since("DriedAt" if dries else "DiedAt", 0.3 if dries else 0.7)))
    light = two("Multiply", two("Multiply", hue, glow), rest, "", "B")
    if pale:
        where = node("TextureSample", texture=pale[0], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        shine = two("Multiply", node("ScalarParameter", parameter_name="Pale", default_value=pale[1]), less(since("DiedAt", 0.7)))
        light = two("Add", light, two("Multiply", two("Multiply", skin, where, "", "R"), shine))
    if shows:
        shine = two("Multiply", node("ScalarParameter", parameter_name="Shows", default_value=shows), less(since("DiedAt", 0.7)))
        light = two("Add", light, two("Multiply", two("Multiply", skin, rest, "", "G"), shine))
    out(light, "", into.MP_EMISSIVE_COLOR)

    # THE TENTACLES SWAY WITHOUT BONES: the red of a corner's colour says how far it may go, the green when it begins.
    if moves:
        corner = node("VertexColor")
        sway = node("ScalarParameter", parameter_name="Sway", default_value=moves)
        if title.startswith("Voidling"):
            sway = two("Multiply", sway, less(since("DriedAt" if dries else "DiedAt", 0.3 if dries else 1.6)))

        def wave(speed, share):
            begins = two("Multiply", corner, number(share), "G")
            turn = node("Sine", period=1.0)
            link(two("Add", two("Multiply", clock, number(speed)), begins), "", turn, "")
            return turn

        flat = two("AppendVector", wave(0.55, 1.0), wave(0.41, 3.0))
        whole = two("AppendVector", flat, wave(0.73, 2.0))
        out(two("Multiply", two("Multiply", whole, sway), corner, "", "R"), "", into.MP_WORLD_POSITION_OFFSET)
    edit.recompile_material(m)
    assets.save_loaded_asset(m)
    return m


def body(seed, wears, skeleton, parts, source="voidling_{}", title="SK_Voidling_{}", second=None):
    """One body. The first makes the skeleton and the physics parts, and the others are given them. `wears` is its one material, or
    one for each of its places by the place's name. `second` is a file with a simpler body made by hand, for the second distance."""
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = False
    ui.create_physics_asset = parts is None
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_SKELETAL_MESH, skeleton
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = bring(f"{FOLDER}/{source.format(seed)}.fbx", title.format(seed), ui, unreal.FbxFactory())
    meshes = editor_tool(unreal.SkeletalMeshEditorSubsystem)
    if second and meshes.import_lod(made, 1, f"{FOLDER}/{second}") != 1:
        # GO ON: the engine makes a second level of its own then, and the log says so.
        say(f"{second} WAS NOT brought in as the second level")
    # A LIST OF OUR OWN: what a loop over the engine's own array hands out are copies, and writing into them sets nothing. The Pallbearer
    # stood in the game without any material for it (found in the first engine run, 2026-12-30).
    slots = list(made.get_editor_property("materials"))
    if not isinstance(wears, dict):
        # THE SECOND LEVEL MAY BRING A PLACE OF ITS OWN, which wears the same.
        slots = slots if second else slots[:1]
    elif {str(slot.get_editor_property("material_slot_name")) for slot in slots} != set(wears):
        raise RuntimeError(f"its places are {[str(slot.get_editor_property('material_slot_name')) for slot in slots]} and not {list(wears)}")
    for slot in slots:
        slot.set_editor_property("material_interface",
                                 wears[str(slot.get_editor_property("material_slot_name"))] if isinstance(wears, dict) else wears)
    made.set_editor_property("materials", slots)
    if parts:
        made.set_editor_property("physics_asset", parts)
    # WHAT WAS BROUGHT IN STAYS: only the levels that are not there are made.
    meshes.regenerate_lod(made, 3, False, False)
    assets.save_loaded_asset(made)
    # READ BACK, because nothing of the above says so when it sets nothing.
    for slot in made.get_editor_property("materials"):
        place, has = str(slot.get_editor_property("material_slot_name")), slot.get_editor_property("material_interface")
        wanted = wears[place] if isinstance(wears, dict) else wears
        if not has or has.get_path_name() != wanted.get_path_name():
            raise RuntimeError(f"its place {place} wears {has.get_path_name() if has else 'nothing'} and not {wanted.get_path_name()}")
    if skeleton and made.skeleton != skeleton:
        raise RuntimeError("the body is on another skeleton")
    return made, [meshes.get_num_verts(made, level) for level in range(meshes.get_lod_count(made))]


def movement(name, rate, seconds, skeleton, who="Voidling"):
    ui = unreal.FbxImportUI()
    ui.import_mesh = ui.import_materials = ui.import_textures = ui.create_physics_asset = False
    ui.import_as_skeletal = ui.import_animations = True
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_ANIMATION, skeleton
    data = ui.anim_sequence_import_data
    data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    data.set_editor_property("use_default_sample_rate", False)
    data.set_editor_property("custom_sample_rate", rate)
    data.set_editor_property("remove_redundant_keys", False)
    made = bring(f"{FOLDER}/{who}_{name}.fbx", name, ui, unreal.FbxFactory(), HERE + "/Clips")
    long = made.get_play_length()
    if abs(long - seconds) > 0.51 / rate:
        raise RuntimeError(f"{name} is {long} seconds long and not {seconds}")
    return long


def some_movements(names):
    """These movements again and nothing else: the bodies, their skeleton and the pictures stay as they are."""
    skeleton = assets.load_asset(f"{HERE}/SK_Voidling_{SEEDS[0]}").skeleton
    clips = json.loads(pathlib.Path(FOLDER, "clips.json").read_text())
    if there := [name for name in names if assets.does_asset_exist(f"{HERE}/Clips/{name}")]:
        raise RuntimeError(f"move the old files of {there} away first: Unreal would bring them in with its other importer")
    for name in names:
        say(f"movement {name}: {movement(name, clips[name]['rate'], clips[name]['seconds'], skeleton):.3f} seconds")
    say("done")


def main():
    if names := os.environ.get("CATACLYSM_MODEL_MOVEMENTS", "").split():
        return some_movements(names)
    made = pictures()
    wears = material(made)
    material(made, "Voidling_Dries", dries=True)
    skeleton = parts = None
    for seed in SEEDS:
        one, corners = body(seed, wears, skeleton, parts)
        if not skeleton:
            skeleton, parts = one.skeleton, one.get_editor_property("physics_asset")
        say(f"body {seed}: corners at each distance {corners}")
    for name, clip in json.loads(pathlib.Path(FOLDER, "clips.json").read_text()).items():
        say(f"movement {name}: {movement(name, clip['rate'], clip['seconds'], skeleton):.3f} seconds")
    finish(skeleton, parts)


def finish(skeleton, parts):
    # THE SKELETON AND THE PHYSICS PARTS come out of the first body's import and are not saved with it. A body without its
    # skeleton on the disk is loaded without a word and never moves.
    for one in (skeleton, parts):
        if not assets.save_loaded_asset(one, only_if_is_dirty=False):
            raise RuntimeError(f"{one.get_name()} was not saved")
    content = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    for path in assets.list_assets(HERE, recursive=True):
        if not (content / path.split(".")[0].removeprefix("/Game/")).with_suffix(".uasset").is_file():
            raise RuntimeError(f"{path} is not on the disk")
    say("done")


if __name__ == "__main__":
    main()
