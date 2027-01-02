"""What the rings, necklaces and relics are made of: the weapons' own steel, gold, wood, leather and bone, laid on a thing that lies in a hand.

WHY: until 2027-01-02 every colour and scratch of the 18 small pieces came from formulas, and beside the new weapons and the new armour they looked like toys.
So the surface of a part is `weapon_surface.surface`, with its photographs, and the wear of a piece kept at `CONDITION` is laid on with the formula of the
weapons' pictures (`weapon_wear.laid_on`). What is otherwise:
  SOLID GOLD, SILVER AND BRONZE are not gilt iron: where they are rubbed they turn paler and smoother, and no iron comes out;
  TRUE SIZE: a recipe is 10 units high whatever it is, so cloth, hide and wood are drawn by `scale`, the centimetres of one unit;
  STONES, GLASS and PEARL, of which no free library has photographs, keep their formulas: dark, with the scratches of a photograph in their polish.
"""

from __future__ import annotations

import dataclasses
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import real_surfaces as rs  # noqa: E402
import weapon_surface as ws  # noqa: E402
import weapon_wear  # noqa: E402

CONDITION = 0.8                       # every picture of the bag, `weapon_surface.as_the_game`
Look = rs.Look

#: Solid metals: what is meant by gold, silver and bronze here. Old gold is browner than a new coin, bronze browner than gold.
ALLOYS = {"gold": (0.215, 0.120, 0.043), "silver": (0.175, 0.170, 0.160), "bronze": (0.125, 0.071, 0.033)}
#: What it has grown where nobody rubs it: gold brown, silver black, bronze a dark green brown.
GROWN = {"gold": (0.034, 0.018, 0.0075), "silver": (0.0165, 0.0160, 0.0165), "bronze": (0.022, 0.021, 0.0125)}
#: The same for what soaks dirt up: how much of it, and its colour.
SOAKED = {"bone": (0.80, (0.062, 0.036, 0.0165)), "linen": (0.55, (0.050, 0.035, 0.020)), "pages": (0.5, (0.060, 0.038, 0.018)), "horn": (0.7, (0.017, 0.011, 0.007)),
          "black stone": (0.55, (0.050, 0.044, 0.036))}                    # a carved stone gathers pale dust
#: How much smoother each is than the weapons' gilding, and what it sends back at a flat angle: white would be a mirror's, and an old ring is none.
POLISH = {"gold": 0.10, "silver": 0.20, "bronze": 0.08}
FLAT_ANGLE = {"gold": (0.46, 0.27, 0.15), "silver": (0.55, 0.55, 0.55), "bronze": (0.34, 0.22, 0.14), "iron": (0.5, 0.5, 0.5), "black steel": (0.5, 0.5, 0.5)}
#: What metal turns to where fingers and cloth rub it, times its own colour.
PALER = {"gold": (1.95, 2.10, 2.50), "silver": (1.9, 1.9, 1.9), "bronze": (1.8, 1.8, 1.7)}
#: Metals are drawn smaller than they are: a ring fills 240 dots, and a photograph of half a metre of steel has no scratch as fine as a ring's.
LOOKS = {
    "iron": ws.LOOKS["iron"],
    "black steel": dataclasses.replace(ws.LOOKS["black"], tone=(0.050, 0.047, 0.045)),
    "leather": ws.LOOKS["leather"],
    "cord": Look("Leather037", "leather", tone=(0.040, 0.0275, 0.0175), keep=0.10, depth=0.012, rough=(0.10, 1.0)),
    "wood": dataclasses.replace(ws.LOOKS["wood"], tone=(0.040, 0.0235, 0.0140), depth=0.035),
    "bone": Look("Leather039", "leather", tone=(0.265, 0.205, 0.128), keep=0.10, depth=0.030, rough=(-0.10, 1.0), size=0.8),        # wood's grain made a skull look carved of a board
    "horn": Look("Leather039", "cloth", tone=(0.072, 0.052, 0.032), keep=0.10, depth=0.015, rough=(-0.18, 1.0), size=0.8),
    "linen": Look("rough_linen", "cloth", tone=(0.185, 0.150, 0.102), keep=0.20, depth=0.05, turn=False),
    "sacking": Look("hessian_230", "cloth", tone=(0.150, 0.115, 0.073), keep=0.30, depth=0.10, turn=False, size=0.8),
    "straw": Look("Wood060", "cloth", tone=(0.190, 0.125, 0.050), keep=0.20, depth=0.008, rough=(-0.05, 1.0), size=1.0),
    "hair": Look("Wood062", "cloth", tone=(0.020, 0.0135, 0.0095), keep=0.10, depth=0.004, rough=(-0.10, 0.9), size=0.4),
    "vane": Look("Wood062", "cloth", tone=(0.046, 0.040, 0.035), keep=0.10, depth=0.004, rough=(0.0, 0.9), size=0.4),
    "brown vane": Look("Wood062", "cloth", tone=(0.105, 0.070, 0.042), keep=0.10, depth=0.004, rough=(0.0, 0.9), size=0.4),
    "quill": Look("Wood062", "cloth", tone=(0.20, 0.155, 0.095), keep=0.10, depth=0.006, rough=(-0.10, 0.9), size=0.4),
    "pages": Look("rough_linen", "cloth", tone=(0.215, 0.165, 0.100), keep=0.15, depth=0.01, turn=False),
    "velvet": Look("scuba_suede", "cloth", tone=(0.075, 0.0100, 0.0080), keep=0.05, depth=0.02),
    "cork": Look("scuba_suede", "leather", tone=(0.115, 0.070, 0.038), keep=0.20, depth=0.05),
    "black stone": dataclasses.replace(ws.LOOKS["stone"], tone=(0.0200, 0.0190, 0.0185), depth=0.03, rough=(0.16, 1.0)),
    "onyx": dataclasses.replace(ws.LOOKS["stone"], tone=(0.0085, 0.0085, 0.0095), depth=0.003, rough=(-0.14, 0.9), size=0.8),
    "lapis": dataclasses.replace(ws.LOOKS["stone"], tone=(0.0105, 0.0215, 0.0820), depth=0.003, rough=(-0.12, 0.9), size=0.5),
}
ALONG = ("wood", "horn", "leather", "cord", "straw", "hair", "quill")
STRUCTURED = ("cloth", "leather")     # the kinds whose threads, grain and pores have a size the eye knows
SMOOTHEST = {"onyx": 0.14, "lapis": 0.16}


def surface(look: str, masks: tuple, scale: float):
    """A part's material as its picture shows it, at `CONDITION`. `scale`: how many cm one unit of the recipe is."""
    how = {key: dataclasses.replace(one, size=one.size / scale) if one.kind in STRUCTURED else one for key, one in LOOKS.items()}
    material = ws.surface(look, frozenset(masks), how, ALLOYS, ALONG, SMOOTHEST.get(look, 0.30))
    n = rs.Nodes(material)
    nodes = n.tree.nodes
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    came = lambda socket: socket.links[0].from_socket if socket.links else socket.default_value  # noqa: E731
    colour, rough, metal = nodes["clean colour"].outputs[2], nodes["clean rough"].outputs[0], nodes["clean metal"].outputs[0]
    rubbed, dirty, broken = (came(socket) for socket in nodes["wear"].inputs[:3])
    gilt = came(nodes["gilding"].inputs[0])
    none = lambda a: n.math("SUBTRACT", 1.0, a)  # noqa: E731
    if look in ALLOYS or look in SOAKED or "gold" in masks:
        # GROWN DARK in every corner and, in stains, on the open face: what makes gold look old is how little of it is clean
        corner = n.new("AmbientOcclusion", samples=12)
        n.put(corner.inputs["Distance"], 0.70)
        stain = n.light_of(rs.Laid(n, (26.0, 26.0), True, "panel", 9.0).read(rs.files("Metal053C")["rough"]))
        old = n.math("ADD", n.math("SUBTRACT", 1.0, n.step(corner.outputs["AO"], 0.40, 1.0)), n.math("MULTIPLY", n.step(stain, 0.40, 0.95), 0.60))
        if look in SOAKED:
            much, brown = SOAKED[look]
            soaked = n.math("MULTIPLY", n.math("MULTIPLY", old, 1.0, clamp=True), n.math("MULTIPLY", none(gilt), much))
            colour, rough = n.mix(soaked, colour, brown), n.math("ADD", rough, n.math("MULTIPLY", soaked, 0.25))
        old = n.math("MULTIPLY", n.math("MULTIPLY", old, 0.72 if look == "silver" else 0.9, clamp=True), gilt)        # its wires stay grey over the black
        colour = n.mix(old, colour, GROWN.get(look, GROWN["gold"]))
        rough = n.math("ADD", rough, n.math("MULTIPLY", old, 0.22))
        worn = n.math("MULTIPLY", n.math("MULTIPLY", n.step(rubbed, 0.42, 0.95), none(n.math("MULTIPLY", old, 0.7))), gilt)
        pale = PALER.get(look, PALER["gold"])
        colour = n.vector("MULTIPLY", colour, n.mix(worn, (1.0, 1.0, 1.0), tuple(c / 2 for c in pale)))
        colour = n.vector("SCALE", colour, scale=n.math("ADD", 1.0, worn))                       # a mix holds no number above 1
        rough = n.math("SUBTRACT", rough, n.math("ADD", n.math("MULTIPLY", gilt, POLISH.get(look, 0.06)), n.math("MULTIPLY", worn, 0.20)))
        rubbed, broken = n.math("MULTIPLY", rubbed, none(gilt)), n.math("MULTIPLY", broken, none(gilt))
    if look == "lapis":                                                 # pale veins in it, and grains of fool's gold
        photo = lambda name, what, tile: n.light_of(rs.Laid(n, (tile, tile), True, "panel", 2.0).read(rs.files(name)[what]))  # noqa: E731
        vein = n.math("MULTIPLY", n.step(photo("Metal053C", "rough", 22.0), 0.50, 0.90), 0.55)
        fleck = n.math("SUBTRACT", 1.0, n.step(photo("Metal054A", "height", 7.0), 0.43, 0.47))
        colour, rough = n.mix(vein, colour, (0.060, 0.072, 0.105)), n.math("ADD", rough, n.math("MULTIPLY", vein, 0.3))
        colour = n.mix(n.math("MULTIPLY", fleck, 0.8), colour, (0.190, 0.130, 0.055))
    new, dull, shine = weapon_wear.laid_on(ws.Sockets(n), colour, rough, metal, (rubbed, dirty, broken, none(gilt)), CONDITION)
    for socket, value in (("Base Color", new), ("Roughness", dull), ("Metallic", shine)):
        n.put(skin.inputs[socket], value)
    if look in FLAT_ANGLE:
        n.put(skin.inputs["Specular Tint"], FLAT_ANGLE[look])
    return material


def scuffed(n, low: float, high: float):
    """The roughness of polished stone or glass: smooth, with the fine lines of use in it. `n`: `rs.Nodes`."""
    laid = rs.Laid(n, (9.0, 9.0), False, "panel", 4.0)
    return n.math("ADD", low, n.math("MULTIPLY", n.step(n.light_of(laid.read(rs.files("Metal038")["rough"])), 0.25, 0.50), high - low))
