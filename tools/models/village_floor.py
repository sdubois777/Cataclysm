"""A made floor of Death's silent village, drawn in Blender as the game's camera sees it: 60 degrees down, 90 degrees wide, 8 m from the player.

    blender --background --factory-startup --python tools/models/village_floor.py -- <folder of the pictures> <folder for the drawings> <name> <seed> <floor>
            [lit=1] [places=road,yard,shed,graves,chapel,border,lit,whole] [width=1600] [samples=96] [arm=800] [brighter=0.0]

It makes the floor with `village_plan.py`, lays the land of it, sets the pieces of `village_things.py` on it, each model as often as the plan names it,
and draws one picture for each place. The player's stand-in (`C:/sp1_shots/person/person_stands.blend`, 1.8 m) stands where the camera looks.

THE DRAWINGS COME OUT MIRRORED: the plan's Y runs to the right of a camera that looks along +X, as the game's does, and Blender's runs to the left.
`village_sheets.py` turns every drawing over before it joins them. Light is Cycles' and not Unreal's: the pictures show the pieces, their sizes, the
way a floor is laid and what the camera hides; how bright the floor is in the game is measured in the game.
"""

from __future__ import annotations

import math
import pathlib
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import village_plan as vp  # noqa: E402
import village_things as vt  # noqa: E402

#: The way the moon's light goes: toward the camera and to the right, 48 degrees down. It stands behind the chapel, to its left.
MOON = (-0.594, 0.308, -0.743)
FROST = (0.300, 0.322, 0.345)
PERSON = "C:/sp1_shots/person/person_stands.blend"
#: Tufts of dead grass on a square metre of garden and border, and of walked ground beside the road.
TUFTS_GARDEN, TUFTS_WALKED = 2.6, 0.12


# surfaces ---------------------------------------------------------------------------------------------------------------


def picture_of(n, path, data=False, at=None):
    node = n.tree.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(str(path), check_existing=True)
    if data:
        node.image.colorspace_settings.name = "Non-Color"
    if at is not None:
        n.tree.links.new(at, node.inputs["Vector"])
    return node.outputs["Color"]


def parts(n, colour):
    node = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.tree.links.new(colour, node.inputs[0])
    return node.outputs[0], node.outputs[1], node.outputs[2]


def corner_colour(n):
    node = n.tree.nodes.new("ShaderNodeAttribute")
    node.attribute_name = "Col"
    return parts(n, node.outputs["Color"])


def unfolded(n, name="UVMap", scale=1.0):
    node = n.tree.nodes.new("ShaderNodeUVMap")
    node.uv_map = name
    if scale == 1.0:
        return node.outputs[0]
    larger = n.tree.nodes.new("ShaderNodeMapping")
    n.tree.links.new(node.outputs[0], larger.inputs["Vector"])
    larger.inputs["Scale"].default_value = (scale, scale, scale)
    return larger.outputs[0]


def times(n, colour, by):
    node = n.tree.nodes.new("ShaderNodeVectorMath")
    node.operation = "SCALE"
    n.put(node.inputs[0], colour)
    n.put(node.inputs["Scale"], by)
    return node.outputs[0]


def in_the_world(n, size):
    """A place by where it lies in the world, so that the land and a piece that lies in it wear the same patches."""
    where, larger = n.tree.nodes.new("ShaderNodeNewGeometry"), n.tree.nodes.new("ShaderNodeMapping")
    n.tree.links.new(where.outputs["Position"], larger.inputs["Vector"])
    larger.inputs["Scale"].default_value = (1 / size,) * 3
    return larger.outputs[0]


def frost_share(n, pictures, blue, most, world=False):
    """Frost lies in patches of grains on what looks up. On the land the patches are metres wide and torn."""
    grains, patches, _ = parts(n, picture_of(n, pictures / "village_frost.png", True, in_the_world(n, 400.0) if world else n.place((1 / 400.0,) * 3)))
    there = n.math("ADD", patches, n.math("MULTIPLY", grains, 0.35))
    if world:
        drift = n.tree.nodes.new("ShaderNodeTexNoise")
        n.tree.links.new(in_the_world(n, 1.0), drift.inputs["Vector"])
        drift.inputs["Scale"].default_value, drift.inputs["Detail"].default_value, drift.inputs["Roughness"].default_value = 1 / 520.0, 5.0, 0.62
        there = n.math("ADD", there, n.fit(drift.outputs[0], 0.30, 0.70, -0.42, 0.42))
        # WHOLE STRETCHES are bare, others white: the frost lies where the wind let it.
        wind = n.tree.nodes.new("ShaderNodeTexNoise")
        n.tree.links.new(in_the_world(n, 1.0), wind.inputs["Vector"])
        wind.inputs["Scale"].default_value, wind.inputs["Detail"].default_value = 1 / 2800.0, 2.0
        there = n.math("ADD", there, n.fit(wind.outputs[0], 0.32, 0.68, -0.34, 0.30))
    return n.math("MULTIPLY", n.math("MULTIPLY", blue, n.fit(there, 0.58, 0.86)), most), grains


def surface(pictures, name, picture, depth, most=0.6):
    """A look of the pieces: its picture, as bright as the corner's red says, in the shade its green says, with the frost its blue says."""
    n = kit.Nodes(f"village_{name}")
    at = unfolded(n)
    red, light, blue = corner_colour(n)
    colour = picture_of(n, pictures / f"{picture}_colour.png", False, at)
    rough, _, height = parts(n, picture_of(n, pictures / f"{picture}_rough_shade_height.png", True, at))
    share, _ = frost_share(n, pictures, blue, most)
    colour = n.mix(times(n, colour, n.math("MULTIPLY", red, 2.0)), FROST, share)
    n.set(Base_Color=times(n, colour, n.fit(light, 0, 1, 0.35, 1.0)), Roughness=n.math("MULTIPLY", rough, n.fit(share, 0, 1, 1.0, 0.7)), Normal=n.bump(height, depth))
    return n.material


def ground(pictures):
    """Dead turf, the road with its tracks, trodden earth, dug earth, frost and black water. Red is how freshly dug, green the light, blue the frost."""
    n = kit.Nodes("village_ground")
    at = unfolded(n)
    fresh, light, frost = corner_colour(n)
    way, road, wet = n.layer("way"), n.layer("road"), n.layer("wet")
    turf = picture_of(n, pictures / "village_turf_colour.png", False, at)
    _, _, turf_high = parts(n, picture_of(n, pictures / "village_turf_rough_shade_height.png", True, at))
    lane_at = unfolded(n, "lane")
    lane = picture_of(n, pictures / "village_road_colour.png", False, lane_at)
    lane_rough, _, lane_high = parts(n, picture_of(n, pictures / "village_road_rough_shade_height.png", True, lane_at))
    earth_at = unfolded(n, "UVMap", 2.0)
    earth = picture_of(n, pictures / "village_earth_colour.png", False, earth_at)
    _, _, earth_high = parts(n, picture_of(n, pictures / "village_earth_rough_shade_height.png", True, earth_at))
    torn = n.fit(turf_high, 0.2, 0.9, 0.16, -0.16)
    trodden = n.fit(n.math("ADD", way, torn), 0.18, 0.50)
    # THE ROAD HAS NO EDGE: its tracks lie in its middle, and it gives way to the ground in tatters.
    across = n.tree.nodes.new("ShaderNodeSeparateXYZ")
    n.tree.links.new(lane_at, across.inputs[0])
    aside = n.math("MULTIPLY", n.math("ABSOLUTE", n.math("SUBTRACT", across.outputs[0], 0.5)), 4.0)
    ragged = n.tree.nodes.new("ShaderNodeTexNoise")
    n.tree.links.new(in_the_world(n, 1.0), ragged.inputs["Vector"])
    ragged.inputs["Scale"].default_value, ragged.inputs["Detail"].default_value = 1 / 130.0, 4.0
    aside = n.math("ADD", aside, n.fit(ragged.outputs[0], 0.3, 0.7, -0.55, 0.55))
    on_road = n.math("MULTIPLY", n.fit(n.math("ADD", road, torn), 0.30, 0.62), n.fit(aside, 1.15, 2.0, 1.0, 0.0))
    dug = n.fit(n.math("ADD", fresh, n.fit(earth_high, 0.1, 0.9, -0.14, 0.14)), 0.30, 0.70)
    # WHERE FEET GO and no cart: the turf without its grass, darker.
    turf = times(n, turf, 0.8)
    colour = n.mix(turf, n.mix(times(n, turf, 0.6), (0.062, 0.055, 0.048), 0.6), n.math("MULTIPLY", trodden, 0.9))
    colour = n.mix(n.mix(colour, times(n, lane, 0.66), on_road), earth, dug)
    height = n.mix(n.mix(turf_high, lane_high, on_road), earth_high, dug)
    share, grains = frost_share(n, pictures, n.math("MULTIPLY", frost, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", on_road, 0.75))), 0.88, True)
    colour = n.mix(colour, n.mix((0.150, 0.160, 0.171), (0.225, 0.238, 0.252), n.fit(grains, 0.25, 0.75)), share)
    colour = n.mix(times(n, colour, n.fit(light, 0, 1, 0.22, 1.0)), (0.006, 0.006, 0.007), n.math("MULTIPLY", wet, 0.92))
    dry = n.math("SUBTRACT", 1.0, n.math("MULTIPLY", wet, 0.9))
    rough = n.math("MULTIPLY", n.mix(n.fit(share, 0, 1, 0.95, 0.62), lane_rough, on_road), dry)
    n.set(Base_Color=colour, Roughness=rough, Normal=n.bump(n.math("MULTIPLY", height, dry), 5.5))
    return n.material


def one_sided_dark():
    """The inside of a house: black, and seen from inside only, as in the game, so that the light of the one window gets out."""
    n = kit.Nodes("village_dark")
    n.set(Base_Color=(0.006, 0.006, 0.007), Roughness=0.95)
    through, both, side = (n.tree.nodes.new(f"ShaderNode{k}") for k in ("BsdfTransparent", "MixShader", "NewGeometry"))
    n.tree.links.new(side.outputs["Backfacing"], both.inputs[0])
    n.tree.links.new(n.skin.outputs[0], both.inputs[1])
    n.tree.links.new(through.outputs[0], both.inputs[2])
    n.tree.links.new(both.outputs[0], n.end.inputs["Surface"])
    return n.material


def grass(pictures):
    n = kit.Nodes("village_grass")
    red, light, blue = corner_colour(n)
    share, _ = frost_share(n, pictures, blue, 0.7)
    n.set(Base_Color=times(n, n.mix(times(n, (0.200, 0.172, 0.118), n.math("MULTIPLY", red, 2.0)), FROST, share), n.fit(light, 0, 1, 0.4, 1.0)), Roughness=0.9)
    return n.material


def glow():
    n = kit.Nodes("village_glow")
    n.set(Base_Color=(0.30, 0.20, 0.11), Roughness=0.9, Emission_Color=(1.0, 0.50, 0.17), Emission_Strength=5.0)
    return n.material


def mist(low, high, box):
    """Low mist where the land lies under the walked ground: in the hollows and past the brink. A slab of it, thicker toward its bottom, in drifts."""
    material = bpy.data.materials.new("village_mist")
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()
    end, scatter, where, split, deep, drift, both = (tree.nodes.new(f"ShaderNode{k}") for k in ("OutputMaterial", "VolumeScatter", "TexCoord", "SeparateXYZ", "MapRange", "TexNoise", "Math"))
    scatter.inputs["Color"].default_value = (0.42, 0.48, 0.56, 1)
    tree.links.new(where.outputs["Object"], split.inputs[0])
    tree.links.new(split.outputs[2], deep.inputs[0])
    for k, v in enumerate((high - 160.0, high, 0.0030, 0.0)):
        deep.inputs[k + 1].default_value = v
    tree.links.new(where.outputs["Object"], drift.inputs["Vector"])
    drift.inputs["Scale"].default_value, drift.inputs["Detail"].default_value = 1 / 900.0, 3.0
    both.operation = "MULTIPLY"
    tree.links.new(deep.outputs[0], both.inputs[0])
    tree.links.new(drift.outputs[0], both.inputs[1])
    tree.links.new(both.outputs[0], scatter.inputs["Density"])
    tree.links.new(scatter.outputs[0], end.inputs["Volume"])
    x0, x1, y0, y1 = box
    corners = [(x, y, z) for z in (low, high) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    slab = kit.new_mesh("mist", corners, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], False)
    slab.data.materials.append(material)


def surfaces(pictures):
    surface(pictures, "wood", "village_wood", 1.3, 0.55)
    surface(pictures, "stone", "stone_wall", 3.0, 0.45)
    surface(pictures, "plain", "stone_plain", 2.2, 0.50)
    ground(pictures)
    surface(pictures, "earth", "village_earth", 6.0, 0.2)
    one_sided_dark()
    grass(pictures)
    glow()
    for name, colour, rough, metal in (("linen", (0.250, 0.240, 0.215), 0.92, 0.0), ("iron", (0.030, 0.028, 0.026), 0.55, 0.7)):
        kit.plain(f"village_{name}", colour, rough, metal)


# the floor --------------------------------------------------------------------------------------------------------------


def fast_mesh(name, corners, loops, totals, material, colour=None, layers=None, unfold=None):
    """A mesh from arrays: corners, each face's corner numbers one after another, and how many each face has."""
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(corners))
    mesh.vertices.foreach_set("co", np.asarray(corners, np.float32).ravel())
    mesh.loops.add(len(loops))
    mesh.loops.foreach_set("vertex_index", np.asarray(loops, np.int32))
    mesh.polygons.add(len(totals))
    mesh.polygons.foreach_set("loop_start", np.r_[0, np.cumsum(totals)[:-1]].astype(np.int32))
    mesh.polygons.foreach_set("loop_total", np.asarray(totals, np.int32))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(totals), bool))
    mesh.update(calc_edges=True)
    if colour is not None:
        mesh.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[colour, np.ones(len(colour))].astype(np.float32).ravel())
    for layer, values in (layers or {}).items():
        mesh.attributes.new(layer, "FLOAT", "POINT").data.foreach_set("value", np.asarray(values, np.float32))
    for layer, places in (unfold or {}).items():
        mesh.uv_layers.new(name=layer).uv.foreach_set("vector", np.asarray(places, np.float32)[np.asarray(loops)].ravel())
    mesh.materials.append(material)
    body = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(body)
    return body


class Floor:
    def __init__(self, plan):
        self.plan, self.land, self.meshes = plan, vp.land(plan), {}
        self.rng = np.random.default_rng([plan.seed, plan.floor, 9])
        self.count = {}

    def kind(self, x, y):
        cells = self.plan.cells
        i, j = int(x // vp.CELL), int(y // vp.CELL)
        return int(cells[i, j]) if 0 <= i < cells.shape[0] and 0 <= j < cells.shape[1] else vp.BORDER

    def thing(self, name):
        if name not in self.meshes:
            make, seed = vt.THINGS[name]
            thing = make(seed)
            self.meshes[name] = (vt.mesh_of(name, thing), thing)
        return self.meshes[name]

    def put(self, name, x, y, turn=0.0, high=None, size=1.0, lean=(0.0, 0.0)):
        body = bpy.data.objects.new(name, self.thing(name)[0])
        high = float(self.land.at(x, y)) if high is None else high
        body.matrix_world = (Matrix.Translation((x * 100, y * 100, high)) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Rotation(lean[0], 4, "Y")
                             @ Matrix.Rotation(lean[1], 4, "X") @ Matrix.Scale(size, 4))
        bpy.context.scene.collection.objects.link(body)
        self.count[name] = self.count.get(name, 0) + 1
        return body

    def ground(self):
        """The land, 50 cm between its corners, without the cells in which a bed of graves lies."""
        land = self.land
        h = land.height
        p = land.places()
        number = np.arange(h.size).reshape(h.shape)
        middle = p[:-1, :-1] + land.step / 2
        wide, high = self.plan.cells.shape
        i, j = (middle[..., 0] // vp.CELL).astype(int), (middle[..., 1] // vp.CELL).astype(int)
        inside = (i >= 0) & (i < wide) & (j >= 0) & (j < high)
        bed = np.zeros(inside.shape, bool)
        bed[inside] = np.isin(self.plan.cells[i[inside], j[inside]], (vp.GRAVES, vp.OPEN))
        faces = np.stack((number[:-1, :-1], number[1:, :-1], number[1:, 1:], number[:-1, 1:]), -1)[~bed]
        flat = p.reshape(-1, 2)
        colour = np.c_[land.fresh.ravel(), 1 - 0.5 * land.wet.ravel(), land.frost.ravel()]
        # THE ROAD'S PICTURE runs along it. Its feet go down the road; Blender counts a picture's rows from below, Unreal from above.
        lane = np.c_[land.across.ravel() / 4.0 + 0.5, -land.along.ravel() / 8.0]
        fast_mesh("ground", np.c_[flat * 100, h.ravel()], faces.ravel(), np.full(len(faces), 4), bpy.data.materials["village_ground"], colour,
                  {"way": land.way.ravel(), "road": land.road.ravel(), "wet": land.wet.ravel()}, {"UVMap": flat / 4.0, "lane": lane})

    def beds(self):
        plan = self.plan
        open_ = {}
        for x, y, state, *_ in plan.graves:
            open_.setdefault((int(x // vp.CELL), int(y // vp.CELL)), [False, False])[int(y % vp.CELL > 2)] = state == 1
        names = {(False, False): ("bed_closed_1", "bed_closed_2"), (True, True): ("bed_open_1", "bed_open_2"), (True, False): ("bed_left",), (False, True): ("bed_right",)}
        for x, y in np.argwhere(np.isin(plan.cells, (vp.GRAVES, vp.OPEN))):
            which = names[tuple(open_.get((int(x), int(y)), (False, False)))]
            self.put(which[(x + y) % len(which)], (x + 0.5) * vp.CELL, (y + 0.5) * vp.CELL, high=0.0)

    def graves(self):
        """Every stone looks at the city. In an open grave lies what was left: an empty coffin, or nothing; some lids lie before it."""
        rng = self.rng
        a = math.radians(vp.CITY_DEGREES)
        toward = np.array((-math.cos(a), -math.sin(a)))
        for x, y, state, kind, size, lean in self.plan.graves:
            self.put(f"gravestone_{kind + 1}", x, y, vp.CITY_DEGREES + rng.normal(0, 2.5), None, size, (lean, rng.normal(0, 0.05)))
            if state == 1:
                hole = np.array((x, y)) + toward * 1.2
                if rng.random() < 0.45:
                    self.put("coffin_open", *hole, vp.CITY_DEGREES + 180 + rng.normal(0, 3), -152.0, 1.0, (rng.normal(0, 0.04), rng.normal(0, 0.05)))
                if rng.random() < 0.35:
                    self.put("coffin_lid", *(np.array((x, y)) + toward * 2.72), 90 + rng.normal(0, 16), 3.0)

    def stands(self):
        plan, rng = self.plan, self.rng
        count = {}
        for house in plan.houses:
            count[house.form] = count.get(house.form, 0) + 1
            body = self.put("house_lit" if house.lit else f"house_{house.form}_{1 + count[house.form] % 2}", house.x, house.y, house.turn, None if house.far else 0.0)
            if house.lit:
                # THE ONE LIGHT of the dungeon: a small warm lamp behind the window.
                lamp = bpy.data.lights.new("window", "POINT")
                lamp.energy, lamp.color, lamp.shadow_soft_size = 42.0 * 1e4, (1.0, 0.52, 0.20), 6.0
                light = bpy.data.objects.new("window", lamp)
                light.location = body.matrix_world @ (Vector(self.thing("house_lit")[1].window) + Vector((0, 55, 10)))
                bpy.context.scene.collection.objects.link(light)
        self.put("shed", *plan.shed, 0.0)
        chapel = self.put("chapel", *plan.chapel, 0.0)
        # MOONLIGHT falls through the broken roof on the first steps down: a weak cold lamp in the tower's foot, so that the way on is found.
        lamp = bpy.data.lights.new("stairs", "POINT")
        lamp.energy, lamp.color, lamp.shadow_soft_size = 26.0 * 1e4, (0.62, 0.74, 1.0), 30.0
        light = bpy.data.objects.new("stairs", lamp)
        light.location = chapel.matrix_world @ Vector((-820.0 - 540.0 + 395.0 + 330.0, 0.0, 300.0))
        bpy.context.scene.collection.objects.link(light)
        self.put("well", *plan.well, 0.0)
        for k, (x, y, turn) in enumerate(plan.carts):
            self.put(("cart_1", "cart_2")[k % 2], x, y, turn, 0.0)
        for x, y, turn, lid, high in plan.coffins:
            self.put("coffin_open" if lid is None else "coffin_ajar" if lid else "coffin_closed", x, y, turn, float(self.land.at(x, y)) + high)
        for name, x, y, turn in plan.props:
            self.put(name, x, y, turn, lean=(0.16, 0.05) if name == "spade" else (0.0, 0.0))
        for x0, y0, x1, y1, sort in plan.fences:
            middle, along = np.array(((x0 + x1) / 2, (y0 + y1) / 2)), np.array((x1 - x0, y1 - y0)) / vp.CELL
            aside = np.array((-along[1], along[0]))
            # IT STANDS ON THE SIDE THAT IS NOT WALKED, so that the whole cell stays free.
            aside = aside if self.kind(*(middle + aside)) != vp.GROUND else -aside
            names, shares, off = ((("wall_1", "wall_2", "wall_broken"), (0.4, 0.4, 0.2), 0.42) if sort == "wall" else (("fence_1", "fence_2", "fence_hangs", "fence_fallen"), (0.36, 0.36, 0.18, 0.10), 0.2))
            at = middle + aside * off
            self.put(str(rng.choice(names, p=shares)), *at, math.degrees(math.atan2(along[1], along[0])) + 180 * int(rng.integers(2)), max(float(self.land.at(*at)), 0.0) - 2.0)
        for k, (x, y, size) in enumerate(plan.trees):
            self.put(f"tree_{1 + k % 4}", x, y, float(rng.uniform(0, 360)), None, size)

    def growth(self):
        """Tufts of dead grass: thick in the gardens and on the border, thin beside the road, none on it. All of one kind are one mesh here; in the
        game each is an instance."""
        plan, land = self.plan, self.land
        rng = np.random.default_rng([plan.seed, plan.floor, 5])
        wide, high = plan.cells.shape
        low, top = np.array((-8.0, -8.0)), np.array((wide * vp.CELL + 8, high * vp.CELL + 8))
        p = rng.uniform(low, top, (int(np.prod(top - low) * TUFTS_GARDEN), 2))
        i, j = ((p + land.margin) / land.step).round().astype(int).T
        kind = land.kind[i, j]
        share = np.where(kind == vp.GROUND, TUFTS_WALKED / TUFTS_GARDEN, np.isin(kind, (vp.GARDEN, vp.BORDER)) * 1.0)
        share = share * (land.way[i, j] < 0.35) * (land.wet[i, j] < 0.1) * (land.fresh[i, j] < 0.3) * (land.rim[i, j] > -5.0)
        p = p[rng.random(len(p)) < share]
        z = land.at(p[:, 0], p[:, 1])
        which = rng.integers(3, size=len(p))
        for k in range(3):
            at, _, _, tint = self.thing(f"tuft_{k + 1}")[1]["grass"].whole()
            faces = self.thing(f"tuft_{k + 1}")[1]["grass"].faces
            here = which == k
            many = int(here.sum())
            turn, size = rng.uniform(0, 2 * np.pi, many), rng.uniform(0.8, 2.1, many)
            c, s = (np.cos(turn) * size)[:, None], (np.sin(turn) * size)[:, None]
            corners = np.stack((c * at[:, 0] - s * at[:, 1] + p[here, :1] * 100, s * at[:, 0] + c * at[:, 1] + p[here, 1:] * 100, size[:, None] * at[:, 2] + z[here, None]), -1)
            loops = (np.concatenate([np.array(f) for f in faces])[None] + (np.arange(many) * len(at))[:, None]).ravel()
            colour = np.tile(tint, (many, 1)) * np.repeat(np.c_[rng.uniform(0.6, 1.3, many), np.ones(many), np.ones(many)], len(at), 0)
            fast_mesh(f"tufts_{k + 1}", corners.reshape(-1, 3), loops, np.tile([len(f) for f in faces], many), bpy.data.materials["village_grass"], colour)
            self.count[f"tuft_{k + 1}"] = many

    def make(self):
        self.ground()
        self.beds()
        self.graves()
        self.stands()
        self.growth()
        wide, high = self.plan.cells.shape
        margin = self.land.margin * 100
        mist(-980.0, -52.0, (-margin, wide * 400 + margin, -margin, high * 400 + margin))


def places(plan):
    """Where the camera looks, in metres: on the road, in the yard with the well, before the shed, before the open graves, before the chapel's door,
    at the border; before the lit window when the floor has it."""
    walked = plan.walked
    cells = np.argwhere(walked)

    def on_ground(x, y):
        if walked[int(x // vp.CELL), int(y // vp.CELL)]:
            return float(x), float(y)
        k = np.argmin(np.hypot((cells[:, 0] + 0.5) * vp.CELL - x, (cells[:, 1] + 0.5) * vp.CELL - y))
        return (cells[k, 0] + 0.5) * vp.CELL, (cells[k, 1] + 0.5) * vp.CELL

    out = {"road": tuple(float(v) for v in plan.road[int(len(plan.road) * 0.30)])}
    out["yard"] = on_ground(plan.well[0] - 5.0, plan.well[1])
    x, y, turn = plan.shed
    a = math.radians(turn)
    sides = [on_ground(x - math.sin(a) * k, y + math.cos(a) * k) for k in (-5.4, 5.4)]
    out["shed"] = min(sides, key=lambda q: (math.hypot(q[0] - x, q[1] - y) > 8.5, q[0]))
    middle = plan.stairs[1] + 0.5
    x0, _, y0, y1, _ = min((b for b in plan.beds if b[4]), key=lambda b: abs((b[2] + b[3]) / 2 - middle))
    out["graves"] = on_ground(x0 * vp.CELL - 0.8, (y0 + y1) / 2 * vp.CELL)
    out["chapel"] = ((plan.stairs[0] + 0.85) * vp.CELL, (plan.stairs[1] + 0.5) * vp.CELL)
    trees = np.array([t[:2] for t in plan.trees])
    wide = plan.cells.shape[0]
    edge = [(x, y) for x, y in cells if wide * 0.25 < x < wide * 0.7 and (plan.cells[x, y - 1] == vp.BORDER or plan.cells[x, y + 1] == vp.BORDER)]
    x, y = max(edge, key=lambda c: (np.hypot(trees[:, 0] - (c[0] + 0.5) * vp.CELL, trees[:, 1] - (c[1] + 0.5) * vp.CELL) < 13).sum())
    out["border"] = ((x + 0.5) * vp.CELL, (y + 0.5) * vp.CELL)
    for house in plan.houses:
        if house.lit:
            a = math.radians(house.turn)
            out["lit"] = on_ground(house.x + math.sin(a) * (vp.FORMS[house.form][0] / 2 + 3.2), house.y - math.cos(a) * (vp.FORMS[house.form][0] / 2 + 3.2))
    return out


def light():
    sun = bpy.data.lights.new("moon", "SUN")
    sun.angle, sun.energy, sun.color = math.radians(0.7), 3.1, (0.86, 0.93, 1.0)
    moon = bpy.data.objects.new("moon", sun)
    moon.rotation_euler = Vector(MOON).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(moon)
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    tree = world.node_tree
    sky, past, ray, both = (tree.nodes.new(f"ShaderNode{k}") for k in ("Background", "Background", "LightPath", "MixShader"))
    sky.inputs[0].default_value, sky.inputs[1].default_value = (0.33, 0.385, 0.46, 1), 1.15
    past.inputs[0].default_value = (0.047, 0.053, 0.060, 1)
    tree.links.new(ray.outputs["Is Camera Ray"], both.inputs[0])
    tree.links.new(sky.outputs[0], both.inputs[1])
    tree.links.new(past.outputs[0], both.inputs[2])
    tree.links.new(both.outputs[0], tree.nodes["World Output"].inputs[0])
    bpy.context.scene.world = world


def eye(at, arm=800.0, down=60.0, wide=90.0):
    """The game's camera: it looks along +X, `down` degrees down, from `arm` centimetres (`CataclysmPlayerCharacter.cpp`: 800, 60 degrees)."""
    a = math.radians(down)
    camera = kit.camera(Vector(at) + Vector((-math.cos(a), 0.0, math.sin(a))) * arm, at, wide)
    camera.data.clip_start, camera.data.clip_end = 20, 100000
    return camera


def main():
    pictures, out, name, seed, floor, *rest = sys.argv[sys.argv.index("--") + 1 :]
    pictures, out = pathlib.Path(pictures), pathlib.Path(out)
    options = dict(k.split("=", 1) for k in rest)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    plan = vp.make(int(seed), int(floor), options.get("lit", "0") == "1")
    surfaces(pictures)
    whole = Floor(plan)
    whole.make()
    light()
    bpy.context.scene.view_settings.exposure = float(options.get("brighter", 0.0))
    with bpy.data.libraries.load(PERSON, link=False) as (_, want):
        want.collections = ["person"]
    person = want.collections[0]
    bpy.context.scene.collection.children.link(person)
    bpy.context.view_layer.update()
    stood = [(thing, thing.matrix_world.copy()) for thing in person.all_objects]
    spots = places(plan)
    wide, high = plan.cells.shape
    width = int(options.get("width", 1600))
    print("VILLAGE floor", name, plan.outline, f"{wide} by {high} cells,", int(plan.walked.sum()), "walked,", plan.enemies(), "enemies;", dict(sorted(whole.count.items())), flush=True)
    for place in options.get("places", "road,yard,shed,graves,chapel,border").split(","):
        if place == "whole":
            # NOT THE GAME'S CAMERA: the whole floor from high above, to see how it is laid.
            for thing, _ in stood:
                thing.hide_render = True
            eye((wide * 200.0 - 600.0, high * 200.0, 0.0), 30000.0, 72.0, 40.0)
            kit.picture(out / f"{name}_whole.png", (width * 5 // 8, width * 17 // 20))
            continue
        if place not in spots:
            continue
        x, y = spots[place]
        for thing, before in stood:
            thing.hide_render = False
            thing.matrix_world = Matrix.Translation((x * 100, y * 100, 0)) @ Matrix.Rotation(math.radians(78.0), 4, "Z") @ before
        eye((x * 100, y * 100, 90.0), float(options.get("arm", 800.0)))
        kit.picture(out / f"{name}_{place}.png", (width, width * 27 // 64))
        print("VILLAGE picture", name, place, round(x, 1), round(y, 1), flush=True)


if __name__ == "__main__":
    main()
