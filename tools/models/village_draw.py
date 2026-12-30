"""Death's silent village: a whole floor of `village_plan.py`, drawn with the game's pieces and with the pictures that come again. Blender.

    blender --background --python tools/models/village_draw.py -- <pictures> <out folder> <seed> <floor> <outline> [top=1400] [views=<seed of the choice>:<how many>] [samples=40]

WHAT THE GAME WILL GET, and nothing finer: the pieces of `village_pieces.py`, each set down where the plan says, turned and mixed; the land of
`village_land.py`; and on every surface a picture of `village_bake.py` in place of the look sample's formulas. A piece's points carry its own
tone, and frost lies on what looks up, by one picture of 8 m. The ground carries in its points where it is trodden, where it is dug and
where the road runs (in the game: one small picture of the floor).

`top` draws the floor from straight above. `views` draws it from the game's camera at places chosen BY CHANCE among the walked cells, the
seed of the choice named, and prints what each view holds in triangles.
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
import village_parts as parts  # noqa: E402
import village_pieces as pieces  # noqa: E402
import village_plan as vp  # noqa: E402
import village_scene as scene  # noqa: E402
import village_surfaces as surfaces  # noqa: E402

#: Which picture each look of a piece is drawn with, and how much frost lies on it where it looks up
PICTURE = {"wood": ("boards", 0.40), "roof": ("shakes", 0.62), "coffin": ("coffin", 0.45), "stone": ("field_stone", 0.45), "mortar": ("chapel_stone", 0.0),
           "grave": ("grave_stone", 0.30), "bark": ("bark", 0.45), "thorn": ("bark", 0.30), "rope": ("cloth", 0.0), "linen": ("cloth", 0.0), "bone": ("bone", 0.0),
           "clod": ("dug", 0.0)}
#: Looks that are one colour: colour, roughness, how much it is metal
PLAIN = {"iron": ((0.050, 0.037, 0.028), 0.8, 0.5), "dark": ((0.003, 0.003, 0.004), 0.2, 0.0), "ware": ((0.140, 0.118, 0.094), 0.75, 0.0), "root": ((0.060, 0.043, 0.030), 0.9, 0.0),
         "carved": ((0.050, 0.048, 0.043), 0.95, 0.0), "leather": ((0.075, 0.046, 0.028), 0.65, 0.0)}
FROST = (0.300, 0.322, 0.345)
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
    """The land: two frosted earths, mixed by a third picture so that neither is seen to come again; trodden earth on the ways; dug earth
    at the graves; the road with its ruts and the ice in them."""
    n = kit.Nodes("village_ground")
    way, fresh, on, pit = (n.layer(k) for k in ("way", "fresh", "on", "pit"))
    lane = n.tree.nodes.new("ShaderNodeUVMap")
    lane.uv_map = "lane"
    # Neither earth lies alone anywhere: the third picture moves their shares between a fifth and four fifths.
    which = n.fit(red(n, pictures.read(n, "which", by_place(n, (surfaces.MASKS["which"][0],) * 2))), 0.0, 1.0, 0.2, 0.8)
    earth = over(n, pictures.surface(n, "earth_a", by_place(n, pictures.size["earth_a"])), pictures.surface(n, "earth_b", by_place(n, pictures.size["earth_b"], 0.47)), which)
    earth = over(n, earth, pictures.surface(n, "trodden", by_place(n, pictures.size["trodden"], -0.31)), way)
    earth = over(n, earth, pictures.surface(n, "dug", by_place(n, pictures.size["dug"], 0.9)), n.math("MULTIPLY", fresh, 0.95))
    colour, rough, high = over(n, earth, pictures.surface(n, "road", lane.outputs[0]), on)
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
    n.put(toned.inputs["Scale"], n.fit(n.layer("tone"), 0.0, 1.0, 0.62, 1.38))
    colour = toned.outputs[0]
    if most:
        up = n.tree.nodes.new("ShaderNodeSeparateXYZ")
        n.tree.links.new(looks.geometry(n, "Normal"), up.inputs[0])
        lies = n.math("MULTIPLY", n.fit(up.outputs[2], 0.25, 0.80), red(n, pictures.read(n, "frost", by_place(n, (surfaces.MASKS["frost"][0],) * 2))))
        colour = n.mix(colour, FROST, n.math("MULTIPLY", lies, most))
    n.set(Base_Color=colour, Roughness=rough, Normal=n.bump(high, 1.0))
    return n.material


def ice_look(pictures):
    n = kit.Nodes("village_ice")
    frost = n.fit(red(n, pictures.read(n, "frost", by_place(n, (surfaces.MASKS["frost"][0],) * 2))), 0.25, 0.9)
    n.set(Base_Color=n.mix(surfaces.ICE_COLOUR, (0.150, 0.162, 0.175), n.math("MULTIPLY", frost, 0.7)), Roughness=between(n, surfaces.ICE_ROUGH, 0.7, frost))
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


def build(plan, ground, placed, grass, pictures):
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
    none = np.zeros(vl.SIDE**2)
    land = looks.fast_mesh("ground", np.c_[100 * py.ravel(), 100 * px.ravel(), 100 * ground.z.ravel()], faces, ground_look(pictures), 0, way=ground.way.ravel(), fresh=ground.fresh.ravel(), on=ground.lane[..., 2].ravel(), pit=none)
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
            strips.add(moved(corners, x, y, z, turn, size), faces, way=0 * fresh, fresh=fresh, on=0 * fresh, pit=deep)
        if piece.lamp is not None:
            lamps.append(moved(np.asarray(piece.lamp, float), x, y, z, turn, size))
    made = {"prints": print_look()}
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
    if plan.pond:
        x, y, r = plan.pond
        r += 1.5
        looks.fast_mesh("ice", np.array([(100 * (y - r), 100 * (x - r), 100 * vl.ICE), (100 * (y + r), 100 * (x - r), 100 * vl.ICE), (100 * (y + r), 100 * (x + r), 100 * vl.ICE), (100 * (y - r), 100 * (x + r), 100 * vl.ICE)]),
                        np.array([(0, 1, 2, 3)]), ice_look(pictures), 0)
    print(f"DRAWN {len(placed)} pieces, {sum(2 * sum(map(len, b.faces)) for b in batches.values()):,} triangles in them; ground {2 * len(i):,}; {len(grass)} tufts")


def mist(plan, ground):
    """As in the look sample: it lies where the land has broken off and in what lies lower than the ways, never on the ways themselves;
    and in thin sheets between the graves."""
    n = 200
    side = vp.CELLS * vp.CELL
    q = np.stack(np.meshgrid(np.linspace(-70, side + 70, n), np.linspace(-70, side + 70, n), indexing="ij"), -1)
    inside = ((q >= 0) & (q <= side)).all(-1)
    low = np.where(inside, ground.high(np.clip(q, 0, side)), -vl.BRINK)
    k = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
    faces = np.stack((k, k + 1, k + n + 1, k + n), 1)

    def sheet(material, x, y, z, edge):
        thing = looks.fast_mesh("mist", np.c_[100 * y.ravel(), 100 * x.ravel(), z.ravel()], faces, material, 0, edge=edge.ravel(), lit=np.zeros(edge.size))
        thing.visible_shadow = False

    for number, up in enumerate(SHEETS):
        material = looks.smoke(f"deep_mist_{number}", 0.36, tuple(np.array((0.052, 0.059, 0.067)) * (1 + 0.05 * number)), 1500, 5.0 * number, 1.0, (0.26, 0.62))
        # A SHEET IS THERE only where the land lies 0.85 m and more below it: so none lies on a way.
        sheet(material, q[..., 0], q[..., 1], up + 60 * vp.noise(q, 14, number), np.clip((up / 100 - 0.85 - low) / 1.6, 0, 1))
    rng = np.random.default_rng([plan.seed, plan.floor, 11])
    shut = np.array([(x, y) for x, y, opened, *_ in plan.graves if not opened])
    s, t = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
    for number, (x, y) in enumerate(shut[rng.choice(len(shut), min(8, len(shut)), replace=False)]):
        for layer, up in enumerate((26, 62)):
            p = np.stack((x + 8 * s, y + 16 * t), -1)
            material = looks.smoke(f"low_mist_{number}_{layer}", 0.12, (0.080, 0.090, 0.102), 420, 3.0 * number + layer, 1.0, (0.40, 0.72))
            edge = np.clip(1 - np.hypot(s, t), 0, 1) ** 0.8 * (1 - vl.sample(ground.way, np.clip(p, 0, side), vl.STEP, 0.0))
            sheet(material, p[..., 0], p[..., 1], 100 * ground.high(np.clip(p, 0, side)) + up, edge)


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
    plan = vp.make(seed, floor, True, outline)
    print("PLAN", vp.told(plan))
    ground = vl.land(plan)
    placed, grass = vl.placed(plan, ground), vl.tufts(plan, ground)
    build(plan, ground, placed, grass, pictures)
    mist(plan, ground)
    scene.light(False)
    bpy.context.scene.cycles.transparent_max_bounces = 48
    name = f"{outline}_{seed}_{floor}"
    if "top" in options:
        walked = (np.argwhere(plan.walked) + 0.5) * vp.CELL
        middle, wide = (walked.min(0) + walked.max(0)) / 2, float((walked.max(0) - walked.min(0)).max()) + 36
        camera = kit.camera((100 * middle[1], 100 * middle[0], 40000), (100 * middle[1], 100 * middle[0], 0))
        camera.rotation_euler = (0, 0, 0)
        camera.data.type, camera.data.ortho_scale, camera.data.clip_end = "ORTHO", 100 * wide, 100000
        bpy.context.scene.view_settings.exposure = float(options.get("exposure", 0.6))
        kit.picture(folder / f"{name}_top.png", (int(options["top"]),) * 2)
        print("PICTURE", folder / f"{name}_top.png", f"{wide:.0f} m wide")
        bpy.context.scene.view_settings.exposure = 0.0
    if "views" in options:
        chance, many = (int(v) for v in options["views"].split(":"))
        cells, counts = vl.in_views(plan, ground, placed, grass)
        print("VIEWS", vl.told(plan, cells, counts))
        person = stand_in(0, 0)
        for number, pick in enumerate(np.random.default_rng(chance).choice(len(cells), many, replace=False)):
            x, y = (cells[pick] + 0.5) * vp.CELL
            for thing, own in person:
                thing.matrix_world = Matrix.Translation((100 * y, 100 * x, 0)) @ Matrix.Rotation(np.radians(180), 4, "Z") @ own
            kit.game_camera(100 * vl.ARM, (100 * y, 100 * x, 100 * vl.LOOKS_AT))
            bpy.context.scene.camera.data.clip_end = 100000
            kit.picture(folder / f"{name}_view_{number + 1}.png", (1280, 540))
            print(f"VIEW {number + 1} of {name}, choice {chance}: cell {tuple(int(v) for v in cells[pick])}, {counts['all'][pick]:,} triangles (" + ", ".join(f"{k} {counts[k][pick]:,}" for k in counts if k != "all") + ")")


if __name__ == "__main__":
    main()
