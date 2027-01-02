"""What the player's weapons are made of: steel, old gold, wood, leather, bone, laid on their fine parts from photographs, and how early each place wears.

WHY (the owner, 2026-12-31: "bright and shiny/cartoony", "off from real life", and "could we "paint" items based on their quality?"): every colour and
scratch of the 70 weapons came from formulas, and an everyday sword looked like a masterful one. The materials, their true size and the three numbers of
wear are `real_surfaces.py`'s, as the armour has them; this module says which material a weapon's part is and what a weapon has that armour has not:
  an EDGE the whetstone has bared, with nicks; WHERE HANDS HOLD a haft, darker and smoother; JOINTS, where iron sits on wood and water stays;
  a strap wound round a grip; grain that follows a bent branch.

A part's mesh tells, point by point (`weapon_kit.Part.fine_thing`): `cut`, `gold`, `deep`, `blood`, `tint`, `nick`, `high` from its recipe; `near` and `iron`, cm
to the next part and to the next metal part; `touch`; `broad`, 1 for a blade of 8 cm and more; and `run`, `round`, `girth` of what is long.

WHAT A MATERIAL ANSWERS lies on four nodes the bake finds by name: `clean colour`, `orm` (occlusion, roughness, metal), `wear`, `gilding`.
`as_the_game` draws the finished pictures at any condition with the formula of the game's material, `tools/weapon_wear.py`.
Centimetres.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import real_surfaces as rs  # noqa: E402
import weapon_wear  # noqa: E402

#: The same iron as the iron armour's (`player_iron_real.IRON`). The gold is a step browner than its `GOLD`, whose numbers looked lemon on a weapon.
IRON, GOLD, SILVER = (0.066, 0.061, 0.055), (0.285, 0.172, 0.074), (0.235, 0.226, 0.205)
CUT_DARK, SOOT, OLD_BLOOD = (0.022, 0.0145, 0.0075), (0.011, 0.0095, 0.008), (0.030, 0.0042, 0.003)
#: The edge a whetstone has just bared, the one bright place of a weapon.
BARED = (0.60, 0.59, 0.57)
GLOWS = (0.95, 0.20, 0.022)           # what still glows in the cracks of a coal

LOOKS = {
    "blade": rs.Look("Metal063", "steel", tone=(0.185, 0.180, 0.172), keep=0.15, depth=0.0015, rough=(0.20, 1.0), turn=False, size=0.5),
    "iron": rs.Look("Metal046B", "steel", tone=IRON, keep=0.25, depth=0.010, rough=(0.04, 1.0), size=0.7),
    "black": rs.Look("Metal046B", "steel", tone=(0.040, 0.037, 0.034), keep=0.25, depth=0.010, rough=(0.10, 1.0), size=0.7),
    "leather": rs.Look("Leather014", "leather", tone=(0.030, 0.0175, 0.0105), keep=0.30, depth=0.018, rough=(0.0, 1.0)),
    "red leather": rs.Look("Leather014", "leather", tone=(0.045, 0.0095, 0.0065), keep=0.20, depth=0.018, rough=(0.0, 1.0)),
    "hide": rs.Look("fabric_leather_02", "leather", tone=(0.021, 0.0150, 0.0110), keep=0.20, depth=0.05, rough=(-0.04, 1.0)),
    "strap": rs.Look("brown_leather", "leather", tone=(0.026, 0.0165, 0.0105), keep=0.35, depth=0.022, rough=(0.02, 1.0), size=0.55),
    "wood": rs.Look("Wood060", "leather", tone=(0.046, 0.0275, 0.0160), keep=0.30, depth=0.022, rough=(-0.10, 1.0)),
    "black wood": rs.Look("Wood062", "leather", tone=(0.022, 0.0180, 0.0150), keep=0.25, depth=0.022, rough=(0.0, 1.0)),
    "bone": rs.Look("Wood062", "leather", tone=(0.30, 0.235, 0.150), keep=0.05, depth=0.02, rough=(-0.08, 0.9), size=0.4),
    "horn": rs.Look("Wood062", "leather", tone=(0.050, 0.038, 0.026), keep=0.10, depth=0.02, rough=(-0.16, 0.9), size=0.4),
    "linen": rs.Look("hessian_230", "cloth", tone=(0.105, 0.085, 0.060), keep=0.15, depth=0.05, turn=False),
    "stone": rs.Look("Metal063", "stone", tone=(0.017, 0.0165, 0.018), keep=0.05, depth=0.006, rough=(0.24, 1.0), size=0.5),
    "ember": rs.Look("Metal046B", "stone", tone=(0.020, 0.018, 0.017), keep=0.05, depth=0.05, rough=(0.25, 1.0), size=0.5),
    "glass": rs.Look("Metal063", "stone", tone=(0.040, 0.034, 0.016), keep=0.05, depth=0.001, rough=(-0.02, 0.6), size=1.0),
}
METALS = ("blade", "iron", "black", "gold", "silver", "bronze")
WOODS = ("wood", "black wood")
ALLOYS = {"gold": GOLD, "bronze": GOLD, "silver": SILVER}              # a weapon's bronze is its gold
ALONG = (*WOODS, "bone", "horn", "leather", "red leather")           # laid along the part where the part says how it runs


def metal(look: str) -> bool:
    return look.partition(":")[0] in METALS


def surface(look: str, has: frozenset, looks=LOOKS, alloys=ALLOYS, along=ALONG, smoothest: float = 0.30):
    """The material of a fine part. `has`: which of its numbers a part tells. "blade:silver" has silver where its mask says gold. `looks`, `alloys`, `along`:
    another table of materials (the small pieces' in `small_surface.py`); `smoothest`: no place is smoother than this."""
    look, _, inlay = look.partition(":")
    gilded = alloys.get(look)          # a gilt part is gilt iron, as on the armour: its gold can be lost
    laid_in = alloys["silver"] if inlay == "silver" or look == "silver" else alloys["gold"]
    look = "iron" if gilded else look
    how = looks[look]
    lay = (lambda n, tile: rs.Run(n, tile)) if look in along and "run" in has else None
    material = rs.surface(look, how, 1.0, edge=0.14, hollow=1.0, dust=None, lay=lay)
    n = rs.Nodes(material)
    nodes = n.tree.nodes
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    came = lambda socket: socket.links[0].from_socket if socket.links else socket.default_value  # noqa: E731
    value = lambda word, without=0.0: n.new("Attribute", attribute_name=word).outputs["Fac"] if word in has else without  # noqa: E731
    clean, rough, shiny, wear = nodes["clean colour"].inputs[6], nodes["clean rough"].inputs[2], nodes["clean metal"].inputs[2], nodes["wear"]
    colour, dull, shine, height = came(clean), came(rough), came(shiny), n.math("MULTIPLY", came(nodes["height"].inputs[2]), how.depth)
    rubbed, dirty, broken = (came(socket) for socket in wear.inputs[:3])
    less = lambda a, k: n.math("SUBTRACT", 1.0, n.math("MULTIPLY", a, k))  # noqa: E731
    most = lambda *of: of[0] if len(of) == 1 else n.math("MAXIMUM", of[0], most(*of[1:]))  # noqa: E731
    photo = lambda name, what, size, seed: n.light_of(rs.Laid(n, (rs.TILE[name] * size,) * 2, False, "panel", seed).read(rs.files(name)[what]))  # noqa: E731
    stain = n.math("MULTIPLY", n.math("SUBTRACT", photo("Metal053C", "rough", 0.8, 9.0), 0.30), 1.75, clamp=True)          # large irregular stains: 0.13 in a tenth of the places, 0.45 in the middle, 0.95 in a tenth
    uneven = n.math("SUBTRACT", stain, 0.45)
    cut, deep, touch, blood, tint, high, broad = (value(word) for word in ("cut", "deep", "touch", "blood", "tint", "high", "broad"))
    joint = n.math("SUBTRACT", 1.0, n.step(value("near", 9.0), 0.05, 1.3))            # where another part begins: dirt and water stay there
    shade = n.new("AmbientOcclusion", samples=8)
    n.put(shade.inputs["Distance"], 0.8)
    shut = n.math("SUBTRACT", 1.0, n.step(shade.outputs["AO"], 0.40, 0.95))

    if look in METALS:
        # STEEL: uneven in large stains, pitted in clusters where nobody could polish, scratched along by the whetstone and across by blows
        bright = look == "blade"
        brushed = rs.Laid(n, (9.0, 1.5 * rs.TILE["Metal054A"]), False, "panel", 6.0)        # drawn out along the blade: the whetstone's lines
        lines = n.math("SUBTRACT", n.math("DIVIDE", n.light_of(brushed.read(rs.files("Metal054A")["colour"], False)), rs.mean_light(rs.files("Metal054A")["colour"])), 1.0)
        if "broad" in has:                # ON A BROAD BLADE the whetstone's lines read as the grain of a grey board: it is ground finer, and its one reflection lies quiet
            lines, uneven = n.math("MULTIPLY", lines, less(broad, 0.6)), n.math("MULTIPLY", uneven, less(broad, 0.2))
            colour = n.vector("SCALE", colour, scale=less(broad, 0.3))   # else it is polished up to the brightest there is, and white as paper all over
        pit = n.math("SUBTRACT", 1.0, n.step(photo("Metal054A", "height", 0.26, 3.0), 0.43, 0.488))
        pit = n.math("MULTIPLY", pit, n.step(n.math("ADD", stain, n.math("MULTIPLY", most(shut, joint, deep), 0.3)), 0.40, 0.62))
        fine = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.step(n.math("SUBTRACT", photo("Metal063", "height", 0.3, 8.0), 0.0), 0.60, 0.79)), n.step(stain, 0.34, 0.60))
        pit = most(pit, n.math("MULTIPLY", fine, 0.8))
        scratch = n.step(n.math("SUBTRACT", 0.375, photo("Metal038", "rough", 0.42, 4.0)), 0.02, 0.10)
        colour = n.vector("SCALE", colour, scale=n.math("ADD", n.math("ADD", 0.86, n.math("SUBTRACT", 0.143, n.math("MULTIPLY", uneven, 0.26))), n.math("MULTIPLY", lines, 3.0 if bright else 1.0)))
        dull = n.math("ADD", n.math("ADD", dull, n.math("MULTIPLY", uneven, 0.16)), n.math("MULTIPLY", lines, -2.0 if bright else -0.8))
        colour, dull = n.mix(n.math("MULTIPLY", scratch, 0.10), colour, (0.24, 0.23, 0.215)), n.math("SUBTRACT", dull, n.math("MULTIPLY", scratch, 0.10))
        # a pit is there in a pristine one too, oiled and hardly seen; what fills it is wear
        colour, dull = n.mix(n.math("MULTIPLY", pit, 0.08), colour, (0.020, 0.0175, 0.0155)), n.math("ADD", dull, n.math("MULTIPLY", pit, 0.04))
        height = n.math("SUBTRACT", height, n.math("ADD", n.math("MULTIPLY", pit, 0.006), n.math("MULTIPLY", scratch, 0.004)))
        worn = n.math("MULTIPLY", n.math("MULTIPLY", came(wear.inputs[0]), 0.8 if not bright else 0.3), n.math("SUBTRACT", 1.0, cut))
        colour, dull = n.mix(worn, colour, (0.24, 0.232, 0.216)), n.math("SUBTRACT", dull, n.math("MULTIPLY", worn, 0.16))         # a ridge that cloth and hands rub is never black
        if "cut" in has:
            cut = n.math("MULTIPLY", cut, n.math("ADD", 0.90, n.math("MULTIPLY", lines, 2.0)), clamp=True)
            colour, dull = n.mix(cut, colour, BARED), n.blend(cut, dull, 0.30)
    elif how.kind == "stone":
        shine = 0.0
        colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.7, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.6)))
        dull = n.math("ADD", dull, n.math("MULTIPLY", uneven, 0.4))
        colour = n.mix(n.math("MULTIPLY", rubbed, 0.5), colour, tuple(3.5 * c for c in how.tone))
        if look == "ember":
            colour = n.mix(n.math("MULTIPLY", deep, n.math("ADD", 0.35, stain), clamp=True), colour, GLOWS)
        broken, rubbed = 0.0, n.math("MULTIPLY", rubbed, 0.5)
    else:
        # WHAT IS SOFT: darker and smoother where hands are, black where iron sits on it, its own photo everywhere
        clean_photo = colour
        iron = n.math("SUBTRACT", 1.0, n.step(value("iron", 9.0), 0.1, 2.6 if look in WOODS else 0.8))
        # the photo's own light and dark once more: in a picture of 10 to 20 dots a centimetre its scratches and grain are half lost
        tone = 0.2126 * how.tone[0] + 0.7152 * how.tone[1] + 0.0722 * how.tone[2]
        colour = n.vector("SCALE", colour, scale=n.math("POWER", n.math("DIVIDE", n.light_of(colour), tone), 0.9 if how.kind == "leather" else 0.4))
        colour = n.vector("SCALE", colour, scale=n.math("MINIMUM", 1.0, n.math("DIVIDE", 2.6 * tone, n.math("MAXIMUM", n.light_of(colour), 0.0001))))      # no white sparks
        colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.84, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.30)))
        colour = n.vector("SCALE", colour, scale=n.math("MULTIPLY", less(touch, 0.22), less(iron, 0.62)))
        dull = n.math("ADD", dull, n.math("MULTIPLY", uneven, 0.16))
        dull = n.math("SUBTRACT", dull, n.math("MULTIPLY", touch, 0.20 if look in WOODS else 0.14))
        if "tint" in has:
            colour = n.vector("SCALE", colour, scale=n.math("ADD", 1.0, n.math("MULTIPLY", tint, 0.5)))
        if "high" in has:                               # the turns of a strap and the ridges under it are rubbed red-brown
            colour = n.vector("SCALE", colour, scale=n.math("ADD", 1.0, n.math("MULTIPLY", high, 0.55)))
            dull = n.math("SUBTRACT", dull, n.math("MULTIPLY", high, 0.07))

        pores = n.math("SUBTRACT", 1.0, n.step(came(nodes["height"].inputs[2]), 0.18, 0.5))
        if look in WOODS:                               # dry wood splits along its grain, greys, and is pale where it is knocked
            broken = n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", pores, 0.9), n.math("MULTIPLY", stain, 0.5)), n.math("ADD", 0.25, n.math("MULTIPLY", most(joint, deep), 0.6)), clamp=True)
            rubbed = n.math("MULTIPLY", most(n.math("MULTIPLY", rubbed, 0.75), n.math("ADD", 0.30, n.math("MULTIPLY", stain, 0.38))), less(touch, 0.4))          # no steeper than the stains: a border of its own looks like flaking paint
        else:                                           # hide is rubbed on what stands out and along an edge, and its middle only late
            grain = n.math("SUBTRACT", n.math("DIVIDE", n.light_of(clean_photo), tone), 1.0)
            rubbed = n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", most(high, n.math("MULTIPLY", joint, 0.5)), 0.55), n.math("ADD", n.math("MULTIPLY", grain, 0.35), n.math("MULTIPLY", uneven, 0.28))), 1.0, clamp=True)
            broken = most(n.math("MULTIPLY", broken, 0.9), n.math("MULTIPLY", most(joint, deep), n.math("ADD", 0.25, n.math("MULTIPLY", stain, 0.8))))

    gilt = 0.0
    if gilded or "gold" in has:
        leaf = rs.files("Metal048C")
        laid = rs.Laid(n, (rs.TILE["Metal048C"] * 0.6,) * 2, True, "panel", 2.0)
        bright = n.math("DIVIDE", n.light_of(laid.read(leaf["colour"], False)), rs.mean_light(leaf["colour"]))
        dots = n.math("SUBTRACT", 1.0, n.step(photo("Metal054A", "height", 0.3, 12.0), 0.46, 0.490))
        line = most(deep, n.math("MULTIPLY", shut, 0.8), n.math("MULTIPLY", dots, 0.12))
        own = n.vector("SCALE", gilded or laid_in, scale=n.math("MULTIPLY", n.math("POWER", bright, 1.6), n.math("ADD", 0.74, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.42))))
        own = n.mix(n.math("MULTIPLY", line, 0.88), own, CUT_DARK)
        flat = n.math("ADD", 0.45, n.math("ADD", n.math("MULTIPLY", n.light_of(laid.read(leaf["rough"])), 0.45), n.math("MULTIPLY", uneven, 0.14)))
        flat = n.math("SUBTRACT", n.math("ADD", flat, n.math("MULTIPLY", line, 0.25)), n.math("MULTIPLY", came(wear.inputs[0]), 0.10))
        gilt = 1.0 if gilded else n.step(value("gold"), 0.35, 0.65)
        colour, dull, shine = n.mix(gilt, colour, own), n.blend(gilt, dull, flat), n.blend(gilt, shine, 0.94)
    if "deep" in has and look != "ember":               # what is sunk is black and dull; on gold that is in the gold already
        sunk = n.math("MULTIPLY", deep, n.math("SUBTRACT", 1.0, gilt))
        colour, dull = n.mix(n.math("MULTIPLY", sunk, 0.85), colour, SOOT), n.blend(n.math("MULTIPLY", sunk, 0.8), dull, 0.85)
        if look in METALS:
            shine = n.blend(sunk, shine, 0.5)
    black = most(shut, n.math("MULTIPLY", joint, 0.8))
    colour, dull = n.vector("SCALE", colour, scale=less(black, 0.55)), n.math("ADD", dull, n.math("MULTIPLY", black, 0.15))

    if look in METALS:
        # HOW EARLY: rust begins where water stays and eats outward; gold goes from what stands out; an edge chips
        water = most(shut, joint, n.math("MULTIPLY", deep, 0.8))
        grit = n.math("SUBTRACT", 1.0, photo("Metal053C", "metal", 0.42, 5.0))
        broken = n.math("SUBTRACT", n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", grit, 0.62), n.math("MULTIPLY", stain, 0.34)), n.math("ADD", 0.34, n.math("MULTIPLY", water, 0.66))), 0.10, clamp=True)
        rubbed = most(n.math("MULTIPLY", rubbed, 0.9), n.math("MULTIPLY", scratch, 0.80))
        dirty = most(n.math("MULTIPLY", dirty, 0.55), n.math("MULTIPLY", pit, 0.78), n.math("MULTIPLY", n.step(stain, 0.45, 1.0), 0.72), n.math("MULTIPLY", water, n.math("ADD", 0.25, n.math("MULTIPLY", stain, 0.6))))
    if gilt != 0.0:
        gone = n.math("ADD", n.math("ADD", 0.16, n.math("MULTIPLY", stain, 0.54)), n.math("MULTIPLY", came(wear.inputs[0]), 0.45))
        gone = n.math("MULTIPLY", gone, less(deep, 0.3), clamp=True)
        rubbed, broken = n.blend(gilt, rubbed, gone), n.blend(n.math("MULTIPLY", gilt, 0.45), broken, 0.0)
    if "nick" in has:
        nick = value("nick")
        dirty, rubbed = most(dirty, nick), n.math("MULTIPLY", rubbed, n.math("SUBTRACT", 1.0, nick))
    if "blood" in has:
        wet = n.math("MULTIPLY", blood, n.step(stain, 0.30, 0.55), clamp=True)
        colour, shine, dull = n.mix(wet, colour, OLD_BLOOD), n.math("MULTIPLY", shine, n.math("SUBTRACT", 1.0, wet)), n.math("SUBTRACT", dull, n.math("MULTIPLY", wet, 0.08))
    dull = n.math("MAXIMUM", n.math("MINIMUM", dull, 0.95), 0.16 if look == "glass" else smoothest)

    for socket, what in ((clean, colour), (rough, dull), (shiny, shine), *zip(wear.inputs, (rubbed, dirty, broken), strict=False)):
        n.put(socket, what)
    bump = n.new("Bump")
    for word, what in (("Height", height), ("Distance", 1.0), ("Strength", 1.0)):
        n.put(bump.inputs[word], what)
    n.put(skin.inputs["Normal"], bump.outputs[0])
    for name, parts in (("orm", (shade.outputs["AO"], nodes["clean rough"].outputs[0], nodes["clean metal"].outputs[0])), ("gilding", (gilt,) * 3)):
        join = n.new("CombineColor", name=name, label=name)
        for socket, what in zip(join.inputs, parts, strict=True):
            n.put(socket, what)
    n.new("Emission", name="glow", label="glow")
    return material


PASSES = {"colour": ("clean colour", 2), "orm": ("orm", 0), "wear": ("wear", 0), "gilding": ("gilding", 0)}


def bake_as(material, what: str) -> None:
    """Turns a fine part's material to what is baked: one of `PASSES`, or `normal`."""
    tree = material.node_tree
    out = next(node for node in tree.nodes if node.type == "OUTPUT_MATERIAL").inputs["Surface"]
    if what == "normal":
        tree.links.new(next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED").outputs[0], out)
        return
    name, place = PASSES[what]
    tree.links.new(tree.nodes[name].outputs[place], tree.nodes["glow"].inputs[0])
    tree.links.new(tree.nodes["glow"].outputs[0], out)


class Sockets:
    """The arithmetic of `weapon_wear.laid_on` in Blender's nodes. A value is a number, three numbers or a socket; what has a colour in it is a colour."""

    def __init__(self, n):
        self.n = n

    def two(self, kind, a, b):
        colours = any(isinstance(one, tuple) or getattr(one, "type", "") in ("RGBA", "VECTOR") for one in (a, b))
        return (self.n.vector if colours else self.n.math)(kind, a, b)

    def add(self, a, b):
        return self.two("ADD", a, b)

    def minus(self, a, b):
        return self.two("SUBTRACT", a, b)

    def times(self, a, b):
        return self.two("MULTIPLY", a, b)

    def over(self, a, b):
        return self.two("DIVIDE", a, b)

    def least(self, a, b):
        return self.two("MINIMUM", a, b)

    def held(self, a):
        return self.n.math("ADD", a, 0.0, clamp=True)

    def between(self, a, b, share):
        return self.add(self.times(a, self.minus(1.0, share)), self.times(b, share))

    def triple(self, *three):
        return three

    def dot(self, a, b):
        return self.n.vector("DOT_PRODUCT", a, b)


def as_the_game(folder: pathlib.Path, name: str, state: float):
    """A material that reads a weapon's four pictures and lays the wear on as the game does: `weapon_wear.laid_on`."""
    import bpy

    material = bpy.data.materials.new(name)
    material.use_nodes = True
    n = rs.Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    at = n.new("UVMap").outputs[0]

    def channels(kind):
        node = n.new("TexImage", interpolation="Linear")
        node.image = bpy.data.images.load(str(folder / f"{name}_{kind}.png"), check_existing=True)
        node.image.colorspace_settings.name, node.image.alpha_mode = "Non-Color", "CHANNEL_PACKED"
        n.put(node.inputs[0], at)
        split = n.new("SeparateColor")
        n.put(split.inputs[0], node.outputs[0])
        return [*split.outputs[:3], node.outputs[1]]

    _, rough, shiny, _ = channels("orm")
    new, dull, shine = weapon_wear.laid_on(Sockets(n), n.picture(folder / f"{name}_colour.png", False, at), rough, shiny, channels("wear"), float(state))
    relief = channels("normal")
    up, bent = n.new("CombineColor"), n.new("NormalMap", space="TANGENT")
    for k, one_ in enumerate((relief[0], n.math("SUBTRACT", 1.0, relief[1]), relief[2])):
        n.put(up.inputs[k], one_)
    n.put(bent.inputs["Color"], up.outputs[0])
    for socket, value in (("Base Color", new), ("Roughness", dull), ("Metallic", shine), ("Normal", bent.outputs[0])):
        n.put(skin.inputs[socket], value)
    return material
