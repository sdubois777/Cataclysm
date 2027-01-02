"""Brings the Void Nexus's own body, shape B, into the game's files. Run inside the Unreal editor:

    CATACLYSM_MODEL_FOLDER=<folder> python tools/run_editor_python.py --allow-rendering tools/models/void_nexus_import.py

The folder is what `tools/models/void_nexus/nexus_light.py` and `nexus_export.py` wrote (outside git). NOTHING OF IT COMES FROM AN ART PACK.
WHAT IT MAKES in `/Game/Creatures/VoidNexus`: six pictures, three for each of its two sets; a material for each set, `M_VoidNexus_skin` and
`M_VoidNexus_mouth`, both for a body with bones; `SK_VoidNexus` with its three own levels, its skeleton and its physics parts; and its seventeen
movements in `Clips`, each as long as `VoidNexus_clips.json` says. `ACataclysmVoidNexusCharacter` wears it from then on, and the bought golem where
these files are not.

TWO SETS OF PICTURES, because the player looks at its mouth, its teeth, its eyes and the hand, the face and the skull in it from 6 to 12 m for the
whole fight: those have a set to themselves, and the skin of the 7 m body the other.

Move the old folder away before the editor starts: over a file that exists, Unreal 5.9 uses its other importer and none of the settings here. It
shares what it can with `voidling_import.py`, and brings its levels in as `abomination_import.py` does.
"""
import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

NAME = "VoidNexus"
shared.HERE = f"/Game/Creatures/{NAME}"
#: Its two sets. A place of the body is called `nexus_<set>`, and so are the set's three pictures.
SETS = ("skin", "mouth")
#: How much of the screen's width it fills where each level begins. The fight's camera, 12 m off, shows the first: it is 7 m high.
SCREEN_SIZES = (1.0, 0.3, 0.12)
#: Its simpler levels, as files of their own.
LEVELS = ("_Second", "_Third")
#: As many movements as `FCataclysmVoidNexusMoves::All` names.
MOVEMENTS = 17
#: How strongly each set mirrors the light (Unreal's Specular, 0.5 where nothing is said). The approved skin is nearly black and is seen by its
#: sheen alone, which is 0.27 there and broken by a grain finer than a picture of 2048 holds: with 0.5 it came out three times as light.
#: The other set holds teeth and eyes, which live from their colour and their own light, and the eaten face, which is skin.
SHINES = {"skin": 0.15, "mouth": 0.25}
#: How much of its own colour each set gives back as light. In its room the light comes from behind it: in its first run in the game, 2027-01-02,
#: the teeth were 9 of 255 on the picture and the floor 40. Of the set with the mouth only teeth, claws and the eyes' white are light enough to show.
SHOWS = {"skin": 0.0, "mouth": 1.2}
#: How strongly each set's wet film mirrors a light on the camera's side. THE LIGHT IS IN THE SURFACE AND NOWHERE ELSE: the room's own light comes from
#: behind it, and a lamp of its own that fell on nothing but its body was never drawn by the engine (stills of 2027-01-02, 400 and 2500 candelas: the
#: same picture). The approved skin is black and is seen by its wet highlights alone.
WET = {"skin": 1.0, "mouth": 0.0}
#: The film's words for the graphics card. Small sharp highlights from the left above the camera and weaker ones from the right, a broad sheen under them
#: that gives the body its form, and a faint edge. The game's camera never turns, so both directions are the world's.
FILM = """
float3 n = normalize(Normal), v = normalize(View);
float3 onTheLeft = normalize(float3(-0.78, -0.36, 0.52)), onTheRight = normalize(float3(-0.30, 0.86, 0.41));
float2 falls = saturate(float2(dot(n, onTheLeft), dot(n, onTheRight)));
float2 back = saturate(float2(dot(n, normalize(onTheLeft + v)), dot(n, normalize(onTheRight + v))));
float2 drops = 0.012 / (1.0 - back * back * 0.988);
float2 sheen = 0.12 / (1.0 - back * back * 0.88);
float2 both = falls * (drops * drops * 0.30 + sheen * sheen * 0.022);
float edge = pow(1.0 - saturate(dot(n, v)), 4.0) * saturate(0.5 + 0.5 * dot(n, onTheLeft)) * 0.012;
return (both.x + 0.4 * both.y + edge) * Shade * Strength;
"""
#: A cold light, a little violet.
FILM_HUE = (0.84, 0.80, 1.0)


def shining(made, level):
    """The material `made` with its Specular at `level`."""
    edit = unreal.MaterialEditingLibrary
    one = edit.create_material_expression(made, unreal.MaterialExpressionConstant, -600, 400)
    one.set_editor_property("r", level)
    if not edit.connect_material_property(one, "", unreal.MaterialProperty.MP_SPECULAR):
        raise RuntimeError(f"no link from the number {level} to the Specular of {made.get_name()}")
    edit.recompile_material(made)
    shared.assets.save_loaded_asset(made)
    return made


def wet(made, pictures, strength):
    """The material `made` with its wet film, `strength` times as strong as `FILM` says. `pictures` is its set of three. At 0 it stays as it is."""
    if not strength:
        return made
    edit, kinds, into = unreal.MaterialEditingLibrary, unreal, unreal.MaterialProperty.MP_EMISSIVE_COLOR

    def node(kind, **settings):
        one = edit.create_material_expression(made, getattr(kinds, f"MaterialExpression{kind}"), -900, 700)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(source, pin, target, name):
        if not edit.connect_material_expressions(source, pin, target, name):
            raise RuntimeError(f"no link from {source.get_name()} '{pin}' to {target.get_name()} '{name}'")

    asked = {"Normal": (node("PixelNormalWS"), ""), "View": (node("CameraVectorWS"), ""),
             "Shade": (node("TextureSample", texture=pictures["rough_shade_glow"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), "G"),
             "Strength": (node("ScalarParameter", parameter_name="Wet", default_value=strength), "")}
    inputs = []
    for name in asked:
        one = unreal.CustomInput()
        one.set_editor_property("input_name", name)
        inputs.append(one)
    film = node("Custom", inputs=inputs, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, code=FILM)
    for name, (source, pin) in asked.items():
        link(source, pin, film, name)
    light = node("Multiply")
    link(node("Constant3Vector", constant=unreal.LinearColor(*FILM_HUE, 1.0)), "", light, "A")
    link(film, "", light, "B")
    both, before = node("Add"), edit.get_material_property_input_node(made, into)
    link(before, edit.get_material_property_input_node_output_name(made, into), both, "A")
    link(light, "", both, "B")
    if not edit.connect_material_property(both, "", into):
        raise RuntimeError(f"no link from the wet film to the light of {made.get_name()}")
    edit.recompile_material(made)
    shared.assets.save_loaded_asset(made)
    return made


def levels(made):
    """Its own second and third level over what the engine made, with the normals they were given."""
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    for level, file in enumerate(LEVELS, start=1):
        if meshes.import_lod(made, level, f"{shared.FOLDER}/{NAME}{file}.fbx") != level:
            raise RuntimeError(f"level {level} was not imported from {NAME}{file}.fbx")
    for level in range(3):
        settings = meshes.get_lod_build_settings(made, level)
        settings.set_editor_property("recompute_normals", False)
        meshes.set_lod_build_settings(made, level, settings)
    if meshes.get_lod_count(made) != 3 or not unreal.CataclysmBodyAuthoring.set_screen_sizes(made, list(SCREEN_SIZES)):
        raise RuntimeError(f"it has {meshes.get_lod_count(made)} levels, or their screen sizes were not set")
    places = {str(slot.get_editor_property("material_slot_name")) for slot in made.get_editor_property("materials")}
    if places != {f"nexus_{name}" for name in SETS}:
        raise RuntimeError(f"a level brought a place of its own: {sorted(places)}")
    return [meshes.get_num_verts(made, level) for level in range(3)]


def main():
    if shared.assets.does_asset_exist(f"{shared.HERE}/SK_{NAME}"):
        raise RuntimeError(f"move the old folder {shared.HERE} away first: Unreal would bring the files in with its other importer")
    clips = json.loads(pathlib.Path(shared.FOLDER, f"{NAME}_clips.json").read_text())
    if len(clips) != MOVEMENTS:
        raise RuntimeError(f"{len(clips)} movements were made and not {MOVEMENTS}: {sorted(clips)}")
    # NOTHING SWAYS AND NOTHING IS TINTED: its corners carry no colour. What glows is the blue of each set's third picture, in the Void's violet.
    wears = {}
    for name in SETS:
        pictures = shared.pictures(f"nexus_{name}", f"{NAME}_{name}")
        skin = shared.material(pictures, f"{NAME}_{name}", moves=0.0, tones=False, bones=True, shows=SHOWS[name])
        wears[f"nexus_{name}"] = wet(shining(skin, SHINES[name]), pictures, WET[name])
    made, _ = shared.body(NAME, wears, None, None, "{}", "SK_{}")
    corners = levels(made)
    skeleton, parts = made.skeleton, made.get_editor_property("physics_asset")
    shared.say(f"{NAME}: corners at each distance {corners}, places {sorted(wears)}")
    for name, clip in clips.items():
        shared.say(f"movement {name}: {shared.movement(name, clip['rate'], clip['seconds'], skeleton, NAME):.3f} seconds")
    shared.finish(skeleton, parts)
    # THE BODY AGAIN, LAST: its levels are in it, and the movements' import touches the skeleton. A body saved before its skeleton lies on the disk is
    # loaded without one and never moves.
    if not shared.assets.save_loaded_asset(made, only_if_is_dirty=False):
        raise RuntimeError("the body was not saved")
    shared.say(f"{NAME}: 3 levels, 2 sets of pictures, {len(clips)} movements. done")


if __name__ == "__main__":
    main()
