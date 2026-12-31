"""Bring the models of War's machines, the iron jaw and the lantern staff into the game's files, with their materials.

    copy the machines' .fbx files and war_colour.png, war_normal.png, war_orm.png to game/Saved/Models/War
    copy the devices' .fbx files and device_*.png to game/Saved/Models/Devices
    python tools/run_editor_python.py --allow-rendering tools/import_machines.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. `--allow-rendering` is
required: without a renderer Unreal 5.9 compiles no material here.

IT BRINGS IN EVERYTHING OR ENDS WITH AN ERROR. Before anything is written it looks whether a file from Blender is missing and
whether anything it makes is there already. At its end it compares each model's size with the .fbx file's (`tools/fbx_size.py`).

THE FILES IT MAKES are named in `CataclysmMinionBodiesWar.cpp` and `CataclysmMinionBodiesCommon.cpp`:
`/Game/Models/War/SM_War_<Machine>_<part>` and `/Game/Models/Devices/SM_Device_<part>`. **To make them again, remove the two
folders first.** A MACHINE THAT IS NEW comes in alone when all else is there: then nothing that is there is written again.

NOTHING HERE COMES FROM AN ART PACK. The models and pictures are the project's own, made in Blender.

THE CORNERS' COLOUR of War's models says: red, how far from the end that is held (the cloth moves by it); green, how worn an
edge is; blue, how light the piece is beside its neighbors. The third picture says: red, how open to the light; green, how
rough; blue, how much of it is metal. For the devices the third picture says: red, how rough; green, how open to the light;
blue, where it glows, and that glow takes the colour of the skill inside (`FCataclysmMinionBodies::LightParameter`).
"""

from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fbx_size  # noqa: E402  its folder has to be known first

WAR = "/Game/Models/War"
DEVICES = "/Game/Models/Devices"
#: As `FCataclysmMinionBodies::LightParameter` names it.
LIGHT_PARAMETER = "LightColor"
#: War's parts of cloth; everything else wears the one hard material.
CLOTH = ("Banner_cloth", "TallShield_cloth", "EdgeCloth_cloth")
#: The machines and their parts, as `tools/models/war_machine_places.py` names them.
MACHINES = {
    "Ballista": "base head bolt", "PlatedBallista": "base head bolt plates", "BoltTurret": "post leg1 leg2 leg3 head bolt",
    "SpikePost": "post spike", "GutWire": "peg1 peg2 wire", "Mine": "earth pot lid",
    "KnifePot": "pot knives lid", "BladeTrap": "base wheel sickle1 sickle2 sickle3", "Winch": "frame drum", "TripMine": "box pegs",
    "TailMine": "tail leg1 leg2 leg3", "BoltTrap": "base table bow bolt", "TrapLid": "frame lid bolts", "Gadget": "frame arm weapon",
    "ShieldWall": "shield left right", "ShieldWallRound": "shield left1 left2 left3 right1 right2 right3", "StandingSword": "sword rut splinters", "Banner": "pole cloth", "DroppedAxe": "axe strap",
    "WhipPost": "post lash", "WideBallista": "head", "LightBolt": "bolt",
    # THE SECOND ROUND OF WAR'S SPEAR (`tools/models/war_spear_round_2.py`): large and pale, in place of the plank shield, the stake plate and its stakes.
    "TallShield": "foot shield prop cloth", "DentedPlate": "plate", "SplitStake1": "stake", "SplitStake2": "stake", "SplitStake3": "stake",
    "SplitBarbed1": "stake", "SplitBarbed2": "stake", "SplitBarbed3": "stake", "PaleBolt": "bolt",
    # THE THIRD ROUND (`tools/models/war_spear_round_3.py`): the cloth over a shield's upper edge. The post it makes anew is the "SpikePost" above.
    "EdgeCloth": "cloth",
}
HAND_DEVICES = {"IronJaw": "frame plate jaw_left jaw_right", "LanternStaff": "staff cage"}
#: How far the free end of the cloth swings, in cm.
CLOTH_SWINGS_CM = 9.0
#: How far a side of a model may lie from where the .fbx file has it.
MAY_DIFFER_CM = 1.0

#: Where the files from Blender are laid. Git ignores the folder.
FROM = pathlib.Path(__file__).resolve().parents[1] / "game" / "Saved" / "Models"

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary


def say(text):
    unreal.log(f"MACHINES: {text}")


def bring(source, place, name, options=None, factory=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(source).replace("\\", "/"), place, name
    task.automated = task.replace_existing = task.save = True
    if options:
        task.options = options
    if factory:
        task.factory = factory
    tools.import_asset_tasks([task])
    made = unreal.load_asset(f"{place}/{name}")
    if not made:
        raise RuntimeError(f"{source} was not imported")
    return made


def pictures(folder, place, begins, third):
    made = {}
    for name in ("colour", "normal", third):
        one = bring(folder / f"{begins}_{name}.png", place, f"T_{'War' if begins == 'war' else 'Devices'}_{name}")
        one.set_editor_property("srgb", name == "colour")
        kind = {"normal": unreal.TextureCompressionSettings.TC_NORMALMAP, third: unreal.TextureCompressionSettings.TC_MASKS}
        one.set_editor_property("compression_settings", kind.get(name, unreal.TextureCompressionSettings.TC_DEFAULT))
        assets.save_loaded_asset(one)
        made[name] = one
    return made


class Material:
    """A new material, and short ways to put it together."""

    def __init__(self, place, name):
        if assets.does_asset_exist(f"{place}/{name}"):
            raise RuntimeError(f"{place}/{name} is there already: remove its file first")
        self.made = tools.create_asset(name, place, unreal.Material, unreal.MaterialFactoryNew())

    def node(self, kind, **settings):
        one = edit.create_material_expression(self.made, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(self, out, pin, into, name):
        if not edit.connect_material_expressions(out, pin, into, name):
            raise RuntimeError(f"no link from {out.get_name()} '{pin}' to {into.get_name()} '{name}'")

    def two(self, kind, a, b, a_pin="", b_pin=""):
        one = self.node(kind)
        self.link(a, a_pin, one, "A")
        self.link(b, b_pin, one, "B")
        return one

    def number(self, value):
        return self.node("Constant", r=value)

    def colour(self, *value):
        return self.node("Constant3Vector", constant=unreal.LinearColor(*value, 1.0))

    def between(self, a, b, share, pin=""):
        one = self.node("LinearInterpolate")
        self.link(a, "", one, "A")
        self.link(b, "", one, "B")
        self.link(share, pin, one, "Alpha")
        return one

    def picture(self, picture, kind):
        return self.node("TextureSample", texture=picture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    def end(self, out, pin, into):
        if not edit.connect_material_property(out, pin, getattr(unreal.MaterialProperty, f"MP_{into}")):
            raise RuntimeError(f"{into} takes nothing from {out.get_name()} '{pin}'")

    def finish(self):
        edit.recompile_material(self.made)
        assets.save_loaded_asset(self.made)
        return self.made


def war_material(made, cloth):
    """As `surface()` in `tools/models/war_machines.py` shows it in Blender."""
    m = Material(WAR, "M_War_Cloth" if cloth else "M_War")
    corner, rest = m.node("VertexColor"), m.picture(made["orm"], "MASKS")
    # EVERY PIECE A LITTLE LIGHTER OR DARKER than its neighbor.
    piece = m.between(m.colour(0.62, 0.62, 0.64), m.colour(1.22, 1.18, 1.12), corner, "B")
    plain = m.two("Multiply", m.picture(made["colour"], "COLOR"), piece, "RGB")
    # WORN EDGES RUBBED BRIGHT, broken up by the picture's own roughness.
    broken = m.node("SmoothStep")
    m.link(m.number(0.35), "", broken, "Min")
    m.link(m.number(0.75), "", broken, "Max")
    m.link(rest, "G", broken, "Value")
    worn = m.two("Multiply", corner, broken, "G")
    bright = m.between(m.colour(0.165, 0.128, 0.092), m.colour(0.27, 0.265, 0.26), rest, "B")
    m.end(m.between(plain, bright, m.two("Multiply", worn, m.number(0.62))), "", "BASE_COLOR")
    m.end(rest, "B", "METALLIC")
    smoother = m.two("Multiply", m.two("Multiply", worn, rest, "", "B"), m.number(0.16))
    m.end(m.two("Subtract", rest, smoother, "G"), "", "ROUGHNESS")
    m.end(rest, "R", "AMBIENT_OCCLUSION")
    m.end(m.picture(made["normal"], "NORMAL"), "RGB", "NORMAL")
    if cloth:
        m.made.set_editor_property("two_sided", True)
        # THE FREE END SWINGS, and the held end not at all: slow and wide forward and back, quicker and smaller sideways.
        clock = m.node("Time")

        def wave(speed, later):
            turn = m.node("Sine", period=1.0)
            m.link(m.two("Add", m.two("Multiply", clock, m.number(speed)), m.two("Multiply", corner, m.number(later), "R")), "", turn, "")
            return turn

        flat = m.two("AppendVector", wave(0.35, -0.6), m.two("Multiply", wave(0.8, -1.1), m.number(0.35)))
        whole = m.two("AppendVector", flat, m.number(0.0))
        m.end(m.two("Multiply", m.two("Multiply", whole, m.number(CLOTH_SWINGS_CM)), corner, "", "R"), "", "WORLD_POSITION_OFFSET")
    return m.finish()


def device_material(made):
    m = Material(DEVICES, "M_Devices")
    rest = m.picture(made["rough_shade_glow"], "MASKS")
    shade = m.between(m.number(0.35), m.number(1.0), rest, "G")
    m.end(m.two("Multiply", m.picture(made["colour"], "COLOR"), shade, "RGB"), "", "BASE_COLOR")
    m.end(rest, "R", "ROUGHNESS")
    m.end(rest, "G", "AMBIENT_OCCLUSION")
    m.end(m.picture(made["normal"], "NORMAL"), "RGB", "NORMAL")
    # A WARM LAMP until somebody says which skill is inside.
    light = m.node("VectorParameter", parameter_name=LIGHT_PARAMETER, default_value=unreal.LinearColor(1.0, 0.55, 0.22, 1.0))
    strength = m.node("ScalarParameter", parameter_name="Strength", default_value=5.0)
    m.end(m.two("Multiply", m.two("Multiply", light, strength), rest, "", "B"), "", "EMISSIVE_COLOR")
    return m.finish()


def model(file, place, begins, wears):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = bring(file, place, f"{begins}{file.stem}", ui, unreal.FbxFactory())
    # MEASURED BEFORE THE CLOTH'S BOX IS MADE LARGER.
    box = made.get_bounding_box()
    made.set_material(0, wears)
    if file.stem in CLOTH:
        # IT MOVES OUT OF ITS OWN BOX, and must not be left out at the screen's edge for that.
        for side in ("positive_bounds_extension", "negative_bounds_extension"):
            made.set_editor_property(side, unreal.Vector(CLOTH_SWINGS_CM, CLOTH_SWINGS_CM, CLOTH_SWINGS_CM))
    assets.save_loaded_asset(made)
    say(f"{file.stem}: {made.get_num_triangles(0)} triangles, from {box.min.x:.1f} {box.min.y:.1f} {box.min.z:.1f} "
        f"to {box.max.x:.1f} {box.max.y:.1f} {box.max.z:.1f}")
    return box


def names(sets):
    return [f"{thing}_{part}" for thing, parts in sets.items() for part in parts.split()]


def sources(folder, begins, third, wanted):
    """Every file from Blender for one set."""
    return [folder / f"{begins}_{name}.png" for name in ("colour", "normal", third)] + [folder / f"{name}.fbx" for name in wanted]


def made_from(place, begins, third, model_begins, wanted, materials):
    """Everything that is made for one set."""
    prefix = "War" if begins == "war" else "Devices"
    names_of_all = [f"T_{prefix}_{name}" for name in ("colour", "normal", third)] + [f"{model_begins}{name}" for name in wanted]
    return [f"{place}/{name}" for name in names_of_all + list(materials)]


def differs(file, box):
    """What is wrong with a model's size, or nothing."""
    low, high = fbx_size.in_unreal(*fbx_size.corners(file))
    is_low, is_high = (box.min.x, box.min.y, box.min.z), (box.max.x, box.max.y, box.max.z)
    if max(abs(one - other) for one, other in zip(low + high, is_low + is_high, strict=True)) <= MAY_DIFFER_CM:
        return None
    return f"{file.stem} reaches from {is_low} to {is_high}, and in its .fbx file from {low} to {high}"


def main():
    war, devices = FROM / "War", FROM / "Devices"
    machines, hand_devices = names(MACHINES), names(HAND_DEVICES)
    files = sources(war, "war", "orm", machines) + sources(devices, "device", "rough_shade_glow", hand_devices)
    if missing := [str(one) for one in files if not one.is_file()]:
        raise RuntimeError(f"{len(missing)} files from Blender are missing, and nothing was made: {missing}")
    makes = made_from(WAR, "war", "orm", "SM_War_", machines, ("M_War", "M_War_Cloth")) + made_from(
        DEVICES, "device", "rough_shade_glow", "SM_Device_", hand_devices, ("M_Devices",))
    there = [one for one in makes if assets.does_asset_exist(one)]
    new = {thing: parts for thing, parts in MACHINES.items() if not any(f"{WAR}/SM_War_{one}" in there for one in names({thing: parts}))}
    its = {f"{WAR}/SM_War_{one}" for one in names(new)}
    if there and new and set(there) | its == set(makes):
        hard, soft = (assets.load_asset(f"{WAR}/{name}") for name in ("M_War", "M_War_Cloth"))
        end([differs(war / f"{one}.fbx", model(war / f"{one}.fbx", WAR, "SM_War_", soft if one in CLOTH else hard)) for one in names(new)], its)
        return
    if there:
        raise RuntimeError(f"{len(there)} of {len(makes)} are there already, and nothing was made: {there}")

    made = pictures(war, WAR, "war", "orm")
    hard, soft = war_material(made, cloth=False), war_material(made, cloth=True)
    wears = device_material(pictures(devices, DEVICES, "device", "rough_shade_glow"))
    wrong = []
    for name in machines:
        file = war / f"{name}.fbx"
        wrong.append(differs(file, model(file, WAR, "SM_War_", soft if name in CLOTH else hard)))
    for name in hand_devices:
        file = devices / f"{name}.fbx"
        wrong.append(differs(file, model(file, DEVICES, "SM_Device_", wears)))
    end(wrong, makes)


def end(sizes, makes):
    # AFTER ALL OF THEM, so that one run names every model that came in wrong. Mirrored, a wing of the shield wall would be.
    if wrong := [one for one in sizes if one]:
        raise RuntimeError(f"{len(wrong)} models are not as large as in their files: {'; '.join(wrong)}")
    if lost := [one for one in makes if not assets.does_asset_exist(one)]:
        raise RuntimeError(f"not made: {lost}")
    say(f"done: {len(makes)} files made, {len(sizes)} models as large as Blender made them")


if __name__ == "__main__":
    main()
