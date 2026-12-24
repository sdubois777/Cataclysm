"""What every import of our own creatures needs: the material out of its text, a body, a movement. Used by `imp_import.py` and `sentinel_import.py`, inside the Unreal editor.

The folder comes from `CATACLYSM_MODEL_FOLDER`, as in `voidling_import.py`, whose helpers are used here.
"""

import json
import pathlib

import imp_skin
import unreal
import voidling_import as shared

THREE, ONE = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
INTO = {"return": "MP_BASE_COLOR", "Normal": "MP_NORMAL", "Rough": "MP_ROUGHNESS", "Shade": "MP_AMBIENT_OCCLUSION", "Metal": "MP_METALLIC", "Light": "MP_EMISSIVE_COLOR"}


#: The track of a clip that holds the moment of its blow.
STRIKES = "SwingConnects"


def fresh(name, kind, factory):
    path = f"{shared.HERE}/{name}"
    if shared.assets.does_asset_exist(path):
        shared.assets.delete_asset(path)
    return shared.tools.create_asset(name, shared.HERE, kind, factory)


class Graph:
    """A material whose surface is one text; around it only pictures, numbers and what the corners know."""

    def __init__(self, name):
        self.name, self.made, self.inputs = name, fresh(name, unreal.Material, unreal.MaterialFactoryNew()), {}
        self.made.set_editor_property("used_with_skeletal_mesh", True)

    def node(self, kind, **settings):
        one = shared.edit.create_material_expression(self.made, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(self, a, pin, b, name):
        if not shared.edit.connect_material_expressions(a, pin, b, name):
            raise RuntimeError(f"{self.name}: no link from {a.get_name()} '{pin}' to {b.get_name()} '{name}'")

    def number(self, name, value):
        self.inputs[name] = self.node("ScalarParameter", parameter_name=name, default_value=value), ""

    def burns(self, seconds):
        """`Burn` as the text reads it: the number of that name, and from the second `FallsAt` on it goes to 0 within `BurnsOutIn`."""
        clock, pins = self.node("Custom", code=imp_skin.CLOCK, output_type=ONE, description="BurnsByTheClock"), []
        feeds = {name: self.node("ScalarParameter", parameter_name=name, default_value=value) for name, value in ((imp_skin.BURN, 1.0), (imp_skin.FALLS_AT, imp_skin.NEVER), (imp_skin.BURNS_OUT_IN, seconds))}
        feeds["Now"] = self.node("Time")
        for name in feeds:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        clock.set_editor_property("inputs", pins)
        for name, one in feeds.items():
            self.link(one, "", clock, name)
        self.inputs[imp_skin.BURN] = clock, ""

    def corner(self, name):
        """The corner's colour with its alpha."""
        known, whole = self.node("VertexColor"), self.node("AppendVector")
        self.link(known, "", whole, "A")
        self.link(known, "A", whole, "B")
        self.inputs[name] = whole, ""

    def places(self, below=0.0, which=0):
        place = self.node("TextureCoordinate", coordinate_index=which)
        if not below:
            return place
        lower = self.node("Add")
        self.link(place, "", lower, "A")
        self.link(self.node("Constant2Vector", r=0.0, g=below), "", lower, "B")
        return lower

    def picture(self, name, texture, kind, place=None):
        one = self.node("TextureSample", texture=texture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
        if place:
            self.link(place, "", one, "UVs")
        self.inputs[name] = one, "RGB"

    def finish(self, code, answers):
        skin = self.node("Custom", code=code, output_type=THREE, description=self.name)
        pins, more = [], []
        for name in self.inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        for name, many in answers.items():
            answer = unreal.CustomOutput()
            answer.set_editor_property("output_name", name)
            answer.set_editor_property("output_type", THREE if many == 3 else ONE)
            more.append(answer)
        skin.set_editor_property("inputs", pins)
        skin.set_editor_property("additional_outputs", more)
        for name, (a, pin) in self.inputs.items():
            self.link(a, pin, skin, name)
        for pin in ("return", *answers):
            if not shared.edit.connect_material_property(skin, pin, getattr(unreal.MaterialProperty, INTO[pin])):
                raise RuntimeError(f"{self.name}: no link from '{pin}' to {INTO[pin]}")
        shared.edit.recompile_material(self.made)
        shared.assets.save_loaded_asset(self.made)
        return self.made


def body(file, name, wears, skeleton=None, physics=None):
    """`wears`: the name of each place for a material in the file, and the material. Without a skeleton the file makes one, and its physics parts too."""
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = False
    ui.create_physics_asset, ui.automated_import_should_detect_type = skeleton is None, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    if skeleton:
        ui.skeleton = skeleton
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = shared.bring(f"{shared.FOLDER}/{file}.fbx", name, ui, unreal.FbxFactory())
    if skeleton and made.skeleton != skeleton:
        raise RuntimeError(f"{name} is on another skeleton")
    slots, left = list(made.get_editor_property("materials")), set(wears)
    for slot in slots:
        called = str(slot.get_editor_property("imported_material_slot_name"))
        slot.set_editor_property("material_interface", wears[called])
        left.discard(called)
    if left:
        raise RuntimeError(f"{name} has no place for {sorted(left)}")
    made.set_editor_property("materials", slots)
    if physics:
        made.set_editor_property("physics_asset", physics)
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    settings.set_editor_property("recompute_normals", False)
    meshes.set_lod_build_settings(made, 0, settings)
    meshes.regenerate_lod(made, 3, False, False)
    shared.assets.save_loaded_asset(made)
    shared.say(f"{name}: corners at each distance {[meshes.get_num_verts(made, k) for k in range(meshes.get_lod_count(made))]}, {made.get_bounds()}")
    return made


def written(thing):
    """Onto the disk in any case. A plain save writes nothing for an asset that does not count as changed."""
    if not shared.assets.save_loaded_asset(thing, only_if_is_dirty=False):
        raise RuntimeError(f"{thing.get_name()} was not saved")


def own_names(made, creature):
    """The skeleton and the physics parts come out of a body's import with a name of the import's own.

    THE BODY IS WRITTEN AGAIN AFTER IT: on the disk it otherwise names a skeleton that no longer exists, and in the game it does not move.
    """
    skeleton, physics = made.skeleton, made.get_editor_property("physics_asset")
    for thing, name in ((skeleton, f"SKEL_{creature}"), (physics, f"PA_{creature}")):
        if thing.get_name() != name:
            shared.assets.rename_loaded_asset(thing, f"{shared.HERE}/{name}")
        written(thing)
    written(made)
    return skeleton, physics


def movement(name, rate, seconds, skeleton, strikes=None):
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
    clip = shared.bring(f"{shared.FOLDER}/{name}.fbx", name, ui, unreal.FbxFactory())
    long = clip.get_play_length()
    if abs(long - seconds) > 0.51 / rate:
        raise RuntimeError(f"{name} is {long} seconds long and not {seconds}")
    if strikes is not None:  # the moment of the blow, which the player's own read out of the clip
        library = unreal.AnimationLibrary
        library.add_animation_notify_track(clip, STRIKES, unreal.LinearColor(1.0, 0.4, 0.1, 1.0))
        library.remove_animation_notify_events_by_track(clip, STRIKES)
        library.add_animation_notify_event(clip, STRIKES, strikes, unreal.CataclysmSwingConnectsNotify)
        written(clip)
    shared.say(f"movement {name}: {long:.3f} seconds" + ("" if strikes is None else f", strikes at {strikes}"))


def movements(listed, skeleton, physics, strikes=None):
    """Every movement of the list, into `Clips`. Then the skeleton and the physics parts are saved: a body without its skeleton on the disk never moves."""
    here, shared.HERE = shared.HERE, f"{shared.HERE}/Clips"
    for name, clip in json.loads(pathlib.Path(shared.FOLDER, listed).read_text(encoding="utf-8")).items():
        movement(name, clip["rate"], clip["seconds"], skeleton, (strikes or {}).get(name))
    shared.HERE = here
    for one in (skeleton, physics):
        written(one)
