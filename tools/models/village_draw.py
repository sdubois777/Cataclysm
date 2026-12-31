"""Death's silent village: a whole floor of `village_plan.py`, drawn with the game's pieces and with the pictures that come again. Blender.

    blender --background --python tools/models/village_draw.py -- <pictures> <out folder> <seed> <floor> <outline> [top=1400] [views=<seed of the choice>:<how many>] [see=<scene>,<scene>] [whole=<points wide>] [samples=40]

WHAT THE GAME WILL GET, and nothing finer: the pieces of `village_pieces.py`, each set down where the plan says, turned and mixed; the land of
`village_land.py`; and on every surface a picture of `village_bake.py` in place of the look sample's formulas. A piece's points carry its own
tone, and frost lies on what looks up, by one picture of 8 m. THE GROUND IS DECEMBER'S: about half brown dead earth and half frost, in
patches of 2 to 6 m with soft torn rims, by the picture `which` read at four sizes; frost lies behind what stands and in the hollows, and
is gone where feet wore it off, under the eaves, on fresh earth and round what burnt. It carries in its points where mud lies before a
door, where it is dug, where it is worn, where frost gathers and where none falls, and where the road and the side tracks run (in the
game: one small picture of the floor). THE MOON stands 38 degrees over the horizon here.

`top` draws the floor from straight above. `views` draws it from the game's camera at places chosen BY CHANCE among the walked cells, the
seed of the choice named, and prints for each view its triangles and the two numbers of `village_measure.py`. `see` draws the first scene
of each name that the floor (or its part) has, the player before it: for looking at a piece, never for a sheet. `whole` draws the whole
floor from where December's first picture looks at its village. `lit=0` draws a floor that does
not have the dungeon's one lit window. `part=76` draws only the part of the floor so many metres a side that holds the chapel, a place for a fight, the road and the most islands, with
what stands up to 26 m round it for its shadow; views and readings are then chosen among its cells. `things=6` and `moon=27` try a
floor with things to go round so many metres apart and the moon so many degrees high; use them with `rough=1`.
"""

from __future__ import annotations

import json
import pathlib
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, str(pathlib.Path(__file__).parent))

import blender_kit as kit  # noqa: E402
import village_land as vl  # noqa: E402
import village_looks as looks  # noqa: E402
import village_measure as vm  # noqa: E402
import village_parts as parts  # noqa: E402
import village_pieces as pieces  # noqa: E402
import village_plan as vp  # noqa: E402
import village_scene as scene  # noqa: E402
import village_surfaces as surfaces  # noqa: E402

#: Which picture each look of a piece is drawn with, and how much frost lies on it where it looks up
PICTURE = {"wood": ("boards", 0.40), "roof": ("shakes", 0.62), "coffin": ("coffin", 0.22), "stone": ("field_stone", 0.20), "mortar": ("chapel_stone", 0.0),
           "grave": ("grave_stone", 0.15), "bark": ("bark", 0.22), "thorn": ("bark", 0.30), "rope": ("cloth", 0.0), "linen": ("cloth", 0.0), "bone": ("bone", 0.0),
           "clod": ("dug", 0.0)}
#: Looks that are one colour: colour, roughness, how much it is metal
PLAIN = {"iron": ((0.050, 0.037, 0.028), 0.8, 0.5), "dark": ((0.003, 0.003, 0.004), 0.2, 0.0), "ware": ((0.140, 0.118, 0.094), 0.75, 0.0), "root": ((0.060, 0.043, 0.030), 0.9, 0.0),
         "carved": ((0.050, 0.048, 0.043), 0.95, 0.0), "leather": ((0.075, 0.046, 0.028), 0.65, 0.0)}
FROST = (0.300, 0.322, 0.345)
#: THE GROUND, as in December's pictures: brown dead earth (the picture `earth_b`) and frost (`earth_a`). WHERE the frost lies the
#: land says (`village_land.cold`: large connected areas that follow the land, above one half); between which values of that it
#: comes, and how much of the earth it covers where it is thickest: December's frost is grey and lets the earth through
SOFT, THICKEST = (0.415, 0.585), 0.90
#: THE EARTH IS BROWN-GREEN under this world's blue sky: so much of the bare earth's colour, and of the trodden earth's, is this dark
#: olive brown. Measured in a view beside December's: bare earth without it came out a fourth lighter and bluer than there.
OLIVE, EARTH_OLIVE, TRODDEN_OLIVE = (0.040, 0.034, 0.017), 0.38, 0.30
#: THE FROST'S RIM IS RAGGED: the size in cm at which the torn rim is read (lumps of 10 and of 2 cm), and by how much it and the
#: frost's own picture (lumps of half a metre) move the rim
SPECK, RAGGED = (400.0, 0.34), 0.26
#: ... AND BREAKS INTO MANY SMALL ISLANDS THERE, as December's: the picture `which` read so many cm wide, turned so (its lumps are
#: then 0.2 to 2 m), moves the rim by so much; three sizes and turns, or the picture is seen to come again along every rim. THE GRASS SHOWS THROUGH the frost: where the frost's own picture is thin, so much of it is left.
#: THE BARE EARTH IS NOT ONE BROWN: over so many cm, turned so, it is so much darker and lighter
ISLES, THROUGH, REGION = ((270.0, 0.9, 0.12), (430.0, 2.1, 0.12), (130.0, 4.0, 0.10)), 0.5, (2100.0, 0.7, (0.74, 1.16))
#: THE LANE'S CHURNED BAND is wet dark earth: its colour, how much of the ground it covers, and how rough it is (the ruts' ice with it:
#: smooth, it shone white in thin lines, and a band as smooth as 0.5 mirrored the sky and stood paler than the ground). THE RUTS lie in it so strongly
CHURNED, RUTS = ((0.0075, 0.0060, 0.0045), 0.72, 0.80), 0.75
#: STONE is not the brightest thing in a picture: its colour is so much of its picture's (dry wall and the chapel's, and the
#: graves' stones), beside a floor of 60 to 70 of 255 it then stands at 85 to 105
STONE_DARK = {"stone": 0.60, "mortar": 0.60, "grave": 0.60}
#: How much frost what stands gathers behind it; how much worn ground, bare eaves and fresh earth take away
LEE, WORN, DRY, FRESH = 0.12, 0.55, 0.50, 0.60
#: SOOT round the house that burnt: its colour, how much of the ground it covers where it lies, and how much frost it keeps off
SOOT = ((0.0065, 0.0062, 0.0064), 0.88, 0.80)
#: How rough a sheet of spilt water's ice is: as smooth as the pond's (`surfaces.ICE_ROUGH`) it mirrors the moon into the game's camera
#: as one white blot without anything in it, with the moon at 38 degrees and the camera looking down 60
SPILT_ICE_ROUGH = 0.45
#: THE WHOLE VILLAGE, as December's first picture looks at its own (`village_scene.py`, `eye` and `to`): from the place it looks at to the
#: THE WHOLE PICTURE OF STEP B7 is taken from as near as December's: so many metres from what it looks at, which lies so far along
#: the way from the village's gate to the chapel's door (December's camera stands 99 m from a place two thirds up its road; here
#: the churchyard lies behind the village, so it looks at the middle of the way)
WHOLE_NEAR = (99.4, 0.5)
#: camera, as a direction; how wide the picture is in degrees; how far before the floor's middle it looks, as a part of the floor's depth;
#: the picture's exposure against the game's views (a little darker: its middle is then still lighter than the middle of December's
#: whole picture, 75 to 82 of 255 against 63 to 69); how far the mist reaches past the land for it, in metres; and how much farther off
#: the camera stands than shows the walked ground from side to side at its middle, so that the houses at the rim are whole
WHOLE = ((-0.0975, -0.8849, 0.4555), 60.0, 0.17, -0.15, 900.0, 1.26)
#: THE MOON OF THIS WORLD stands lower than in the walled dungeons, on the same side: 38 degrees over the horizon, so that a house's
#: shadow is 1.3 times as long as the house is high. WHAT STANDS IN A SHADOW CAN STILL BE READ: the sky shines so much stronger than
#: in the walled dungeons and the moon so much weaker, and the lit ground stays as bright as there.
MOON_LOW, MOON_MORE, SKY_MORE = (0.362, -0.700, -0.616), 0.92, 1.7
#: A PIECE'S OWN TONE darkens and lightens its picture by so much; dead wood of a tree is one tone. CANDLES: watts, colour, cm above.
TONES, BARK_TONES, CANDLE = (0.62, 1.38), (0.90, 1.10), (150.0, (1.0, 0.60, 0.28), 24.0)
SHEETS = (-620, -520, -430, -345, -265, -190, -120, -55, 10, 80)



class Pictures:
    """The folder `village_bake.py` wrote."""

    def __init__(self, folder):
        self.folder, self.images = pathlib.Path(folder), {}
        told = json.loads((self.folder / "pictures.json").read_text())
        self.size, self.height = told["size_cm"], told["height_cm"]

    def image(self, name, colour=False):
        if name not in self.images:
            self.images[name] = bpy.data.images.load(str(self.folder / f"{name}.png"))
            self.images[name].colorspace_settings.name = "sRGB" if colour else "Non-Color"
        return self.images[name]

    def read(self, n, name, where, colour=False):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image, node.interpolation = self.image(name, colour), "Linear" if colour else "Cubic"
        n.tree.links.new(where, node.inputs["Vector"])
        return node.outputs["Color"]

    def surface(self, n, name, where):
        """A surface at a place on its picture: its colour, its roughness and its height in cm."""
        apart = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.tree.links.new(self.read(n, f"{name}_rough_height", where), apart.inputs[0])
        low, high = self.height[name]
        return self.read(n, f"{name}_colour", where, True), apart.outputs[0], third(n, apart.outputs[1], high - low, low)

    def shown(self, n, name, where):
        """The third number of a surface's second picture: on the road, where its own picture is shown."""
        apart = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.tree.links.new(self.read(n, f"{name}_rough_height", where), apart.inputs[0])
        return apart.outputs[2]


def third(n, a, b, c):
    node = n.tree.nodes.new("ShaderNodeMath")
    node.operation = "MULTIPLY_ADD"
    for k, v in enumerate((a, b, c)):
        n.put(node.inputs[k], v)
    return node.outputs[0]


def between(n, a, b, share):
    node = n.tree.nodes.new("ShaderNodeMix")
    node.data_type = "FLOAT"
    n.put(node.inputs[0], share)
    n.put(node.inputs[2], a)
    n.put(node.inputs[3], b)
    return node.outputs[0]


def over(n, under, upper, share):
    """One surface over another."""
    return n.mix(under[0], upper[0], share), between(n, under[1], upper[1], share), between(n, under[2], upper[2], share)


def by_place(n, size, turn=0.0):
    """A place on a picture `size` cm wide that comes again, by where a point lies in the world."""
    node = n.tree.nodes.new("ShaderNodeMapping")
    n.put(node.inputs["Vector"], looks.geometry(n, "Position"))
    n.put(node.inputs["Scale"], (1 / size[0], 1 / size[1], 1.0))
    n.put(node.inputs["Rotation"], (0.0, 0.0, turn))
    return node.outputs[0]


def red(n, colour):
    apart = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.tree.links.new(colour, apart.inputs[0])
    return apart.outputs[0]


def ground_look(pictures):
    """The land, walked or not: brown dead earth and frost in large areas with ragged rims, gone where feet went, under the eaves
    and on fresh earth; paths worn dark; mud before the doors; dug earth at the graves; the road."""
    n = kit.Nodes("village_ground")
    mud, fresh, on, pit, worn, lee, soot, ice, dry, cold, churn = (n.layer(k) for k in ("mud", "fresh", "on", "pit", "worn", "lee", "soot", "ice", "dry", "cold", "churn"))
    lane = n.tree.nodes.new("ShaderNodeUVMap")
    lane.uv_map = "lane"
    fine = red(n, pictures.read(n, "frost", by_place(n, (surfaces.MASKS["frost"][0],) * 2, 0.6)))
    # ITS RIM IS RAGGED: the picture `which`'s second number, lumps of 10 and of 2 cm, and the frost's own picture move the rim to
    # and fro by more than the rim is wide. The areas themselves are the land's.
    speck = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.tree.links.new(pictures.read(n, "which", by_place(n, (SPECK[0],) * 2, 1.7)), speck.inputs[0])
    much = n.math("ADD", cold, n.math("MULTIPLY", n.math("SUBTRACT", speck.outputs[1], 0.5), SPECK[1]))
    much = n.math("ADD", much, n.math("MULTIPLY", n.math("SUBTRACT", fine, 0.5), RAGGED))
    for size, turn, weight in ISLES:
        much = n.math("ADD", much, n.math("MULTIPLY", n.math("SUBTRACT", red(n, pictures.read(n, "which", by_place(n, (size,) * 2, turn))), 0.5), weight))
    much = n.math("ADD", much, n.math("MULTIPLY", lee, LEE))
    much = n.math("SUBTRACT", much, n.math("MULTIPLY", worn, WORN))
    much = n.math("SUBTRACT", much, n.math("MULTIPLY", soot, SOOT[2]))
    much = n.math("SUBTRACT", much, n.math("ADD", n.math("MULTIPLY", dry, DRY), n.math("MULTIPLY", fresh, FRESH)))
    frost = n.math("MULTIPLY", n.fit(much, *SOFT), n.math("MULTIPLY", n.fit(fine, 0.2, 0.8, THROUGH, 1.0), THICKEST))
    white = pictures.surface(n, "earth_a", by_place(n, pictures.size["earth_a"]))
    brown = pictures.surface(n, "earth_b", by_place(n, pictures.size["earth_b"], 0.47))
    region = n.tree.nodes.new("ShaderNodeVectorMath")
    region.operation = "SCALE"
    n.tree.links.new(n.mix(brown[0], OLIVE, EARTH_OLIVE), region.inputs[0])
    n.put(region.inputs["Scale"], n.fit(red(n, pictures.read(n, "which", by_place(n, (REGION[0],) * 2, REGION[1]))), 0.25, 0.75, *REGION[2]))
    earth = over(n, (region.outputs[0], brown[1], brown[2]), white, frost)
    wet = n.math("MAXIMUM", mud, n.math("MULTIPLY", worn, 0.75))
    trodden = pictures.surface(n, "trodden", by_place(n, pictures.size["trodden"], -0.31))
    earth = over(n, earth, (n.mix(trodden[0], OLIVE, TRODDEN_OLIVE), trodden[1], trodden[2]), wet)
    earth = over(n, earth, pictures.surface(n, "dug", by_place(n, pictures.size["dug"], 0.9)), n.math("MULTIPLY", fresh, 0.95))
    # THE ROAD'S OWN PICTURE lies only in its ruts and on their crumbled edges: between them the ground is the ground, trodden.
    colour, rough, high = over(n, earth, pictures.surface(n, "road", lane.outputs[0]), n.math("MULTIPLY", n.math("MULTIPLY", on, RUTS), pictures.shown(n, "road", lane.outputs[0])))
    # THE LANE IS A CHURNED BAND, darker and wetter than the ground beside it, and its ruts lie in it.
    colour, rough = n.mix(colour, CHURNED[0], n.math("MULTIPLY", churn, CHURNED[1])), between(n, rough, CHURNED[2], churn)
    colour, rough = n.mix(colour, SOOT[0], n.math("MULTIPLY", soot, SOOT[1])), between(n, rough, 0.95, soot)
    # A SHEET OF ICE where water was spilt: smooth and dark, with frost grown on it from its edge. The land's points give its place
    # softly, over a metre; its rim is where that passes one half, moved to and fro by the frost's picture.
    ice = n.fit(n.math("ADD", ice, n.math("MULTIPLY", n.math("SUBTRACT", fine, 0.5), 0.35)), 0.44, 0.56)
    colour = n.mix(colour, n.mix(surfaces.ICE_COLOUR, (0.150, 0.162, 0.175), n.math("MULTIPLY", fine, 0.55)), ice)
    rough, high = between(n, rough, between(n, SPILT_ICE_ROUGH, 0.7, fine), ice), n.math("MULTIPLY", high, n.math("SUBTRACT", 1.0, ice))
    colour = n.mix(colour, (0.0045, 0.0040, 0.0036), n.math("MULTIPLY", pit, 0.70))
    n.set(Base_Color=colour, Roughness=rough, Normal=n.bump(high, 2.0))
    return n.material


def piece_look(pictures, look):
    """A look of the pieces: its picture at each corner's own place, the piece's tone, and frost on what looks up."""
    name, most = PICTURE[look]
    n = kit.Nodes(f"village_{look}")
    place = n.tree.nodes.new("ShaderNodeUVMap")
    place.uv_map = "UVMap"
    colour, rough, high = pictures.surface(n, name, place.outputs[0])
    toned = n.tree.nodes.new("ShaderNodeVectorMath")
    toned.operation = "SCALE"
    n.tree.links.new(colour, toned.inputs[0])
    n.put(toned.inputs["Scale"], n.math("MULTIPLY", n.fit(n.layer("tone"), 0.0, 1.0, *(BARK_TONES if look == "bark" else TONES)), STONE_DARK.get(look, 1.0)))
    colour = toned.outputs[0]
    if most:
        up = n.tree.nodes.new("ShaderNodeSeparateXYZ")
        n.tree.links.new(looks.geometry(n, "Normal"), up.inputs[0])
        lies = n.math("MULTIPLY", n.fit(up.outputs[2], 0.25, 0.80), red(n, pictures.read(n, "frost", by_place(n, (surfaces.MASKS["frost"][0],) * 2))))
        colour = n.mix(colour, FROST, n.math("MULTIPLY", lies, most))
    n.set(Base_Color=colour, Roughness=rough, Normal=n.bump(high, 1.0))
    if look in vm.NOT_DRAWN_OF:
        # WHAT THE GAME DOES NOT DRAW NEAR ITS CAMERA: the camera sees none of it nearer than 5 m; its shadow falls all the same.
        far, ray = n.tree.nodes.new("ShaderNodeCameraData"), n.tree.nodes.new("ShaderNodeLightPath")
        n.set(Alpha=n.math("MAXIMUM", n.math("SUBTRACT", 1.0, ray.outputs["Is Camera Ray"]), n.fit(far.outputs["View Distance"], 100 * vm.NOT_DRAWN[0], 100 * vm.NOT_DRAWN[1])))
    return n.material


def ice_look(pictures):
    n = kit.Nodes("village_ice")
    frost = n.fit(red(n, pictures.read(n, "frost", by_place(n, (surfaces.MASKS["frost"][0],) * 2))), 0.25, 0.9)
    n.set(Base_Color=n.mix(surfaces.ICE_COLOUR, (0.150, 0.162, 0.175), n.math("MULTIPLY", frost, 0.7)), Roughness=between(n, surfaces.ICE_ROUGH, 0.7, frost))
    return n.material


def flame_look():
    n = kit.Nodes("village_flame")
    n.set(Base_Color=(1.0, 0.72, 0.36), Emission_Color=(1.0, 0.62, 0.26), Emission_Strength=14.0)
    return n.material


def print_look():
    """A mark of a foot: earth pressed dark, with a little depth from the picture of its height."""
    n = kit.Nodes("village_prints")
    deep, _, _ = scene.shown(n, scene.as_image("village_prints", scene.things.print_picture()), "UVMap")
    n.set(Base_Color=(0.014, 0.0125, 0.011), Roughness=0.9, Alpha=n.math("MULTIPLY", n.fit(deep, 0.02, 0.25), 0.62), Normal=n.bump(n.math("MULTIPLY", deep, -4.2), 1.0))
    return n.material


class Batch:
    """Many pieces of one look as one mesh."""

    def __init__(self):
        self.corners, self.faces, self.layers, self.places, self.count = [], [], {}, [], 0

    def add(self, corners, faces, places=None, **layers):
        self.corners.append(corners)
        self.faces.append(faces + self.count)
        self.count += len(corners)
        if places is not None:
            self.places.append(places)
        for name, values in layers.items():
            self.layers.setdefault(name, []).append(values)

    def mesh(self, name, material, sharp):
        thing = looks.fast_mesh(name, np.vstack(self.corners), np.vstack(self.faces), material, sharp, **{k: np.concatenate(v) for k, v in self.layers.items()})
        if self.places:
            places = np.vstack(self.places).reshape(-1, 2)
            if len(places) == len(thing.data.loops):
                thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", places.astype(np.float32).ravel())
            else:
                print(f"WARNING {name}: {len(places)} places for {len(thing.data.loops)} corners; drawn without its picture's places")
        return thing


def moved(corners, x, y, z, turn, size):
    """A piece's own points (cm) in the drawing, where right is the plan's y and away from the camera its x."""
    a = np.radians(turn)
    c, s = np.cos(a), np.sin(a)
    return np.c_[100 * y + size * (c * corners[:, 0] - s * corners[:, 1]), 100 * x + size * (s * corners[:, 0] + c * corners[:, 1]), 100 * z + size * corners[:, 2]].astype(np.float32)


def build(plan, ground, placed, grass, rubble, pictures):
    rng = np.random.default_rng([plan.seed, plan.floor, 9])
    # THE LAND, with a hole where an open grave has its own strip.
    axis = np.arange(vl.SIDE) * vl.STEP
    px, py = np.meshgrid(axis, axis, indexing="ij")
    i, j = (v.ravel() for v in np.meshgrid(np.arange(vl.SIDE - 1), np.arange(vl.SIDE - 1), indexing="ij"))
    whole = np.ones(len(i), bool)
    for x, y, opened, *_ in plan.graves:
        if opened:
            whole &= ~((np.abs((i + 0.5) * vl.STEP - x) < vp.STRIP[0] / 2) & (np.abs((j + 0.5) * vl.STEP - y) < vp.STRIP[1] / 2))
    i, j = i[whole], j[whole]
    faces = np.stack((i * vl.SIDE + j, i * vl.SIDE + j + 1, (i + 1) * vl.SIDE + j + 1, (i + 1) * vl.SIDE + j), 1)
    land = looks.fast_mesh("ground", np.c_[100 * py.ravel(), 100 * px.ravel(), 100 * ground.z.ravel()], faces, ground_look(pictures), 0, mud=ground.mud.ravel(), fresh=ground.fresh.ravel(), on=ground.lane[..., 2].ravel(), pit=np.clip((ground.fresh.ravel() - vl.SUNK_DARK) / (1 - vl.SUNK_DARK), 0, 1), worn=ground.worn.ravel(), lee=ground.lee.ravel(), soot=ground.soot.ravel(), ice=ground.ice.ravel(), dry=ground.dry.ravel(), cold=ground.cold.ravel(), churn=ground.lane[..., 4].ravel())
    lane = np.c_[ground.lane[..., 1].ravel() / (pictures.size["road"][0] / 100) + 0.5, ground.lane[..., 0].ravel() / (pictures.size["road"][1] / 100)]
    scene.laid(land, "lane", lane)

    # EVERY PIECE where the plan set it down.
    batches, strips, lamps = {}, Batch(), []
    for name, x, y, z, turn, size in placed:
        piece = pieces.piece(name)
        for look, (corners, faces, tone, laid) in piece.meshes.items():
            wide = pictures.size[PICTURE[look][0]] if look in PICTURE else (100.0, 100.0)
            # Each piece lies on another part of its picture.
            places = (laid + rng.uniform(0, wide, 2)) / wide if look != "prints" else laid
            batches.setdefault(look, Batch()).add(moved(corners, x, y, z, turn, size), faces, places, tone=tone)
        if piece.ground:
            corners, faces, fresh, deep = piece.ground
            # ... and has the frost, the mud and the dug earth of the land it lies in, read from the land at its own points.
            at = moved(corners, x, y, z, turn, size)
            here = at[:, [1, 0]] / 100
            fresh = np.maximum(fresh, vl.sample(ground.fresh, here, vl.STEP, 0))
            strips.add(at, faces, mud=vl.sample(ground.mud, here, vl.STEP, 0), fresh=fresh, on=0 * fresh, pit=deep, worn=vl.sample(ground.worn, here, vl.STEP, 0), lee=vl.sample(ground.lee, here, vl.STEP, 0), soot=0 * fresh, ice=0 * fresh, dry=0 * fresh, cold=vl.sample(ground.cold, here, vl.STEP, 0), churn=0 * fresh)
        if name == "candles":
            # TWO SMALL LIGHTS A FLOOR: the candles at the gate and at the stairs.
            light = bpy.data.lights.new("candles", "POINT")
            light.energy, light.color, light.shadow_soft_size = CANDLE[0] * 1e4, CANDLE[1], 4.0
            glow = bpy.data.objects.new("candles", light)
            glow.location = (100 * y, 100 * x, 100 * z + CANDLE[2])
            bpy.context.scene.collection.objects.link(glow)
        if piece.lamp is not None:
            lamps.append(moved(np.asarray(piece.lamp, float), x, y, z, turn, size))
    made = {"prints": print_look(), "flame": flame_look()}
    for look, batch in batches.items():
        if look not in made:
            made[look] = piece_look(pictures, look) if look in PICTURE else kit.plain(f"village_{look}", *PLAIN[look])
        thing = batch.mesh(look, made[look], 0 if look == "prints" else 45)
        thing.visible_shadow = look != "prints"
    if strips.count:
        strips.mesh("open graves", land.data.materials[0], 0)
    for spot in lamps:
        # THE ONE LIT WINDOW: a lamp in the room and one that throws the window's light on the ground before it.
        kit.lamp(Vector(spot[0]), Vector(spot[1]), 26, scene.WINDOW[0], (0.66, 0.82, 1.0))
        kit.lamp(Vector(spot[2]), Vector(spot[3]), 60, scene.WINDOW[1], (0.62, 0.80, 1.0))

    # TUFTS OF DEAD GRASS, ten triangles each.
    heap = parts.Heap()
    parts.light_grass(heap, rng, np.c_[100 * grass[:, 1], 100 * grass[:, 0], 100 * grass[:, 2] - 2], grass[:, 3], 11)
    corners, faces, tone = heap.all()
    looks.fast_mesh("grass", corners, faces, looks.dead_grass(), 0, tone=tone)
    # FINE STONES, December's, half in the earth.
    heap = parts.Heap()
    parts.rocks(heap, "stone", rng, np.c_[100 * rubble[:, 1], 100 * rubble[:, 0], 100 * rubble[:, 2] + 0.05 * rubble[:, 3]], rubble[:, 3], 4, 0.62, 13)
    corners, faces, tone = heap.all()
    looks.fast_mesh("stones", corners, faces, looks.stone("pebble", (0.050, 0.047, 0.042), (0.150, 0.143, 0.130)), 30, tone=tone)
    if plan.pond:
        x, y, r = plan.pond
        r += 1.5
        looks.fast_mesh("ice", np.array([(100 * (y - r), 100 * (x - r), 100 * vl.ICE), (100 * (y + r), 100 * (x - r), 100 * vl.ICE), (100 * (y + r), 100 * (x + r), 100 * vl.ICE), (100 * (y - r), 100 * (x + r), 100 * vl.ICE)]),
                        np.array([(0, 1, 2, 3)]), ice_look(pictures), 0)
    print(f"DRAWN {len(placed)} pieces, {sum(2 * sum(map(len, b.faces)) for b in batches.values()):,} triangles in them; ground {2 * len(i):,}; {len(grass)} tufts, {len(rubble)} fine stones")


def mist(plan, ground, reach=70.0):
    """As in the look sample: it lies where the land has broken off and in what lies lower than the walked ground, never on the walked
    ground itself; and in thin sheets among the graves of a group, where nobody walks. It reaches `reach` metres past the land: more
    for a picture of the whole village, which looks over the land's far side."""
    side = vp.CELLS * vp.CELL
    span = np.linspace(-70, side + 70, 200)
    if reach > 70:
        span = np.r_[np.linspace(-reach, -70, 9)[:-1], span, np.linspace(side + 70, side + reach, 9)[1:]]
    n = len(span)
    q = np.stack(np.meshgrid(span, span, indexing="ij"), -1)
    inside = ((q >= 0) & (q <= side)).all(-1)
    low = np.where(inside, ground.high(np.clip(q, 0, side)), -vl.BRINK)
    k = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
    faces = np.stack((k, k + 1, k + n + 1, k + n), 1)

    def sheet(material, x, y, z, edge):
        thing = looks.fast_mesh("mist", np.c_[100 * y.ravel(), 100 * x.ravel(), z.ravel()], faces, material, 0, edge=edge.ravel(), lit=np.zeros(edge.size))
        thing.visible_shadow = False

    for number, up in enumerate(SHEETS):
        material = looks.smoke(f"deep_mist_{number}", 0.36, tuple(np.array((0.052, 0.059, 0.067)) * (1 + 0.05 * number)), 1500, 5.0 * number, 1.0, (0.26, 0.62))
        # A SHEET IS THERE only where the land lies 0.85 m and more below it: so none lies on walked ground.
        sheet(material, q[..., 0], q[..., 1], up + 60 * vp.noise(q, 14, number), np.clip((up / 100 - 0.85 - low) / 1.6, 0, 1))
    rng = np.random.default_rng([plan.seed, plan.floor, 11])
    shut = np.array([(x, y) for x, y, opened, *_ in plan.graves if not opened])
    s, t = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
    for number, (x, y) in enumerate(shut[rng.choice(len(shut), min(8, len(shut)), replace=False)]):
        for layer, up in enumerate((26, 62)):
            p = np.stack((x + 8 * s, y + 16 * t), -1)
            material = looks.smoke(f"low_mist_{number}_{layer}", 0.12, (0.080, 0.090, 0.102), 420, 3.0 * number + layer, 1.0, (0.40, 0.72))
            edge = np.clip(1 - np.hypot(s, t), 0, 1) ** 0.8 * (1 - vl.sample(ground.open, np.clip(p, 0, side), vl.STEP, 0.0))
            sheet(material, p[..., 0], p[..., 1], 100 * ground.high(np.clip(p, 0, side)) + up, edge)


def part_of(plan, side):
    """The corner (x, y in metres) of the part of the floor that is drawn."""
    islands = np.array([(h.x, h.y) for h in plan.houses if not h.edge] + [np.argwhere(plan.block == k).mean(0) * vp.CELL for k, kind in plan.kinds.items() if kind == "graves"])
    yards = np.array([((a + b) / 2 * vp.CELL, (c + d) / 2 * vp.CELL) for a, b, c, d in plan.yards])
    def inside(q, x, y, by=0.0):
        q = np.asarray(q, float)
        return (q[..., 0] >= x + by) & (q[..., 0] <= x + side - by) & (q[..., 1] >= y + by) & (q[..., 1] <= y + side - by)

    best = (-1, (0.0, 0.0))
    for x in np.arange(0, vp.CELLS * vp.CELL - side, 4.0):
        for y in np.arange(0, vp.CELLS * vp.CELL - side, 4.0):
            if inside(plan.chapel[:2], x, y, 10.0) and inside(yards, x, y, 10.0).any() and inside(plan.road, x, y).sum() >= 30:
                best = max(best, (int(inside(islands, x, y, 6.0).sum()), (float(x), float(y))))
    return best[1]


def stand_in(x, y, turn=180.0, file="C:/sp1_shots/person/person_stands.blend"):
    """The stand-in of the player, 1.8 m, made by another session for still pictures; at 180 degrees they look away from the camera."""
    if not pathlib.Path(file).exists():
        return []
    with bpy.data.libraries.load(file, link=False) as (_, want):
        want.collections = ["person"]
    group = want.collections[0]
    bpy.context.scene.collection.children.link(group)
    bpy.context.view_layer.update()
    return [(thing, thing.matrix_world.copy()) for thing in group.all_objects]


def main():
    given = sys.argv[sys.argv.index("--") + 1 :]
    pictures, folder, seed, floor, outline = Pictures(given[0]), pathlib.Path(given[1]), int(given[2]), int(given[3]), given[4]
    options = dict(x.split("=", 1) for x in given[5:])
    folder.mkdir(parents=True, exist_ok=True)
    parts.light(True)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 40)))
    # `things` and `moon`: for trying what a floor holds with things nearer to each other or a lower moon; only with `rough`.
    if "things" in options:
        vp.ROUND_APART = float(options["things"])
    if "moon" in options:
        vp.SHADOW = np.array((-0.888, 0.460)) / np.tan(np.radians(float(options["moon"])))
    # `rough`: the first floor chance gives, whether it keeps the rules or not. For trying a look, never for a floor that is shown.
    plan = vp.Maker(np.random.default_rng([seed, floor, 0]), seed, floor, options.get("lit", "1") == "1", outline).plan() if "rough" in options else vp.make(seed, floor, options.get("lit", "1") == "1", outline)
    print("PLAN", vp.told(plan))
    ground = vl.land(plan)
    placed, grass, rubble = vl.placed(plan, ground), vl.tufts(plan, ground), vl.stones(plan, ground)
    window = None
    if "part" in options:
        # ONE PART OF THE FLOOR, so many metres a side: the one with the chapel, a place for a fight and the road in it that holds the
        # most islands. What stands up to 26 m outside it is drawn too, for its shadow.
        side = float(options["part"])
        window = part_of(plan, side)
        print(f"PART {side:.0f} m a side from {window[0]:.0f}, {window[1]:.0f}")
        low, high = np.array(window) - 26, np.array(window) + side + 26
        placed = [q for q in placed if low[0] <= q[1] <= high[0] and low[1] <= q[2] <= high[1]]
        grass = grass[(grass[:, 0] >= low[0]) & (grass[:, 0] <= high[0]) & (grass[:, 1] >= low[1]) & (grass[:, 1] <= high[1])]
        rubble = rubble[(rubble[:, 0] >= low[0]) & (rubble[:, 0] <= high[0]) & (rubble[:, 1] >= low[1]) & (rubble[:, 1] <= high[1])]
    build(plan, ground, placed, grass, rubble, pictures)
    mist(plan, ground, WHOLE[4] if "whole" in options else 70.0)
    scene.light(False)
    moon = bpy.data.objects["moon"]
    low = np.radians(float(options["moon"])) if "moon" in options else None
    moon.rotation_euler = Vector(MOON_LOW if low is None else (0.460 * np.cos(low), -0.888 * np.cos(low), -np.sin(low))).to_track_quat("-Z", "Y").to_euler()
    moon.data.energy *= MOON_MORE
    # The sky that lights the land is the stronger of the world's two; the other is what the camera sees past the land.
    sky = max((node for node in bpy.context.scene.world.node_tree.nodes if node.type == "BACKGROUND"), key=lambda node: node.inputs[1].default_value)
    sky.inputs[1].default_value *= SKY_MORE
    bpy.context.scene.cycles.transparent_max_bounces = 48
    name = f"{outline}_{seed}_{floor}"
    if "top" in options:
        # THE WHOLE FLOOR, its islands too: the churchyard lies at the village's edge and only its court is walked.
        walked = (np.argwhere(plan.walked | (plan.block > 0)) + 0.5) * vp.CELL
        middle, wide = (walked.min(0) + walked.max(0)) / 2, float((walked.max(0) - walked.min(0)).max()) + 36
        if window:
            middle, wide = np.array(window) + side / 2, side
        camera = kit.camera((100 * middle[1], 100 * middle[0], 40000), (100 * middle[1], 100 * middle[0], 0))
        camera.rotation_euler = (0, 0, 0)
        camera.data.type, camera.data.ortho_scale, camera.data.clip_end = "ORTHO", 100 * wide, 100000
        bpy.context.scene.view_settings.exposure = float(options.get("exposure", 0.6))
        kit.picture(folder / f"{name}_top.png", (int(options["top"]),) * 2)
        print("PICTURE", folder / f"{name}_top.png", f"{wide:.0f} m wide")
        bpy.context.scene.view_settings.exposure = 0.0
    cells, counts = vl.in_views(plan, ground, placed, grass, rubble=rubble)
    if window:
        mine = (((cells + 0.5) * vp.CELL >= np.array(window) + 8) & ((cells + 0.5) * vp.CELL <= np.array(window) + side - 8)).all(1)
        cells, counts = cells[mine], {k: v[mine] for k, v in counts.items()}
    holds = {tuple(int(v) for v in c): bool(k) for c, k in zip(np.argwhere(plan.walked), vp.scene_views(plan)[1], strict=True)}
    person = stand_in(0, 0)

    def stand_at(cell):
        x, y = (cell + 0.5) * vp.CELL
        for thing, own in person:
            thing.matrix_world = Matrix.Translation((100 * y, 100 * x, 0)) @ Matrix.Rotation(np.radians(180), 4, "Z") @ own
        kit.game_camera(100 * vl.ARM, (100 * y, 100 * x, 100 * vl.LOOKS_AT))
        bpy.context.scene.camera.data.clip_end = 100000

    if "views" in options:
        chance, many = (int(v) for v in options["views"].split(":"))
        print("VIEWS", vl.told(plan, cells, counts))
        for number, pick in enumerate(np.random.default_rng(chance).choice(len(cells), many, replace=False)):
            stand_at(cells[pick])
            path = folder / f"{name}_view_{number + 1}.png"
            kit.picture(path, (1280, 540))
            read = vm.cast(320, 135)
            np.savez_compressed(path.with_suffix(".npz"), **read)
            print(f"VIEW {number + 1} of {name}, choice {chance}: cell {tuple(int(v) for v in cells[pick])}, {counts['all'][pick]:,} triangles (" + ", ".join(f"{k} {counts[k][pick]:,}" for k in counts if k != "all") + ")")
            # The picture's brightness is read outside Blender: `python tools/models/village_measure.py <picture> <its .npz>`.
            print(f"SHARE of view {number + 1}: {100 * vm.share(read['kind'])[0]:.1f}% is a standing thing, a hole or a shadow; {100 * read['bark'].mean():.1f}% is a tree's trunk and boughs; "
                  f"{'a good part of a scene lies' if holds[tuple(int(v) for v in cells[pick])] else 'NO good part of a scene lies'} in the picture")
    for want in options["see"].split(",") if "see" in options else ():
        # FOR LOOKING AT ONE SCENE: the player a step before the first of that name.
        found = [(x, y) for scene, x, y, *_ in plan.scenes if scene == want and plan.walked[int((x - 1.5) // vp.CELL), int(y // vp.CELL)]
                 and (window is None or (np.abs(np.array((x, y)) - np.array(window) - side / 2) < side / 2 - 6).all())]
        if not found:
            print(f"SEE {want}: none in what is drawn")
            continue
        stand_at(np.array((found[0][0] - 1.5, found[0][1])) / vp.CELL - 0.5)
        kit.picture(folder / f"{name}_see_{want}.png", (1280, 540))
        print("PICTURE", folder / f"{name}_see_{want}.png")
    if "whole" in options:
        # THE WHOLE VILLAGE UNDER THE MOON, from where December's first picture looks at its village: from before it and a little from
        # the left, 27 degrees down, 60 degrees wide; so far off that the walked ground fills the picture from side to side.
        walked = (np.argwhere(plan.walked) + 0.5) * vp.CELL
        middle = (walked.min(0) + walked.max(0)) / 2
        far = WHOLE[5] * float(np.ptp(walked[:, 1]) + 2 * vp.CELL) / (2 * np.tan(np.radians(WHOLE[1] / 2)))
        to = np.array((100 * middle[1], 100 * (middle[0] - WHOLE[2] * np.ptp(walked[:, 0])), 100 * float(ground.z.max()) / 2))
        if "near" in options:
            # ... or from as near as December's, at a place on the road: what lies outside the picture lies outside.
            door = (np.array(plan.stairs) + 0.5) * vp.CELL
            far, on = WHOLE_NEAR[0], (1 - WHOLE_NEAR[1]) * plan.road[0] + WHOLE_NEAR[1] * door
            to = np.array((100 * on[1], 100 * on[0], 100 * float(ground.high(on)) + 420))
        kit.camera(Vector(to + 100 * far * np.array(WHOLE[0])), Vector(to), WHOLE[1]).data.clip_end = 100000
        bpy.context.scene.view_settings.exposure = float(options.get("exposure", WHOLE[3]))
        wide = int(options["whole"])
        kit.picture(folder / f"{name}_whole.png", (wide, wide * 9 // 16))
        print("PICTURE", folder / f"{name}_whole.png", f"from {far:.0f} m")


if __name__ == "__main__":
    main()
