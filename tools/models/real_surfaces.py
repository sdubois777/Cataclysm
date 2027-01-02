"""Real surfaces: a piece of gear gets its look from photographed material at its true size, and its wear from its own shape.

WHY (the owner, 2026-12-31: "It's not the picture itself. It's the stuff. Like our models and everything look off from real life"):
every colour, roughness and relief of ours came out of formulas, none from a photo. This module lays a photographed material
(`C:/mat/<source>/<name>/`, public domain, outside git; `CATACLYSM_MATERIALS` names another folder) on a FINE model. It knows no
piece: a piece's script says which material, which tone, and paints two things on its meshes, `panel` (on faces: which hide a place
is cut from) and `touch` (on points, 0 to 1: where hands, belts and straps rub).

HOW A SURFACE IS MADE (`surface`):
1. The photo is laid on by position, from three sides, each side taken where the surface looks that way and blended over about
   twenty degrees (`BLEND`), AT ITS TRUE SIZE: `TILE` says how many centimetres one tile is. Every panel has its own turn and
   shift (a jacket is cut from several hides) and is a little lighter or darker than its neighbour.
2. The photo's height goes into the normal at its true depth (`Look.depth`, centimetres).
3. THE CLEAN PIECE: the photo's colour under our tone (`tinted`: the photo's light and dark over our colour, not an even
   multiply), its roughness, a slow change of both taken from the same photo at five times the size, and light dirt in the hollows.
4. WEAR IS A LAYER OF ITS OWN (the owner, 12:27: an everyday piece beaten and dirty, a masterful one pristine). Three numbers
   say HOW EARLY a place wears, each from the model itself and broken up by the photo's own height, never by clouds:
   red = rubbed bare (edges that stand out, places that are touched), green = dirty (hollows, and the dust up to the knee),
   blue = cracked and dry (leather, cloth) or rusted (steel). ONE number, `Condition`, 0 beaten to 1 pristine, lays them on:
   a place is worn where its number is above the condition. `condition()` changes it for every surface in the scene.
5. `nothing()` is what lies behind an opening (inside a hood, a sleeve, a boot): near black, dull, and no material.

What the bake needs is kept on labelled nodes of each material (`LABELS`): the clean colour, roughness and metal, the height,
and the three numbers of wear.

Lengths are centimetres, as everywhere in the models' scenes.
"""

from __future__ import annotations

import dataclasses
import os
import pathlib

HOME = pathlib.Path(os.environ.get("CATACLYSM_MATERIALS", "C:/mat"))
#: How wide one tile of a material is, cm (`real_surfaces.md`, part 1: measured by the site, or set by the grain or the threads).
TILE = {"Leather014": 40.0, "Leather037": 25.0, "Leather039": 25.0, "fabric_leather_01": 40.0, "fabric_leather_02": 50.0, "brown_leather": 40.0,
        "scuba_suede": 28.5, "Fabric001": 22.0, "Fabric030": 24.5, "Fabric085": 30.0, "rough_linen": 27.0, "hessian_230": 27.0, "caban": 27.0,
        "poly_wool_herringbone": 27.0, "Wood060": 40.0, "Wood062": 40.0, "Metal063": 50.0, "Metal038": 50.0, "Metal046B": 50.0, "Metal054A": 50.0,
        "Metal053C": 60.0, "Metal056C": 60.0, "Metal048C": 40.0, "rusty_metal_04": 200.0, "metal_plate_02": 200.0}
WORDS = {"colour": ("_Color", "_albedo_", "_diff_"), "rough": ("_Roughness", "_rough_"), "height": ("_Displacement", "_disp_"),
         "metal": ("_Metalness", "_metal_"), "occlusion": ("_AmbientOcclusion", "_ao_")}
BLEND = (0.574, 0.819)      # a side is taken from where the surface looks 55 degrees away from it to where it looks 35 away
SLOW = 5.3                  # the slow change of a surface: the same photo, this many times larger
RUST = "Metal053C"          # where this one's Metalness is dark, steel rusts first
DIRT = (0.020, 0.015, 0.011)
BEHIND = (0.004, 0.0035, 0.003)     # what lies behind an opening
LABELS = ("clean colour", "clean rough", "clean metal", "height", "wear", "Condition")


def files(name: str) -> dict:
    """A material's pictures by what they are: {"colour": path, "rough": path, "height": path, and "metal", "occlusion" if it has them}."""
    folders = [folder / name for folder in sorted(HOME.iterdir()) if (folder / name).is_dir()] if HOME.is_dir() else []
    if not folders:
        raise FileNotFoundError(f"the material {name} is not under {HOME} (materials lie outside the repository)")
    found = {}
    for path in sorted(folders[0].iterdir()):
        for what, words in WORDS.items():
            if any(word in path.name for word in words):
                found[what] = path
    for what in ("colour", "rough", "height"):
        if what not in found:
            raise FileNotFoundError(f"the material {name} has no picture of its {what} in {folders[0]}")
    return found


@dataclasses.dataclass(frozen=True)
class Look:
    """One use of a material. `tone` is our own colour laid under the photo's light and dark (None: the photo's own); `keep` is how
    much of the photo's own colour stays in it. `rough` moves and stretches the photo's roughness (add, times). `depth` is what the
    whole range of the photo's height stands for, cm. `kind` says how it wears: "leather", "cloth" or "steel". `turn`: whether each
    panel is turned its own way (leather) or only shifted (cloth, whose threads run with the garment). `bare` is what shows where
    it is rubbed through. `beaten` and `faded` say what neglect makes of the whole piece, nothing of it from condition 0.6 on and all of it at 0: how much
    of its light each colour keeps, and the share (the last number) in which its CLEAN colour comes back, times the first three. Without the first, iron
    went white and orange at 0, without the second pale wool went black (the mail set, 2026-12-31). The game: `tools/gear_wear.py`, `Beaten`, `Faded`."""

    name: str
    kind: str = "leather"
    tone: tuple | None = None
    keep: float = 0.25
    rough: tuple = (0.0, 1.0)
    depth: float = 0.02
    turn: bool = True
    bare: tuple = (0.33, 0.20, 0.11)
    size: float = 1.0           # the tile drawn this many times its true size (1: true)
    beaten: tuple = (1.0, 1.0, 1.0)
    faded: tuple = (1.0, 1.0, 1.0, 0.0)


def worn_at(condition: float, how_early: float) -> float:
    """How much a place is worn (0 to 1) whose wear begins at `how_early` (0 never, 1 first), under `condition` (0 beaten, 1 pristine):
    nothing where the number is not above the condition, all of it three tenths above."""
    t = min(max((how_early - condition) / 0.3, 0.0), 1.0)
    return t * t * (3 - 2 * t)


class Nodes:
    """A material's nodes, written short: every method answers a socket."""

    def __init__(self, material):
        self.tree = material.node_tree
        self.pictures = {}

    def new(self, kind, **set_):
        node = self.tree.nodes.new("ShaderNode" + kind)
        for name, value in set_.items():
            setattr(node, name, value)
        return node

    def put(self, socket, value):
        if hasattr(value, "is_output"):
            self.tree.links.new(value, socket)
        elif hasattr(socket.default_value, "__len__"):
            value = tuple(value) if hasattr(value, "__len__") else (value,) * 3
            socket.default_value = (*value, 1.0)[: len(socket.default_value)]
        else:
            socket.default_value = value

    def math(self, kind, a, b=None, c=None, clamp=False):
        node = self.new("Math", operation=kind, use_clamp=clamp)
        for i, value in enumerate((a, b, c)):
            if value is not None:
                self.put(node.inputs[i], value)
        return node.outputs[0]

    def vector(self, kind, a, b=None, scale=None):
        node = self.new("VectorMath", operation=kind)
        self.put(node.inputs[0], a)
        if b is not None:
            self.put(node.inputs[1], b)
        if scale is not None:
            self.put(node.inputs["Scale"], scale)
        return node.outputs["Value" if kind in ("DOT_PRODUCT", "LENGTH") else "Vector"]

    def step(self, value, low, high):
        node = self.new("MapRange", interpolation_type="SMOOTHSTEP")
        for i, v in enumerate((value, low, high)):
            self.put(node.inputs[i], v)
        return node.outputs[0]

    def mix(self, share, a, b, blend="MIX"):
        """Colours `a` and `b` laid together, `share` of `b`."""
        node = self.new("Mix", data_type="RGBA", blend_type=blend, clamp_factor=True)
        for socket, value in ((node.inputs[0], share), (node.inputs[6], a), (node.inputs[7], b)):
            self.put(socket, value)
        return node.outputs[2]

    def blend(self, share, a, b):
        """Numbers `a` and `b` laid together, `share` of `b`."""
        node = self.new("Mix", data_type="FLOAT", clamp_factor=True)
        for socket, value in ((node.inputs[0], share), (node.inputs[2], a), (node.inputs[3], b)):
            self.put(socket, value)
        return node.outputs[0]

    def parts(self, vector):
        node = self.new("SeparateXYZ")
        self.put(node.inputs[0], vector)
        return node.outputs

    def together(self, x, y, z=0.0):
        node = self.new("CombineXYZ")
        for socket, value in zip(node.inputs, (x, y, z), strict=True):
            self.put(socket, value)
        return node.outputs[0]

    def light_of(self, colour):
        node = self.new("RGBToBW")
        self.put(node.inputs[0], colour)
        return node.outputs[0]

    def kept(self, label, value, colour=False):
        """A value kept under a name the bake finds."""
        node = self.new("Mix", data_type="RGBA" if colour else "FLOAT", label=label, name=label)
        self.put(node.inputs[0], 0.0)
        self.put(node.inputs[6 if colour else 2], value)
        return node.outputs[2 if colour else 0]

    def picture(self, path, data, where):
        import bpy

        node = self.new("TexImage", interpolation="Linear")
        node.image = bpy.data.images.load(str(path), check_existing=True)
        node.image.colorspace_settings.name = "Non-Color" if data else "sRGB"
        self.put(node.inputs[0], where)
        return node.outputs[0]


def drawn_for(n: Nodes, which, seed: float):
    """The one chance in a surface: how a panel's photo is turned and shifted."""
    node = n.new("TexWhiteNoise", noise_dimensions="1D")
    n.put(node.inputs["W"], n.math("ADD", which, seed))
    return node


class Laid:
    """Where a material's pictures are read on a surface: by position from three sides, at `tile` cm (width, height), each panel
    turned and shifted its own way."""

    def __init__(self, n: Nodes, tile, turn=True, panel="panel", seed=0.0):
        place = n.new("TexCoord")
        self.n, self.tile = n, tile
        at, looks = place.outputs["Object"], place.outputs["Normal"]
        which = n.new("Attribute", attribute_name=panel).outputs["Fac"]
        chance = [drawn_for(n, which, 3.7 * k + 1.3 + seed) for k in range(2)]
        self.chance = chance[0].outputs["Color"]
        if turn:
            angles = n.vector("SCALE", chance[0].outputs["Color"], scale=6.2832)
            turned = []
            for vector in (at, looks):
                node = n.new("VectorRotate", rotation_type="EULER_XYZ")
                n.put(node.inputs["Vector"], vector)
                n.put(node.inputs["Rotation"], angles)
                turned.append(node.outputs[0])
            at, looks = turned
        self.at = n.vector("ADD", at, n.vector("SCALE", chance[1].outputs["Color"], scale=3.0 * tile[0]))
        sides = n.parts(n.vector("ABSOLUTE", looks))
        self.share = [n.math("ADD", n.step(side, *BLEND), 1e-4) for side in sides]

    def read(self, path, data=True, size=1.0):
        """A picture's value on the surface (a colour socket): the three sides laid together by where the surface looks."""
        n = self.n
        x, y, z = self.n.parts(self.at)
        wide, high = self.tile[0] * size, self.tile[1] * size
        seen = [n.picture(path, data, n.together(n.math("DIVIDE", a, wide), n.math("DIVIDE", b, high))) for a, b in ((y, z), (x, z), (x, y))]
        first = n.mix(n.math("DIVIDE", self.share[1], n.math("ADD", self.share[0], self.share[1])), seen[0], seen[1])
        return n.mix(n.math("DIVIDE", self.share[2], n.math("ADD", n.math("ADD", self.share[0], self.share[1]), self.share[2])), first, seen[2])


class Run:
    """Where a material's pictures are read on a long thing: ALONG IT AND ROUND IT, and not by position, so that a wood's grain follows a bent branch and a
    strap's hide the strap. Its mesh says at every point `run` (cm along), `round` (cm round, 0 in the middle of its front) and `girth` (cm once round, 0 for
    what never closes). `across`: the picture's upright axis runs along the thing (a brushed sheet), and not its level one (the woods). Where the two ends of
    `round` meet at the back, each side fades into the other over a tenth of the girth."""

    def __init__(self, n: Nodes, tile, across=False, panel="panel", seed=0.0):
        self.n, self.tile, self.across = n, tile, across
        value = lambda word: n.new("Attribute", attribute_name=word).outputs["Fac"]  # noqa: E731
        self.chance = drawn_for(n, value(panel), 1.3 + seed).outputs["Color"]
        shift = n.parts(n.vector("SCALE", self.chance, scale=3.0 * tile[0]))
        run, turn, girth = value("run"), value("round"), value("girth")
        self.run = n.math("ADD", run, shift[0])
        other = n.math("SUBTRACT", turn, n.math("MULTIPLY", n.math("SIGN", turn), girth))
        self.round = [n.math("ADD", one, shift[1]) for one in (turn, other)]
        far = n.math("DIVIDE", n.math("ABSOLUTE", turn), n.math("ADD", girth, 1e-3))
        self.share = n.math("MULTIPLY", n.math("MULTIPLY", n.step(far, 0.4, 0.5), 0.5), n.math("GREATER_THAN", girth, 0.01))

    def read(self, path, data=True, size=1.0):
        n, (wide, high) = self.n, self.tile
        seen = []
        for turn in self.round:
            at = (n.math("DIVIDE", turn, wide * size), n.math("DIVIDE", self.run, high * size)) if self.across else (n.math("DIVIDE", self.run, wide * size), n.math("DIVIDE", turn, high * size))
            seen.append(n.picture(path, data, n.together(*at)))
        return n.mix(self.share, *seen)


def mean_light(path) -> float:
    """A colour picture's average light (linear, 0 to 1)."""
    import bpy
    import numpy as np

    image = bpy.data.images.load(str(path), check_existing=True)
    small = image.copy()
    small.scale(64, 64)
    pixels = np.empty(64 * 64 * 4, dtype=np.float32)
    small.pixels.foreach_get(pixels)
    bpy.data.images.remove(small)
    linear = np.where(pixels.reshape(-1, 4)[:, :3] > 0.04045, ((pixels.reshape(-1, 4)[:, :3] + 0.055) / 1.055) ** 2.4, pixels.reshape(-1, 4)[:, :3] / 12.92)
    return float((linear * (0.2126, 0.7152, 0.0722)).sum(1).mean())


def surface(name: str, look: Look, condition: float = 0.6, panel: str = "panel", touch: str = "touch", edge: float = 0.25, hollow: float = 3.0, dust: float | None = 55.0, lay=None):
    """A material for a fine model. `lay`: how the photo is laid on, called with the nodes and the tile (`Run`); without it by position (`Laid`). `edge`: an edge is what turns within this many cm; `hollow`: a hollow is what is closed in within
    this many cm; `dust`: dust lies up to this height over the floor (None: nowhere)."""
    import bpy

    found = files(look.name)
    image = bpy.data.images.load(str(found["colour"]), check_existing=True)
    wide = TILE[look.name] * look.size
    tile = (wide, wide * image.size[1] / image.size[0])
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    n = Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    laid = lay(n, tile) if lay else Laid(n, tile, look.turn, panel)
    photo, rough, height = laid.read(found["colour"], False), n.light_of(laid.read(found["rough"])), n.light_of(laid.read(found["height"]))
    slow = n.light_of(laid.read(found["height"], size=SLOW))

    # the model's own shape: edges, hollows, height over the floor, touch
    shape = n.new("NewGeometry")
    bevel = n.new("Bevel", samples=6)
    n.put(bevel.inputs["Radius"], edge)
    closed = n.new("AmbientOcclusion", samples=8)
    n.put(closed.inputs["Distance"], hollow)
    open_ = n.step(closed.outputs["AO"], 0.45, 0.95)
    hollows = n.math("SUBTRACT", 1.0, open_)
    edges = n.math("MULTIPLY", n.step(n.math("SUBTRACT", 1.0, n.vector("DOT_PRODUCT", bevel.outputs[0], shape.outputs["Normal"])), 0.01, 0.2), open_)
    low = 0.0 if dust is None else n.math("SUBTRACT", 1.0, n.step(n.parts(shape.outputs["Position"])[2], 6.0, dust))
    touched = n.new("Attribute", attribute_name=touch).outputs["Fac"]
    up, down = n.math("SUBTRACT", height, 0.5), n.math("SUBTRACT", 0.5, height)          # the photo's own height breaks every mask

    # THE CLEAN PIECE
    colour = photo
    if look.tone is not None:
        mean = mean_light(found["colour"])                  # the photo's own colour is kept at the tone's lightness: a pale photo must not lighten a dark tone
        own = n.vector("SCALE", photo, scale=(0.2126 * look.tone[0] + 0.7152 * look.tone[1] + 0.0722 * look.tone[2]) / mean)
        colour = n.mix(1.0 - look.keep, own, n.vector("SCALE", look.tone, scale=n.math("DIVIDE", n.light_of(photo), mean)))
    hide = n.math("ADD", 0.9, n.math("MULTIPLY", n.parts(laid.chance)[2], 0.2))             # each panel 10 % lighter or darker
    colour = n.vector("SCALE", colour, scale=n.math("MULTIPLY", hide, n.math("ADD", 1.0, n.math("MULTIPLY", n.math("SUBTRACT", slow, 0.5), 0.5))))
    colour = n.mix(n.math("MULTIPLY", hollows, 0.3), colour, DIRT)
    rough = n.math("ADD", n.math("ADD", n.math("MULTIPLY", rough, look.rough[1]), look.rough[0]), n.math("MULTIPLY", n.math("SUBTRACT", slow, 0.5), 0.35))
    rough = n.math("ADD", rough, n.math("MULTIPLY", hollows, 0.1), clamp=True)
    metal = 1.0 if look.kind == "steel" else 0.0
    if "metal" in found:
        metal = n.light_of(laid.read(found["metal"]))
    colour, rough, metal = n.kept("clean colour", colour, True), n.kept("clean rough", rough), n.kept("clean metal", metal)

    # HOW EARLY EACH PLACE WEARS
    # each is the model's own mask, made larger and smaller by the photo's height; a place the mask does not reach wears late and little
    rubbed = n.math("MAXIMUM", edges, n.math("MULTIPLY", touched, 0.75))
    rubbed = n.math("ADD", n.math("MULTIPLY", rubbed, n.math("ADD", 1.0, n.math("MULTIPLY", up, 1.2))), n.math("MULTIPLY", up, 0.15), clamp=True)
    dirty = n.math("MAXIMUM", n.math("MULTIPLY", hollows, 0.9), n.math("MULTIPLY", low, 0.75))
    dirty = n.math("ADD", n.math("MULTIPLY", dirty, n.math("ADD", 1.0, down)), n.math("ADD", n.math("MULTIPLY", down, 0.15), n.math("MULTIPLY", n.math("SUBTRACT", slow, 0.5), 0.5)), clamp=True)
    if look.kind == "steel":
        grit = n.math("SUBTRACT", 1.0, n.light_of(Laid(n, (TILE[RUST], TILE[RUST]), True, panel, 5.0).read(files(RUST)["metal"])))
        broken = n.math("MULTIPLY", grit, n.math("ADD", 0.3, n.math("MULTIPLY", hollows, 0.9)), clamp=True)
    else:
        broken = n.math("MULTIPLY", n.step(down, 0.02, 0.3), n.math("ADD", 0.3, n.math("MULTIPLY", n.math("MAXIMUM", touched, edges), 0.7)), clamp=True)
    wear = n.new("CombineColor", label="wear", name="wear")
    for socket, value in zip(wear.inputs, (rubbed, dirty, broken), strict=False):
        n.put(socket, value)

    clean = colour
    # THE CONDITION lays the wear on
    state = n.new("Value", label="Condition", name="Condition")
    state.outputs[0].default_value = condition
    on = [n.step(value, state.outputs[0], n.math("ADD", state.outputs[0], 0.3)) for value in (rubbed, dirty, broken)]
    polish = n.math("MULTIPLY", n.step(state.outputs[0], 0.5, 1.0), 0.12)
    if look.kind == "steel":
        rust = Laid(n, (TILE[RUST], TILE[RUST]), True, panel, 5.0).read(files(RUST)["colour"], False)
        colour, rough = n.mix(n.math("MULTIPLY", on[0], 0.6), colour, (0.55, 0.54, 0.52)), n.blend(n.math("MULTIPLY", on[0], 0.7), rough, 0.28)
        colour, rough, metal = n.mix(on[2], colour, rust), n.blend(on[2], rough, 0.92), n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, on[2]))
        metal = n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", on[1], 0.8)))
    else:
        colour = n.mix(n.math("MULTIPLY", on[0], 0.7), colour, n.vector("SCALE", look.bare, scale=n.math("ADD", 0.7, n.math("MULTIPLY", height, 0.6))))
        rough = n.math("ADD", rough, n.math("MULTIPLY", on[0], -0.16 if look.kind == "leather" else 0.08))
        colour = n.vector("SCALE", colour, scale=n.math("SUBTRACT", 1.0, n.math("MULTIPLY", on[2], 0.55)))
        rough = n.math("ADD", rough, n.math("MULTIPLY", on[2], 0.12))
    colour, rough = n.mix(n.math("MULTIPLY", on[1], 0.75), colour, DIRT), n.blend(n.math("MULTIPLY", on[1], 0.75), rough, 0.93)
    if look.kind != "steel":                            # a neglected hide or cloth is dry: greyer and duller all over
        dry = n.math("SUBTRACT", 1.0, n.step(state.outputs[0], 0.0, 0.6))
        colour = n.mix(n.math("MULTIPLY", dry, 0.4), colour, n.vector("SCALE", (1.0, 0.95, 0.88), scale=n.light_of(colour)))
        rough = n.math("ADD", rough, n.math("MULTIPLY", dry, 0.1))
    if look.beaten != (1.0, 1.0, 1.0) or look.faded[3] > 0:
        old = n.math("SUBTRACT", 1.0, n.step(state.outputs[0], 0.0, 0.6))
        colour = n.vector("MULTIPLY", colour, n.mix(old, (1.0, 1.0, 1.0), look.beaten))
        colour = n.mix(n.math("MULTIPLY", old, look.faded[3]), colour, n.vector("MULTIPLY", clean, look.faded[:3]))
    rough = n.math("SUBTRACT", rough, polish, clamp=True)
    relief = n.kept("height", n.math("SUBTRACT", height, n.math("MULTIPLY", on[2], 0.6)))
    bump = n.new("Bump")
    n.put(bump.inputs["Height"], relief)
    n.put(bump.inputs["Distance"], look.depth)
    n.put(bump.inputs["Strength"], 1.0)
    inside = shape.outputs["Backfacing"]              # the back of a surface is only ever seen through an opening: near black, dull, no material
    colour, rough, metal = n.mix(inside, colour, BEHIND), n.blend(inside, rough, 1.0), n.math("MULTIPLY", metal, n.math("SUBTRACT", 1.0, inside))
    for socket, value in (("Base Color", colour), ("Roughness", rough), ("Metallic", metal), ("Normal", bump.outputs[0]), ("Specular IOR Level", n.blend(inside, 0.5, 0.0))):
        n.put(skin.inputs[socket], value)
    return material


def nothing(name: str = "behind an opening"):
    """What lies behind an opening: near black and dull; no material, wear or rust is laid on it."""
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    skin = next(node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    skin.inputs["Base Color"].default_value, skin.inputs["Roughness"].default_value = (*BEHIND, 1.0), 1.0
    skin.inputs["Specular IOR Level"].default_value = 0.0
    return material


def condition(value: float) -> int:
    """Sets the condition of every surface in the scene; answers how many it found."""
    import bpy

    found = 0
    for material in bpy.data.materials:
        node = material.node_tree.nodes.get("Condition") if material.use_nodes else None
        if node is not None:
            node.outputs[0].default_value, found = value, found + 1
    return found


def painted(thing, name: str, values, on_faces: bool = False) -> None:
    """A number for every point of a mesh (or every face): `panel` on faces, `touch` on points."""
    import numpy as np

    kept = thing.data.attributes.get(name) or thing.data.attributes.new(name, "FLOAT", "FACE" if on_faces else "POINT")
    kept.data.foreach_set("value", np.asarray(values, dtype=np.float32))
