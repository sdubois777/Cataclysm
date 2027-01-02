"""Brings the body of Death's boss, the Cursed Abomination, into the game's files. Run inside the Unreal editor:

    CATACLYSM_MODEL_FOLDER=<folder> python tools/run_editor_python.py --allow-rendering tools/models/abomination_import.py

The folder is what `tools/models/abomination/light_export.py` wrote (outside git). NOTHING OF IT COMES FROM AN ART PACK.
WHAT IT MAKES in `/Game/Creatures/Abomination`: six pictures; a material for each of the three sets of pictures, all with the
scalars `Glow` and `FacesLit` that the fight sets; `SK_Abomination` with its three own levels, its skeleton and physics parts;
14 sockets; 26 movements in `Clips`; `SM_Abomination_Thrown` and `SM_Abomination_Bell`.
Move the old folder away before the editor starts: over a file that exists, Unreal 5.9 uses its other importer and none of
the settings below. It shares what it can with `voidling_import.py`; the levels are brought in as `generate_player_bodies.py`
does it, the sockets as `generate_death_body.py`.
"""
import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

NAME = "Abomination"
shared.HERE = HERE = f"/Game/Creatures/{NAME}"
SETS = ("dead_a", "dead_b", "head")
#: How much of the screen the body's sphere fills where a level begins. At the fight's camera of 12 m it fills about 0.45 (reckoned, not
#: measured), so the fight shows the first level and the second begins when the camera is farther off than any fight has it.
SCREEN_SIZES = (1.0, 0.3, 0.12)
SIX = 6.0                                    # the tint is stored divided by this (light_build.SIX)
BEHIND = 0.12                                # how bright a closed body is where it is seen from behind: a gap shows darkness
#: THE ENGINE DRAWS IT BRIGHTER THAN THE APPROVED PICTURE, so its base colour is lowered by this. Measured 2027-01-01 in the engine's first
#: still (stills/up_far.png) against C:/od1_shots/boss/k_f_game.png, as light (pixel / 255) ** 2.2 of the figure over the floor beside it:
#: mean 4.82 against 1.32 and brightest tenth 11.51 against 3.07, both 0.27; from the fight's own camera (fights/lair/sweep/0060.png and
#: fall/0070.png) the brightest tenth was 12.26 and 13.11, so 0.25 and 0.23. The three agree on a quarter. The darkest tenth was 0.85 and
#: 0.97 against 0.02, which no factor mends: that was the chest's lamp in the gaps (`CataclysmAbominationLight.h`). NOT YET SEEN IN THE
#: ENGINE with this number; measure again in each film with `bright.py` of the work folder.
DIM = 0.25
GREEN, PALE = (0.20, 1.0, 0.34), (0.55, 1.0, 0.66)
EYES_GLOW, FACE_GLOW = 4.0, 1.5              # at Glow 1 and for a lit face; weak on purpose, to be set by eye in the first film
SOCKETS = 14
assets, tools, edit, say = shared.assets, shared.tools, shared.edit, shared.say


def pictures(name):
    out = {}
    for kind in ("colour", "normal"):
        made = shared.bring(f"{shared.FOLDER}/{NAME.lower()}_{name}_{kind}.png", f"T_{NAME}_{name}_{kind}")
        made.set_editor_property("srgb", kind == "colour")
        made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if kind == "normal" else unreal.TextureCompressionSettings.TC_DEFAULT)
        assets.save_loaded_asset(made)
        out[kind] = made
    return out


class Graph:
    """A new material and the few ways to put nodes into it (as in `voidling_import.material`)."""

    def __init__(self, title, bones):
        if assets.does_asset_exist(f"{HERE}/{title}"):
            assets.delete_asset(f"{HERE}/{title}")
        self.m = tools.create_asset(title, HERE, unreal.Material, unreal.MaterialFactoryNew())
        self.m.set_editor_property("used_with_skeletal_mesh", bones)
        self.m.set_editor_property("two_sided", True)

    def node(self, kind, **settings):
        one = edit.create_material_expression(self.m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(self, a, pin, b, into):
        if not edit.connect_material_expressions(a, pin, b, into):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{into}'")

    def out(self, a, pin, what):
        if not edit.connect_material_property(a, pin, what):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {what}")

    def two(self, kind, a, b, a_pin="", b_pin="", **settings):
        one = self.node(kind, **settings)
        self.link(a, a_pin, one, "A")
        self.link(b, b_pin, one, "B")
        return one

    def one(self, kind, source, pin="", **settings):
        """NOT NAMED `a`: a ComponentMask has a setting of that name, and the first import stopped there (2027-01-01)."""
        made = self.node(kind, **settings)
        self.link(source, pin, made, "")
        return made

    def number(self, value):
        return self.node("Constant", r=value)

    def colour(self, value):
        return self.node("Constant3Vector", constant=unreal.LinearColor(*value, 1.0))

    def times(self, a, value, pin=""):
        return self.two("Multiply", a, self.number(value), pin)

    def done(self):
        edit.recompile_material(self.m)
        assets.save_loaded_asset(self.m)
        return self.m


def material(name, made, soften):
    """The skin of one set. The corner's colour tints it; seen from behind a closed body is dark, a sheet is not (third UV);
    `Glow` lights the eyes and the chest's hole (the corner colour's alpha), `FacesLit` that many faces (second UV)."""
    g = Graph(f"M_{NAME}_{name}", True)
    into = unreal.MaterialProperty
    colour = g.node("TextureSample", texture=made["colour"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    normal = g.node("TextureSample", texture=made["normal"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    corner = g.node("VertexColor")
    skin = g.times(g.two("Multiply", colour, corner), SIX)
    if soften:                                           # out / (1 + (brightness / .41) ** 4) ** .25: nothing near white
        bright = g.two("DotProduct", skin, g.colour((0.25, 0.60, 0.15)))
        over = g.one("Power", g.two("Add", g.one("Power", g.two("Divide", bright, g.number(0.41)), const_exponent=4.0), g.number(1.0)), const_exponent=0.25)
        skin = g.two("Divide", skin, over)
    front = g.one("Saturate", g.node("TwoSidedSign"))
    sheet = g.one("ComponentMask", g.node("TextureCoordinate", coordinate_index=2), r=True, g=False, b=False, a=False)
    seen = g.node("LinearInterpolate")
    g.link(g.number(BEHIND), "", seen, "A")
    g.link(g.number(1.0), "", seen, "B")
    g.link(g.two("Max", front, sheet), "", seen, "Alpha")
    g.out(g.times(g.two("Multiply", skin, seen), DIM), "", into.MP_BASE_COLOR)
    g.out(normal, "", into.MP_NORMAL)
    g.out(g.number(0.8), "", into.MP_ROUGHNESS)
    g.out(g.number(0.25), "", into.MP_SPECULAR)
    glow = g.node("ScalarParameter", parameter_name="Glow", default_value=1.0)
    eyes = g.two("Multiply", g.colour(GREEN), g.times(g.two("Multiply", corner, glow, "A"), EYES_GLOW))
    lit = g.node("TextureCoordinate", coordinate_index=1)
    order = g.times(g.one("ComponentMask", lit, r=True, g=False, b=False, a=False), 5.0)
    # UNREAL TURNS A UV'S V ROUND AS IT BRINGS IT IN (V = 1 - v), so the strength written as v comes back as 1 - G. Without this every
    # corner that is no lit face (0 in the file) had the strength 1, and the whole body shone as soon as FacesLit was above 0 (2027-01-01).
    # The order is a u and the sheet's mark (third UV) is a u: neither is turned. No other V of the body is read as a number.
    strength = g.one("OneMinus", g.one("ComponentMask", lit, r=False, g=True, b=False, a=False))
    faces = g.node("ScalarParameter", parameter_name="FacesLit", default_value=0.0)
    on = g.one("Saturate", g.times(g.two("Subtract", faces, order), 100.0))              # a face is lit when 5 u < FacesLit
    face = g.two("Multiply", g.colour(PALE), g.times(g.two("Multiply", strength, on), FACE_GLOW))
    g.out(g.two("Add", eyes, face), "", into.MP_EMISSIVE_COLOR)
    return g.done()


def bell_material():
    g = Graph(f"M_{NAME}_Bell", False)
    into = unreal.MaterialProperty
    g.out(g.node("VertexColor"), "", into.MP_BASE_COLOR)
    g.out(g.number(0.75), "", into.MP_ROUGHNESS)
    g.out(g.number(0.5), "", into.MP_METALLIC)
    return g.done()


def worn(place, wears):
    """The material of a place, by the set its name holds: a level may bring a place of its own (`abomination_head_2`)."""
    fits = [n for n in wears if f"{NAME.lower()}_{n}" in place.lower()]
    if len(fits) != 1:
        raise RuntimeError(f"the place {place} belongs to {fits or 'no set'}")
    return wears[fits[0]]


def dress(made, wears, key):
    """Every place wears its set's material. A place taken out of the list is a copy: the list is put back, and read again."""
    places = list(made.get_editor_property(key))
    for index, place in enumerate(places):
        wanted = worn(str(place.get_editor_property("material_slot_name")), wears)
        if key == "static_materials":                            # a mesh without bones has a call for it, as the Nailer's nail is dressed
            made.set_material(index, wanted)
        else:
            place.set_editor_property("material_interface", wanted)
    if key != "static_materials":
        made.set_editor_property(key, places)
    for place in made.get_editor_property(key):
        name, has = str(place.get_editor_property("material_slot_name")), place.get_editor_property("material_interface")
        if not has or has.get_path_name() != worn(name, wears).get_path_name():
            raise RuntimeError(f"{made.get_name()}: its place {name} wears {has.get_path_name() if has else 'nothing'}")
    return [str(place.get_editor_property("material_slot_name")) for place in places]


def body(wears):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = ui.create_physics_asset = True
    ui.import_animations = ui.import_materials = ui.import_textures = False
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_SKELETAL_MESH, None
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = shared.bring(f"{shared.FOLDER}/{NAME}.fbx", f"SK_{NAME}", ui, unreal.FbxFactory())
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    for level, file in enumerate(("_Second", "_Third"), start=1):
        if meshes.import_lod(made, level, f"{shared.FOLDER}/{NAME}{file}.fbx") != level:
            raise RuntimeError(f"level {level} was not imported from {NAME}{file}.fbx")
    for level in range(3):
        settings = meshes.get_lod_build_settings(made, level)
        settings.set_editor_property("recompute_normals", False)
        meshes.set_lod_build_settings(made, level, settings)
    if meshes.get_lod_count(made) != 3 or not unreal.CataclysmBodyAuthoring.set_screen_sizes(made, list(SCREEN_SIZES)):
        raise RuntimeError(f"it has {meshes.get_lod_count(made)} levels, or their screen sizes were not set")
    places = dress(made, wears, "materials")
    assets.save_loaded_asset(made)
    say(f"body: corners at each distance {[meshes.get_num_verts(made, level) for level in range(3)]}, places {places}")
    return made


def sockets(made):
    """Each socket on its bone, where the file has it as the body stands."""
    editor = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    stands = unreal.AnimPoseExtensions.get_reference_pose(made.skeleton)
    wanted = json.loads(pathlib.Path(shared.FOLDER, f"{NAME}_sockets.json").read_text())
    if len(wanted) != SOCKETS:
        raise RuntimeError(f"{len(wanted)} sockets in the file and not {SOCKETS}")
    bones = {one["bone"]: unreal.AnimPoseExtensions.get_ref_bone_pose(stands, one["bone"], unreal.AnimPoseSpaces.WORLD) for one in wanted}

    def off(signs):
        return max((bones[one["bone"]].translation - unreal.Vector(*[a * b for a, b in zip(one["bone_at"], signs, strict=True)])).length() for one in wanted)
    # BLENDER'S Y IS THE ENGINE'S -Y as these files are written. It is measured on the sockets' own bones and not taken on trust.
    fits = [signs for signs in ((1, -1, 1), (1, 1, 1), (-1, 1, 1), (-1, -1, 1)) if off(signs) < 0.5]
    if len(fits) != 1:
        raise RuntimeError(f"the bones stand {off((1, -1, 1)):.1f} cm from where the file has them, and no turn of the axes fits: {fits}")
    signs = fits[0]
    for one in wanted:
        here = unreal.MathLibrary.inverse_transform_location(bones[one["bone"]], unreal.Vector(*[a * b for a, b in zip(one["at"], signs, strict=True)]))
        editor.add_socket(made, one["name"], one["bone"], unreal.Transform(location=here))
        now = made.find_socket(one["name"])
        if not now or (now.get_editor_property("relative_location") - here).length() > 0.01 or str(now.get_editor_property("bone_name")) != one["bone"]:
            raise RuntimeError(f"the socket {one['name']} was not set on {one['bone']}")
    say(f"{len(wanted)} sockets on their bones; the file's axes are the engine's times {signs}")


def thing(title, wears, check):
    """A mesh without bones, with its corners' colours; `check(its box)` answers what is wrong with where it lies, or nothing."""
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": False, "import_mesh": True, "import_materials": False, "import_textures": False,
                       "import_animations": False, "automated_import_should_detect_type": False,
                       "mesh_type_to_import": unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        data.set_editor_property(key, value)
    made = shared.bring(f"{shared.FOLDER}/{NAME}_{title}.fbx", f"SM_{NAME}_{title}", ui, unreal.FbxFactory())
    places = dress(made, wears, "static_materials")
    box = made.get_bounding_box()
    if wrong := check(box):
        raise RuntimeError(f"SM_{NAME}_{title} {wrong}: it reaches from {box.min} to {box.max}")
    assets.save_loaded_asset(made)
    say(f"SM_{NAME}_{title}: places {places}, from {box.min} to {box.max}")


def main():
    if assets.does_asset_exist(f"{HERE}/SK_{NAME}"):
        raise RuntimeError(f"move the old folder {HERE} away first: Unreal would bring the files in with its other importer")
    wears = {name: material(name, pictures(name), name != "head") for name in SETS}
    made = body(wears)
    skeleton, parts = made.skeleton, made.get_editor_property("physics_asset")
    sockets(made)
    clips = json.loads(pathlib.Path(shared.FOLDER, f"{NAME}_clips.json").read_text())
    for name, clip in clips.items():
        say(f"movement {name}: {shared.movement(name, clip['rate'], clip['seconds'], skeleton, NAME):.3f} seconds")
    # THE GAME LIFTS THE THROWN CORPSE BY ITS BOUNDS and hangs the bell by its origin.
    thing("Thrown", wears, lambda box: "does not lie round its origin" if max(abs(box.max.x + box.min.x), abs(box.max.y + box.min.y), abs(box.max.z + box.min.z)) > 2.0 else "")
    thing("Bell", {"bell": bell_material()}, lambda box: "does not hang from its origin" if box.max.z > 6.0 or box.min.z > -40.0 else "")
    shared.finish(skeleton, parts)
    # THE BODY AGAIN, LAST: its sockets and levels are in it, and the movements' import touches the skeleton.
    if not assets.save_loaded_asset(made, only_if_is_dirty=False):
        raise RuntimeError("the body was not saved")
    say(f"{NAME}: 3 levels, {SOCKETS} sockets, {len(clips)} movements, 2 things. done")


if __name__ == "__main__":
    main()
