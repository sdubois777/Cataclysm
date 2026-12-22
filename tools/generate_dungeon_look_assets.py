"""Build what the dungeon floors and walls are drawn with: eight pattern textures and two materials.

    python tools/dungeon_look_patterns.py
    python tools/run_editor_python.py tools/generate_dungeon_look_assets.py

**It builds from nothing and refuses to run over an existing asset.** Remove the folder
`game/Content/Effects/DungeonLook/` first. `tools/generate_telegraph_material.py` records why: deleting an asset from
inside the editor reports success and leaves the file, and emptying a material's graph in place crashes the editor.

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`.

WHY IT EXISTS. Until this, no dungeon floor had a material, so every one was the engine's grey test grid. The owner,
2026-12-21: "Each dungeon type will have its own look based on it's cataclysm eventually". Issues #810 and #573.

WHAT IT MAKES, all in `/Game/Effects/DungeonLook`:

  T_Look_<Cataclysm>  eight textures, from the pictures `tools/dungeon_look_patterns.py` draws. Not sRGB: they hold
                      amounts and directions, never a colour. That script says what each channel is.
  M_DungeonGround     patterned by the place in the world, seen from above
  M_DungeonWall       the same, patterned on whichever of its faces is looked at, its tops at TOP_SHADE

NO COLOUR IS DECIDED HERE. `FCataclysmDungeonLooks::Wear` sets every parameter below on its own copy of each material,
from the table of eight looks in `game/Source/Cataclysm/Dungeon/CataclysmDungeonLook.cpp`. The defaults only say what an
asset looks like opened on its own.

  Pattern           texture  which of the eight
  SurfaceColour     vector   the slab, plate or shard
  GapColour         vector   the joint, crack, seam or inlaid line
  GlowColour        vector   light the gaps give off; black for none
  SurfaceRoughness  scalar   \\ how dull each is. Never below 0.42 in the table: smoother than about 0.4 and the
  GapRoughness      scalar   / engine traces reflections for the whole floor
  GapMetallic       scalar   1 where the gaps are metal (Celestial's gold lines), else 0
  Variation         scalar   how far the tone darkens the colour. It only ever darkens, so the table's colour is the
                             brightest a surface gets and the design document's limit can be checked on it
  TileCm            scalar   how many centimetres of world one picture covers
  Drift             scalar   pictures a second the slow second layer moves; 0 for every look but Chaos
  Warp              scalar   how far that layer pushes the pattern about, in pictures; 0 for every look but Chaos
  Brightness        scalar   1; less on a struck pillar and a crashed gate

Per pixel, with `uv` the place in the world over TileCm:

    b      = Pattern(uv * SECOND_SCALE + Time * Drift * DRIFT_DIRECTION)
    a      = Pattern(uv + Warp * (b.green - 0.5) * WARP_DIRECTION)
    Shade  = (1 - Variation * (1 - (a.green + b.green) / 2)) * Brightness         and * TOP_SHADE on a wall's top
    Base   = lerp(SurfaceColour, GapColour, a.red) * Shade
    Glow   = GlowColour * a.red * b.green * Brightness                            and * TOP_SHADE on a wall's top
    Normal = normalize(the mesh's own + the lean in a.blue and a.alpha)    in world space

THE SECOND LAYER is the same picture at another size, so the tone does not repeat every tile.

WHAT IT COSTS TO DRAW: two texture reads, opaque, no translucency, no displacement.
"""

from __future__ import annotations

import os
import sys

import unreal

PACKAGE_PATH = "/Game/Effects/DungeonLook"
GROUND_NAME = "M_DungeonGround"
WALL_NAME = "M_DungeonWall"

#: The eight Cataclysms by their names in the game, as `DRAWN_BY` in `tools/dungeon_look_patterns.py` has them.
LOOKS = ("Demonic", "Death", "War", "Pestilence", "Famine", "Celestial", "Chaos", "Void")
TEXTURE_NAME = "T_Look_{}"
PICTURES = "DungeonLookPatterns"
PICTURE_SIZE = 512

#: The names `FCataclysmDungeonLooks::Wear` sets, and what each is when nothing sets it. A name that differs leaves that
#: value at its default on every floor in the game; a test holds the two together.
PATTERN = "Pattern"
VECTORS = {
    "SurfaceColour": (0.0273, 0.0144, 0.0116),
    "GapColour": (0.0086, 0.0044, 0.0037),
    "GlowColour": (0.0, 0.0, 0.0),
}
SCALARS = {
    "SurfaceRoughness": 0.85,
    "GapRoughness": 0.85,
    "GapMetallic": 0.0,
    "Variation": 0.45,
    "TileCm": 600.0,
    "Drift": 0.0,
    "Warp": 0.0,
    "Brightness": 1.0,
}

#: The second layer's size against the first's. Not a simple fraction, so the two do not line up again nearby.
SECOND_SCALE = 0.37
DRIFT_DIRECTION = (1.0, 0.6)
WARP_DIRECTION = (1.0, -0.7)

#: The top of a wall against its sides: darker, so from above a wall reads as an edge and not as more floor.
TOP_SHADE = 0.5

#: A face counts as a top when its normal is at least this much upright.
TOP_FROM = 0.7

EDIT = unreal.MaterialEditingLibrary


def stop(why: str) -> None:
    unreal.log_error(why)
    raise SystemExit(1)


def set_and_check(thing, name: str, value) -> None:
    """Set a property and read it back, because a setter that quietly ignores a value is the failure to fear. A float is
    compared within a millionth: the engine stores it in 32 bits."""
    thing.set_editor_property(name, value)
    read = thing.get_editor_property(name)
    same = abs(read - value) <= 1e-6 if isinstance(value, float) else read == value
    if not same:
        stop(f"{name} did not take the value {value!r}; it reads {read!r}.")


def import_picture(look: str):
    """One look's picture as a texture that holds amounts rather than colours."""
    name = TEXTURE_NAME.format(look)
    picture = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), PICTURES,
                           f"{name}.png")
    if not os.path.isfile(picture):
        stop(f"{picture} does not exist. Run `python tools/dungeon_look_patterns.py` first.")

    task = unreal.AssetImportTask()
    task.filename = picture
    task.destination_path = PACKAGE_PATH
    task.destination_name = name
    task.automated = True
    task.replace_existing = False
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    texture = unreal.EditorAssetLibrary.load_asset(f"{PACKAGE_PATH}/{name}")
    if not isinstance(texture, unreal.Texture2D):
        stop(f"Importing {picture} made {texture!r}, which is not a texture.")
    # WRITTEN OUT EVERY ONE, because the importer guesses from the pixels and may take these for a normal map.
    set_and_check(texture, "srgb", False)
    set_and_check(texture, "compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    set_and_check(texture, "compression_no_alpha", False)
    set_and_check(texture, "flip_green_channel", False)
    set_and_check(texture, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    set_and_check(texture, "address_x", unreal.TextureAddress.TA_WRAP)
    set_and_check(texture, "address_y", unreal.TextureAddress.TA_WRAP)
    size = (texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
    if size != (PICTURE_SIZE, PICTURE_SIZE):
        stop(f"{name} is {size[0]} by {size[1]} pixels and the picture is {PICTURE_SIZE} by {PICTURE_SIZE}.")
    if not unreal.EditorAssetLibrary.save_asset(f"{PACKAGE_PATH}/{name}", only_if_is_dirty=False):
        stop(f"Could not save {name}.")
    unreal.log(f"Built {PACKAGE_PATH}/{name}.")
    return texture


class Graph:
    """One material's nodes, added left to right. Every function returns the node it made."""

    def __init__(self, material) -> None:
        self.material = material
        self.count = 0

    def add(self, kind):
        # LAID OUT IN COLUMNS OF TEN, so the graph can be opened and read.
        node = EDIT.create_material_expression(self.material, kind, -3200 + 260 * (self.count // 10),
                                               -900 + 180 * (self.count % 10))
        if node is None:
            stop(f"Could not create a {kind} node.")
        self.count += 1
        return node

    @staticmethod
    def wire(source, target, to_input: str = "", from_output: str = "") -> None:
        """Connect one output to one input, or stop. The engine answers False to a pin name it does not know and raises
        nothing, so an unchecked mistake would leave the pin at its default in a material that still compiles."""
        if not EDIT.connect_material_expressions(source, from_output, target, to_input):
            stop(f"Could not connect {source.get_name()} to {target.get_name()}'s {to_input or 'first'!r} input.")

    def of(self, kind, *sources, pins: tuple[str, ...] = ("A", "B", "Alpha")):
        """A node with an input for each of `sources`, or its only input when there is one."""
        node = self.add(kind)
        for source, pin in zip(sources, pins[:len(sources)] if len(sources) > 1 else ("",), strict=True):
            self.wire(source, node, pin)
        return node

    def number(self, value: float):
        node = self.add(unreal.MaterialExpressionConstant)
        set_and_check(node, "r", value)
        return node

    def pair(self, values: tuple[float, float]):
        return self.of(unreal.MaterialExpressionAppendVector, self.number(values[0]), self.number(values[1]))

    def scalar(self, name: str):
        node = self.add(unreal.MaterialExpressionScalarParameter)
        node.set_editor_property("parameter_name", name)
        set_and_check(node, "default_value", SCALARS[name])
        return node

    def colour(self, name: str):
        node = self.add(unreal.MaterialExpressionVectorParameter)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", unreal.LinearColor(*VECTORS[name], 1.0))
        return self.part(node, "rgb")

    def part(self, source, channels: str):
        """Some of a vector's channels. The engine refuses arithmetic between vectors of different widths."""
        node = self.add(unreal.MaterialExpressionComponentMask)
        for channel in "rgba":
            set_and_check(node, channel, channel in channels)
        self.wire(source, node)
        return node

    def times(self, a, b):
        return self.of(unreal.MaterialExpressionMultiply, a, b)

    def plus(self, a, b):
        return self.of(unreal.MaterialExpressionAdd, a, b)

    def less(self, a, b):
        return self.of(unreal.MaterialExpressionSubtract, a, b)

    def one_minus(self, a):
        return self.of(unreal.MaterialExpressionOneMinus, a)

    def between(self, a, b, how_far):
        return self.of(unreal.MaterialExpressionLinearInterpolate, a, b, how_far)

    def joined(self, *parts):
        """Several numbers as one vector."""
        whole = parts[0]
        for part in parts[1:]:
            whole = self.of(unreal.MaterialExpressionAppendVector, whole, part)
        return whole

    def at_least(self, least, value):
        """1 where `value` is `least` or more, else 0."""
        return self.of(unreal.MaterialExpressionStep, least, value, pins=("Y", "X"))

    def read(self, texture, where) -> dict[str, object]:
        """The pattern at `where`, as its four channels."""
        node = self.add(unreal.MaterialExpressionTextureSampleParameter2D)
        # ONE NAME ON BOTH READS, so the game sets the pattern once and both follow it.
        node.set_editor_property("parameter_name", PATTERN)
        set_and_check(node, "texture", texture)
        set_and_check(node, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        self.wire(where, node, "UVs")
        channels = {}
        for output, name in (("R", "gap"), ("G", "tone"), ("B", "lean_x"), ("A", "lean_y")):
            # THROUGH A NODE THAT CHANGES NOTHING, so each channel can be passed about as a node of its own.
            alone = self.add(unreal.MaterialExpressionMultiply)
            self.wire(node, alone, "A", output)
            self.wire(self.number(1.0), alone, "B")
            channels[name] = alone
        return channels


def ground_places(graph: Graph):
    """The place on the ground in centimetres, the lean as a world direction, and no shade of its own."""
    here = graph.add(unreal.MaterialExpressionWorldPosition)

    def lean(x, y):
        return graph.joined(x, y, graph.number(0.0))

    return graph.part(here, "rg"), lean, None


def wall_places(graph: Graph):
    """The same three for a wall: laid along whichever face this is, with a picture's own top upward, and its tops at
    TOP_SHADE.

    A ROUND WALL changes from one direction to the other where it turns past 45 degrees, so the pattern has a seam
    there and is up to 1.4 times as wide beside it. Blending the two would need twice the texture reads everywhere."""
    here = graph.add(unreal.MaterialExpressionWorldPosition)
    x, y, z = (graph.part(here, channel) for channel in "rgb")
    facing = graph.of(unreal.MaterialExpressionAbs, graph.add(unreal.MaterialExpressionVertexNormalWS))
    face_x, face_y, face_z = (graph.part(facing, channel) for channel in "rgb")
    is_top = graph.at_least(graph.number(TOP_FROM), face_z)
    is_x = graph.at_least(face_y, face_x)
    down = graph.times(z, graph.number(-1.0))

    along = graph.between(graph.between(x, y, is_x), x, is_top)
    place = graph.joined(along, graph.between(down, y, is_top))

    def lean(across, downward):
        up = graph.times(downward, graph.number(-1.0))
        side = graph.joined(graph.times(across, graph.one_minus(is_x)), graph.times(across, is_x), up)
        return graph.between(side, graph.joined(across, downward, graph.number(0.0)), is_top)

    return place, lean, graph.between(graph.number(1.0), graph.number(TOP_SHADE), is_top)


def build_material(name: str, places, texture) -> None:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=name, package_path=PACKAGE_PATH, asset_class=unreal.Material, factory=unreal.MaterialFactoryNew())
    if material is None:
        stop(f"Could not create {name}.")
    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    # THE FLOOR'S BLOCKS ARE INSTANCES OF ONE CUBE. Without this mark a packaged game draws the engine's default material
    # on them, and only the packaged game: the editor sets it by itself. The Warlord's stone was lost that way once.
    set_and_check(material, "used_with_instanced_static_meshes", True)
    set_and_check(material, "tangent_space_normal", False)

    graph = Graph(material)
    place, lean_as_direction, own_shade = places(graph)
    uv = graph.of(unreal.MaterialExpressionDivide, place, graph.scalar("TileCm"))

    travelled = graph.times(graph.times(graph.add(unreal.MaterialExpressionTime), graph.scalar("Drift")),
                            graph.pair(DRIFT_DIRECTION))
    b = graph.read(texture, graph.plus(graph.times(uv, graph.number(SECOND_SCALE)), travelled))
    push = graph.times(graph.times(graph.less(b["tone"], graph.number(0.5)), graph.scalar("Warp")),
                       graph.pair(WARP_DIRECTION))
    a = graph.read(texture, graph.plus(uv, push))

    tone = graph.times(graph.plus(a["tone"], b["tone"]), graph.number(0.5))
    brightness = graph.scalar("Brightness")
    if own_shade is not None:
        brightness = graph.times(brightness, own_shade)
    shade = graph.times(graph.one_minus(graph.times(graph.one_minus(tone), graph.scalar("Variation"))), brightness)
    base = graph.times(graph.between(graph.colour("SurfaceColour"), graph.colour("GapColour"), a["gap"]), shade)
    glow = graph.times(graph.colour("GlowColour"), graph.times(graph.times(a["gap"], b["tone"]), brightness))
    rough = graph.between(graph.scalar("SurfaceRoughness"), graph.scalar("GapRoughness"), a["gap"])
    metal = graph.times(graph.scalar("GapMetallic"), a["gap"])

    def signed(lean):
        return graph.times(graph.less(lean, graph.number(0.5)), graph.number(2.0))

    leaning = lean_as_direction(signed(a["lean_x"]), signed(a["lean_y"]))
    normal = graph.of(unreal.MaterialExpressionNormalize,
                      graph.plus(graph.add(unreal.MaterialExpressionVertexNormalWS), leaning))

    for node, wanted in ((base, unreal.MaterialProperty.MP_BASE_COLOR), (glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                         (rough, unreal.MaterialProperty.MP_ROUGHNESS), (metal, unreal.MaterialProperty.MP_METALLIC),
                         (normal, unreal.MaterialProperty.MP_NORMAL)):
        if not EDIT.connect_material_property(node, "", wanted):
            stop(f"Could not connect {wanted} of {name}.")

    EDIT.recompile_material(material)
    have = ({str(one) for one in EDIT.get_scalar_parameter_names(material)},
            {str(one) for one in EDIT.get_vector_parameter_names(material)},
            {str(one) for one in EDIT.get_texture_parameter_names(material)})
    if have != (set(SCALARS), set(VECTORS), {PATTERN}):
        stop(f"{name} has the parameters {have}, not the ones the game sets.")
    if not unreal.EditorAssetLibrary.save_asset(f"{PACKAGE_PATH}/{name}"):
        stop(f"Could not save {name}.")
    unreal.log(f"Built {PACKAGE_PATH}/{name}: {graph.count} nodes.")


def build() -> None:
    names = [TEXTURE_NAME.format(look) for look in LOOKS] + [GROUND_NAME, WALL_NAME]
    there = [name for name in names if unreal.EditorAssetLibrary.does_asset_exist(f"{PACKAGE_PATH}/{name}")]
    if there:
        stop(f"{', '.join(there)} already in {PACKAGE_PATH}. This script only builds from nothing. Remove "
             "game/Content/Effects/DungeonLook/ and run it again. See tools/generate_telegraph_material.py for why it "
             "does not delete or edit in place.")
    textures = [import_picture(look) for look in LOOKS]
    build_material(GROUND_NAME, ground_places, textures[0])
    build_material(WALL_NAME, wall_places, textures[0])


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the dungeon looks raised: {error}")
        sys.exit(1)
