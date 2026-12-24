"""The pictures of the skill bar in Blender: for each skill one form, lit from the upper left, on nothing.

    blender --background --factory-startup --python skillpic_scenes.py -- <folder> <dots each way> <samples> <name> [<name> ...]

writes `<name>.npz` for each: `form`, the light that reaches the camera in straight numbers with its cover, and `fuel`, where something burns:
behind the form in the first layer, in front of it in the second, and in the third the thin line that glows by itself. `skillpic_finish.py` makes
the picture out of them. NOTHING HERE USES AN ART PACK.

The person of "ashwalk", "echo" and "pall_of_ending" and the enemy of "emberpierce" and "slipstream" are finished bodies: `person_runs.blend` and `person_stands.blend` from `person_models.py`,
`imp_pierced.blend` and `imp_crouches.blend` from `skillpic_imp.py`. SKILLPIC_BODIES names the folder they lie in.
"""

from __future__ import annotations

import math
import os
import importlib
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import skillpic_shapes as shapes  # noqa: E402
from field import _rotation, noise, ridges, tube_mesh  # noqa: E402

bpy, Vector = kit.bpy, kit.Vector
EMBER, HOT = (1.0, 0.16, 0.012), (1.0, 0.42, 0.10)


# surfaces -----------------------------------------------------------------------------------------------------------------------------------


def worn_edge(n, low=0.50, high=0.60):
    """Where the surface stands out: the edges that are rubbed bright."""
    return n.fit(n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Pointiness"], low, high)


def cracks(n, cell, wander=0.45, kept=0.5):
    """How far each place is from a crack, in shares of a piece: bent borders of uneven pieces, and only some of them are open."""
    bend, add, by = n.tree.nodes.new("ShaderNodeTexNoise"), n.tree.nodes.new("ShaderNodeVectorMath"), n.tree.nodes.new("ShaderNodeVectorMath")
    n.put(bend.inputs["Vector"], n.place())
    n.put(bend.inputs["Scale"], 1.6 / cell)
    n.put(bend.inputs["Detail"], 5)
    by.operation, by.inputs[3].default_value = "SCALE", cell * wander * 2.4
    n.tree.links.new(bend.outputs["Color"], by.inputs[0])
    n.tree.links.new(n.place((1, 0.8, 0.62)), add.inputs[0])
    n.tree.links.new(by.outputs[0], add.inputs[1])
    node = n.tree.nodes.new("ShaderNodeTexVoronoi")
    node.feature = "DISTANCE_TO_EDGE"
    n.tree.links.new(add.outputs[0], node.inputs["Vector"])
    n.put(node.inputs["Scale"], 1.0 / cell)
    shut = n.fit(n.noise(cell * 1.3, 3, 0.5), kept - 0.07, kept + 0.09, 0.0, 0.32)
    return n.math("ADD", node.outputs["Distance"], shut)


def black_steel(bright=1.0, edge=(0.42, 0.38, 0.35), glow=0.0):
    n = kit.Nodes("black_steel")
    fine, wide = n.noise(0.5, 6, 0.65), n.noise(4.0, 5, 0.6)
    metal = n.mix([k * bright for k in (0.045, 0.042, 0.042)], [k * bright for k in (0.15, 0.14, 0.135)], n.fit(wide, 0.35, 0.65))
    metal = n.mix(metal, (0.085, 0.035, 0.018), n.fit(n.noise(2.2, 6, 0.7), 0.56, 0.70, 0, 0.7))
    colour = n.mix(metal, [k * bright for k in edge], n.math("MULTIPLY", worn_edge(n), n.fit(fine, 0.35, 0.6, 0.45, 1.0)))
    n.set(Base_Color=colour, Metallic=0.85, Roughness=n.fit(fine, 0.3, 0.7, 0.30, 0.52), Normal=n.bump(n.math("ADD", fine, n.math("MULTIPLY", wide, 1.5)), 0.07))
    if glow:
        n.set(Emission_Color=EMBER, Emission_Strength=n.math("MULTIPLY", n.layer("glow"), glow))
    return n.material


def leather(colour=(0.060, 0.034, 0.022), light=(0.20, 0.125, 0.080)):
    n = kit.Nodes("leather")
    fine, wide = n.noise(0.4, 6, 0.7), n.noise(3.0, 5, 0.6)
    c = n.mix([k * 0.4 for k in colour], colour, n.fit(wide, 0.3, 0.65))
    c = n.mix(c, light, n.math("MULTIPLY", worn_edge(n), n.fit(fine, 0.35, 0.65, 0.3, 1.0)))
    n.set(Base_Color=c, Roughness=n.fit(fine, 0.3, 0.7, 0.48, 0.75), Normal=n.bump(n.math("ADD", n.cells(0.5), fine), 0.06))
    return n.material


def cloth(colour, light, weave=0.35):
    n = kit.Nodes("cloth")
    fine, wide = n.noise(weave, 6, 0.75), n.noise(9, 5, 0.6)
    c = n.mix([k * 0.35 for k in colour], colour, n.fit(wide, 0.32, 0.66))
    c = n.mix(c, light, n.math("MULTIPLY", worn_edge(n, 0.49, 0.57), n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    n.set(Base_Color=c, Roughness=0.93, Specular_IOR_Level=0.2, Normal=n.bump(fine, 0.12))
    return n.material


def charred(cell=7.0, heat=6.0, open_=0.10, stone=(0.030, 0.026, 0.024), light=(0.13, 0.11, 0.10), attribute=None, kept=0.52):
    """Burnt crust or stone, with fire showing in its cracks; `attribute` says where the cracks are hot."""
    n = kit.Nodes("charred")
    fine, wide = n.noise(cell * 0.12, 6, 0.7), n.noise(cell * 1.7, 5, 0.6)
    gap = cracks(n, cell, kept=kept)
    c = n.mix([k * 0.35 for k in stone], stone, n.fit(wide, 0.3, 0.65))
    c = n.mix(c, light, n.math("MULTIPLY", worn_edge(n), n.fit(fine, 0.3, 0.65, 0.2, 1.0)))
    n.set(Base_Color=c, Roughness=0.80, Specular_IOR_Level=0.35, Normal=n.bump(n.math("ADD", n.math("MULTIPLY", n.fit(gap, 0, open_ * 2.2), 2.0), n.math("MULTIPLY", fine, 0.8)), cell * 0.07))
    if heat:
        lit = n.math("MULTIPLY", n.fit(gap, open_, open_ * 0.1), n.fit(wide, 0.36, 0.60, 0.35, 1.0))
        if attribute:
            lit = n.math("MULTIPLY", lit, n.layer(attribute))
        n.set(Emission_Color=n.mix(EMBER, HOT, n.fit(lit, 0.5, 1.0)), Emission_Strength=n.math("MULTIPLY", lit, heat))
    return n.material


def broken_stone(heat=14.0, stone=(0.075, 0.066, 0.060), light=(0.24, 0.215, 0.195)):
    """The ground: `hot` says how much fire a place shows, `deep` how dark it is."""
    n = kit.Nodes("broken_stone")
    fine, wide = n.noise(5, 7, 0.7), n.noise(60, 5, 0.6)
    c = n.mix([k * 0.45 for k in stone], stone, n.fit(wide, 0.3, 0.7))
    c = n.mix(c, light, n.math("MULTIPLY", worn_edge(n, 0.505, 0.57), n.fit(fine, 0.35, 0.65, 0.25, 1.0)))
    c = n.mix(c, (0.006, 0.005, 0.005), n.layer("deep"))
    hot = n.layer("hot")
    n.set(Base_Color=c, Roughness=0.85, Specular_IOR_Level=0.3, Normal=n.bump(fine, 1.6), Alpha=n.math("SUBTRACT", 1.0, n.layer("gone")))
    n.set(Emission_Color=n.mix(EMBER, HOT, n.fit(hot, 0.45, 1.0)), Emission_Strength=n.math("MULTIPLY", n.math("POWER", hot, 1.5), heat))
    return n.material


def hot_iron(strength=1.0):
    """Iron that glows where `glow` says: dark red, orange, and white at its hottest, with scale on it."""
    n = kit.Nodes("hot_iron")
    fine, wide = n.noise(0.8, 6, 0.7), n.noise(5.5, 5, 0.6)
    metal = n.mix((0.035, 0.032, 0.032), (0.11, 0.10, 0.10), n.fit(wide, 0.35, 0.65))
    metal = n.mix(metal, (0.40, 0.36, 0.33), n.math("MULTIPLY", worn_edge(n), n.fit(fine, 0.35, 0.6, 0.45, 1.0)))
    n.set(Base_Color=metal, Metallic=0.8, Roughness=n.fit(fine, 0.3, 0.7, 0.35, 0.6), Normal=n.bump(n.math("ADD", fine, wide), 0.10))
    heat = n.math("MULTIPLY", n.layer("glow"), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.56, 0.68, 1.0))
    colour = n.mix(n.mix((1.0, 0.05, 0.003), (1.0, 0.27, 0.03), n.fit(heat, 0.15, 0.5)), (1.0, 0.72, 0.38), n.fit(heat, 0.5, 0.95))
    n.set(Emission_Color=colour, Emission_Strength=n.math("MULTIPLY", n.math("POWER", heat, 1.8), 3.6 * strength))
    return n.material


def glowing_edge(material, strength=10.0):
    """The same surface, and it glows where `glow` says."""
    tree = material.node_tree
    skin, layer, by = next(k for k in tree.nodes if k.type == "BSDF_PRINCIPLED"), tree.nodes.new("ShaderNodeAttribute"), tree.nodes.new("ShaderNodeMath")
    layer.attribute_name, by.operation, by.inputs[1].default_value = "glow", "MULTIPLY", strength
    tree.links.new(layer.outputs["Fac"], by.inputs[0])
    tree.links.new(by.outputs[0], skin.inputs["Emission Strength"])
    skin.inputs["Emission Color"].default_value = (*EMBER, 1)
    return material


def light_itself(colour=EMBER, strength=12.0):
    n = kit.Nodes("light_itself")
    n.set(Base_Color=(0, 0, 0), Emission_Color=colour, Emission_Strength=strength)
    return n.material


# building -----------------------------------------------------------------------------------------------------------------------------------


def solid(name, field, material, rough=(0, 1.0), turn=None, place=(0, 0, 0), layers=None):
    """A field as a thing in the scene. `turn` is a matrix. `layers` gets the corners before they are turned and answers what to paint."""
    corners, faces = kit.quads_of(field)
    if rough[0]:
        corners = shapes.roughened(corners, field.slope(corners), rough[1], rough[0])
    thing = kit.new_mesh(name, corners @ np.asarray(turn).T + place if turn is not None else corners + np.asarray(place, float), faces)
    thing.data.materials.append(material)
    for key, value in (layers(corners) if layers else {}).items():
        kit.paint(thing, key, value)
    return thing


def cloud(middle, half, colour, thick, seed=0):
    """Dust that hangs in the air, lit by the scene's lights like any other thing. `half` is how far it reaches in x, y and z, `thick` how much of the light
    one centimetre of it takes."""
    corners = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    thing = kit.new_mesh("cloud", corners, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], smooth=False)
    thing.location, thing.scale = middle, half
    thing["cloud"] = True
    n = kit.Nodes("cloud")
    n.tree.nodes.remove(n.skin)
    where = n.tree.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    far = n.tree.nodes.new("ShaderNodeVectorMath")
    far.operation = "LENGTH"
    n.put(far.inputs[0], where)
    lumps = n.tree.nodes.new("ShaderNodeTexNoise")
    moved = n.tree.nodes.new("ShaderNodeVectorMath")
    moved.operation = "ADD"
    n.put(moved.inputs[0], where)
    moved.inputs[1].default_value = (7.3 * seed, 3.1 * seed, 1.7 * seed)
    for name, value in (("Vector", moved.outputs[0]), ("Scale", 1.9), ("Detail", 6), ("Roughness", 0.58), ("Distortion", 0.5)):
        n.put(lumps.inputs[name], value)
    inside = n.math("ADD", n.math("SUBTRACT", 0.72, far.outputs["Value"]), n.math("MULTIPLY", n.math("SUBTRACT", lumps.outputs[0], 0.5), 2.6))
    dust = n.tree.nodes.new("ShaderNodeVolumePrincipled")
    n.put(dust.inputs["Color"], colour)
    n.put(dust.inputs["Anisotropy"], 0.1)
    n.put(dust.inputs["Density"], n.math("MULTIPLY", n.fit(inside, 0.0, 0.5), thick))
    n.tree.links.new(dust.outputs[0], n.end.inputs["Volume"])
    thing.data.materials.append(n.material)
    bpy.context.scene.cycles.volume_bounces = 3
    return thing


def pointing(way, roll=0.0):
    """A turn that takes +Z to `way`, after a roll about +Z."""
    way = np.array(way, float) / np.linalg.norm(way)
    side = np.cross((0, 1, 0), way)
    side /= np.linalg.norm(side)
    return np.stack((side, np.cross(way, side), way), 1) @ _rotation((0, 0, roll))


def put_figure(pose, cloth_, plates_, cloak_, turn=None, place=(0, 0, 0), rough=0.35, layers=None, eaten=None, **kinds):
    """The figure in its three layers. `eaten` gets places and answers how deep inside the hole each is."""
    for name, f, material in zip(("cloth", "plates", "cloak"), shapes.figure(pose, **kinds), (cloth_, plates_, cloak_), strict=True):
        if material is None or f.d.min() >= 0:
            continue
        if eaten:
            p = np.stack(np.meshgrid(*[f.low[i] + f.step * np.arange(f.size[i]) for i in range(3)], indexing="ij"), -1)
            f.d = np.maximum(f.d, np.clip(-eaten(p) * 0.35, -9, 9)).astype(np.float32)
        solid(name, f, material, (rough * (0.4 if name == "plates" else 1), 5), turn, place, layers)


def put_body(name, turn=None, place=(0, 0, 0)):
    """A finished body out of its own file, moved here as one."""
    path = pathlib.Path(os.environ["SKILLPIC_BODIES"]) / f"{name}.blend"
    with bpy.data.libraries.load(str(path), link=False) as (_, want):
        want.collections = [name.split("_")[0]]
    group = want.collections[0]
    bpy.context.scene.collection.children.link(group)
    move = np.eye(4)
    move[:3, :3], move[:3, 3] = np.eye(3) if turn is None else turn, place
    for k in group.all_objects:
        k.matrix_world = kit.Matrix((move @ np.array(k.matrix_world)).tolist())
    bpy.context.view_layer.update()
    return list(group.all_objects)


def as_it_is(thing):
    """The thing with its changes worked into its corners; it gives where they are."""
    seen_ = bpy.context.evaluated_depsgraph_get()
    mesh = bpy.data.meshes.new_from_object(thing.evaluated_get(seen_), depsgraph=seen_)
    thing.modifiers.clear()
    thing.data = mesh
    p = np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", p)
    world = np.array(thing.matrix_world)
    return p.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]


def known_there(thing, **layers):
    for name, values in layers.items():
        thing.data.attributes.new(name, "FLOAT", "POINT").data.foreach_set("value", np.asarray(values, np.float32))


def fallen_to_ash(body, far):
    """Takes away what the ash has eaten of a body: `far` says how far each place is from the edge. It gives the places that are gone."""
    import bmesh
    gone = []
    for thing in body:
        p = as_it_is(thing)
        d = far(p)
        gone.append(p[d < 3])
        known_there(thing, glow=np.clip(1 - d / 8, 0, 1), fuel_back=0.85 * (d < 4), fuel_front=0.4 * (d < 1.5))
        one = bmesh.new()
        one.from_mesh(thing.data)
        bmesh.ops.delete(one, geom=[v for v, k in zip(one.verts, d, strict=True) if k < 0], context="VERTS")
        one.to_mesh(thing.data)
        one.free()
    for material in {k for thing in body for k in thing.data.materials}:
        glowing_edge(material)
    return np.concatenate(gone)


def put_dagger(turn, place, big=1.0, glow=None, fuel=None):
    steel, grip = shapes.dagger()
    made = []
    for name, field, material in (("steel", steel, black_steel(2.2, (0.85, 0.80, 0.76), 9.0 if glow else 0.0)), ("grip", grip, leather())):
        def layers(c, name=name):
            out = {}
            if glow and name == "steel":
                out["glow"] = glow(c)
            if fuel and name == "steel":
                out["fuel_back"], out["fuel_front"] = fuel(c)
            return out
        made.append(solid(name, field, material, (0.03, 1.4), np.asarray(turn) * big, place, layers))
    return made


def put_hammer(turn, place, big=1.0, glow=None, fuel=None, bright=2.4):
    head, iron, shaft = shapes.hammer()
    paint = lambda c: {**({"glow": glow(c)} if glow else {}), **(dict(zip(("fuel_back", "fuel_front"), fuel(c), strict=True)) if fuel else {})}  # noqa: E731
    solid("head", head, hot_iron() if glow else black_steel(bright, (0.62, 0.56, 0.51) if bright < 2 else (0.42, 0.38, 0.35)), (0.16, 5.0), np.asarray(turn) * big, place, paint)
    solid("iron", iron, hot_iron(0.8) if glow else black_steel(bright * 0.85), (0.05, 2.0), np.asarray(turn) * big, place, paint)
    solid("shaft", shaft, leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.08, 3.0), np.asarray(turn) * big, place)


def rock(rng, size, stretch=(1, 1, 1), tip=1.0):
    """One broken stone: corner points and faces of the hull around random places, `tip` how much thinner its top is."""
    p = rng.normal(0, 1, (26, 3))
    p /= np.linalg.norm(p, axis=1, keepdims=True)
    p *= rng.uniform(0.75, 1.1, (26, 1))
    p[:, :2] *= (1 - (1 - tip) * np.clip((p[:, 2:] + 1) / 2, 0, 1))
    return hull(p * np.asarray(stretch) * size, size * 0.05)


def hull(p, blunt, cuts=3):
    """The stone around some places, its edges a little worn."""
    import bmesh
    one = bmesh.new()
    for k in p:
        one.verts.new(k)
    bmesh.ops.convex_hull(one, input=one.verts)
    loose = [v for v in one.verts if not v.link_faces]
    bmesh.ops.delete(one, geom=loose, context="VERTS")
    bmesh.ops.bevel(one, geom=list(one.edges), offset=blunt, segments=2, affect="EDGES")
    bmesh.ops.triangulate(one, faces=one.faces)
    bmesh.ops.subdivide_edges(one, edges=one.edges, cuts=cuts, use_grid_fill=True)
    one.verts.index_update()
    corners = np.array([v.co for v in one.verts])
    faces = [[v.index for v in f.verts] for f in one.faces]
    one.free()
    return corners, faces


def slab(rng, outline, thick, turn, place, material, layers=None, blunt=1.2):
    """A broken piece of the floor: `outline` is its flat shape, a row of corners without a dent; its top lies at 0 before it is turned."""
    outline = np.asarray(outline, float)
    middle, size = outline.mean(0), np.ptp(outline, axis=0).mean()
    parts = np.concatenate([outline + (np.roll(outline, -1, 0) - outline) * q for q in (0, 0.36, 0.70)])
    parts = parts + (parts - middle) / size * rng.uniform(-0.02, 0.10, (len(parts), 1)) * size * 0.5
    top = np.column_stack((parts, rng.uniform(-0.05, 0.05, len(parts)) * thick))
    low = np.column_stack((middle + (parts - middle) * rng.uniform(0.80, 0.98, (len(parts), 1)), -thick * rng.uniform(0.75, 1.1, len(parts))))
    corners, faces = hull(np.concatenate((top, low)), blunt, 7)
    corners = corners + np.array((0, 0, 1.0)) * (thick * 0.20 * (ridges(corners + rng.uniform(0, 900, 3), size * 0.30, 3, 4) - 0.6))[:, None] + noise(corners, thick * 0.6, 8)[:, None] * ((corners - (*middle, 0)) * (1, 1, 0)) / size * thick * 0.14
    thing = kit.new_mesh("slab", corners @ np.asarray(turn).T + place, faces, smooth=False)
    thing.data.materials.append(material)
    for key, value in (layers(corners @ np.asarray(turn).T + place) if layers else {}).items():
        kit.paint(thing, key, value)
    return thing


def cell(sites, k, far=2000.0):
    """The outline of the ground that is nearer to site `k` than to any other."""
    shape = [np.array(q, float) for q in ((-far, -far), (far, -far), (far, far), (-far, far))]
    for j, other in enumerate(sites):
        if j == k:
            continue
        way, middle = other - sites[k], (other + sites[k]) / 2
        new = []
        for a, b in zip(shape, shape[1:] + shape[:1], strict=True):
            da, db = (a - middle) @ way, (b - middle) @ way
            if da <= 0:
                new.append(a)
            if da * db < 0:
                new.append(a + (b - a) * da / (da - db))
        shape = new
    return np.array(shape)


def glow_at(place, watts, size=10, colour=(1.0, 0.27, 0.04)):
    """A small light in the scene, for what something that burns throws on what is beside it."""
    lamp = bpy.data.lights.new("glow", "POINT")
    lamp.energy, lamp.color, lamp.shadow_soft_size = watts, colour, size
    thing = bpy.data.objects.new("glow", lamp)
    thing.location = place
    bpy.context.scene.collection.objects.link(thing)


def put_rocks(rng, places, sizes, material, stretch=(1, 1, 1), tip=1.0, deep=0.06, turns=None, layers=None):
    for k, (place, size) in enumerate(zip(places, sizes, strict=True)):
        corners, faces = rock(rng, size, stretch, tip)
        corners = corners + corners / np.maximum(np.linalg.norm(corners, axis=1, keepdims=True), 1e-6) * (size * deep * (ridges(corners + 90 * k, size * 0.8, 3) - 0.6))[:, None]
        turn = turns[k] if turns is not None else _rotation(rng.uniform(0, 360, 3))
        thing = kit.new_mesh("rock", corners @ turn.T + place, faces, smooth=False)
        thing.data.materials.append(material)
        for key, value in (layers(corners, k) if layers else {}).items():
            kit.paint(thing, key, value)


def ground(x, y, z, material, **layers):
    """A sheet of heights: `x`, `y`, `z` as grids."""
    high, wide = x.shape
    corners = np.stack((x, y, z), -1).reshape(-1, 3)
    a = (np.arange(high - 1)[:, None] * wide + np.arange(wide - 1)[None]).ravel()
    thing = kit.new_mesh("ground", corners, np.stack((a, a + 1, a + wide + 1, a + wide), 1))
    thing.data.materials.append(material)
    for key, value in layers.items():
        kit.paint(thing, key, np.asarray(value).ravel())
    return thing


def flakes(places, sizes, material, seed=3, name="flakes"):
    """Many small thin torn pieces in one mesh."""
    rng = np.random.default_rng(seed)
    corners, faces = [], []
    for k, (place, size) in enumerate(zip(places, sizes, strict=True)):
        a = np.sort(rng.uniform(0, 2 * np.pi, 5))
        flat = np.stack((np.cos(a), np.sin(a), rng.uniform(-0.3, 0.3, 5)), 1) * rng.uniform(0.6, 1.2, (5, 1)) * size
        corners.append(flat @ _rotation(rng.uniform(0, 360, 3)).T + place)
        faces.append(tuple(range(5 * k, 5 * k + 5)))
    thing = kit.new_mesh(name, np.concatenate(corners), faces, smooth=False)
    thing.data.materials.append(material)
    return thing


def fuel_only(corners, faces, back=0.0, front=0.0, line=0.0):
    """Something that is not seen itself: it only says where fire comes from."""
    thing = kit.new_mesh("fuel_only", corners, faces)
    thing["fuel_only"] = True
    for name, value in (("fuel_back", back), ("fuel_front", front), ("fuel_line", line)):
        kit.paint(thing, name, np.broadcast_to(np.asarray(value, float), (len(corners),)))
    return thing


def fuel_tube(points, radii, back=0.0, front=0.0, line=0.0, sides=10):
    corners, faces, _ = tube_mesh(points, radii, sides)
    return fuel_only(corners, faces, back, front, line)


def lights(at, far, warm=1.0, cold=False, key=1.0):
    """The same for every picture: one strong light from the upper left in front, one glow from below on the right, a little from behind."""
    at = Vector(at)
    k = (far / 100.0) ** 2
    glow = (0.35, 0.62, 1.0) if cold else (1.0, 0.30, 0.06)
    kit.lamp(at + Vector((-0.85, -0.75, 1.0)) * far, at, far * 0.45, 26 * k * key, (1.0, 0.95, 0.88))
    kit.lamp(at + Vector((0.95, 0.10, -0.55)) * far, at, far * 0.55, 20 * k * warm, glow)
    kit.lamp(at + Vector((0.35, 1.0, 0.75)) * far, at, far * 0.5, 14 * k * warm, glow)
    kit.background((0.35, 0.40, 0.50) if cold else (0.45, 0.36, 0.34), 0.05)


def straight_view(wide, at=(0, 0, 0), lean=0.0):
    """The camera looks along +Y; `wide` centimetres fill the picture."""
    angle = 24.0
    far = wide / 2 / math.tan(math.radians(angle / 2))
    a = math.radians(lean)
    kit.camera(Vector(at) + Vector((0, -math.cos(a), math.sin(a))) * far, at, angle)


# the pictures -------------------------------------------------------------------------------------------------------------------------------


def slipstream():
    """A dagger turned to a reverse grip comes down on an enemy's back; thin heat lies along the arm and the edge."""
    way = np.array((-0.40, -0.10, -0.92))
    turn = pointing(way, 14)
    put_dagger(turn, (2, 0, 9), 1.0, lambda c: 1.0 * np.clip(1 - np.abs(c[:, 0] - np.interp(c[:, 2], (3, 11, 28, 37), (2.6, 3.6, 2.7, 0.2))) / 0.9, 0, 1) * (c[:, 2] > 7),
               lambda c: (0.9 * ((c[:, 0] > 0.6) & (c[:, 2] > 5)), 0 * c[:, 0]))
    glove, plates = shapes.gloved_hand()
    # THE ARM comes from the upper right; the thumb lies toward the knob.
    arm = pointing(-way, 158)
    solid("glove", glove, leather((0.075, 0.045, 0.030), (0.30, 0.20, 0.14)), (0.07, 1.5), arm, (2, 0, 9))
    solid("plates", plates, black_steel(2.0, (0.75, 0.70, 0.66)), (0.05, 1.8), arm, (2, 0, 9), lambda c: {"fuel_back": 0.8 * (c[:, 2] > 1) * (c[:, 0] < -8), "fuel_front": 0 * c[:, 0]})
    # THE ENEMY crouches and looks away to the left: it does not see what comes from behind.
    big, turned_ = 0.50, _rotation((0, 0, -76)) @ np.diag((-1.0, 1, 1))  # its thin arm is on our side, so that the head is seen
    put_body("imp_crouches", turned_ * big, np.array((-13, 2, -25)) - turned_ @ np.array((0, -5, 73)) * big)
    # THE WAY HERE lies behind the enemy, a few thin lines of heat that end at the hand.
    for k, wide in enumerate((1.5, 1.1, 0.8)):
        t = np.linspace(0, 1, 40)
        a = -1.25 + 2.3 * t
        fuel_tube(np.stack((6 - 2 * k + (20 - 2.5 * k) * np.cos(a), 5 + 0 * t, -12 + 1.5 * k + (25 - 3 * k) * np.sin(a)), 1), wide * np.interp(t, (0, 0.6, 1), (0.1, 1, 0.5)), back=0.9, line=0.5)
    wound = bpy.data.lights.new("wound", "POINT")
    wound.energy, wound.color, wound.shadow_soft_size = 2.4e4, (1.0, 0.30, 0.05), 2
    thing = bpy.data.objects.new("wound", wound)
    thing.location = (-12, -4, -25)
    bpy.context.scene.collection.objects.link(thing)
    lights((0, 0, 0), 60, 0.9)
    straight_view(69, (-10.5, 0, -13.5))


def emberpierce():
    """A dagger driven through a horned enemy's chest, half turned toward us; the line of fire goes on where the point comes out of its back."""
    way = np.array((0.88, -0.10, -0.46))
    way /= np.linalg.norm(way)
    put_dagger(pointing(way, 62), -way * 23, 1.18, lambda c: np.clip((c[:, 2] - 9) / 14, 0, 1) * 0.9)
    big, chest, turned_ = 0.74, np.array((0, -2, 88)), _rotation((0, 0, 14))
    put_body("imp_pierced", turned_ * big, np.array((3.0, 0, 0)) - turned_ @ chest * big)
    # THE LINE OF FIRE, thin, through the wound and out of the picture.
    t = np.linspace(0, 1, 30)[:, None]
    line = way * (11 + 36 * t) + (4, 0, 0)
    fuel_tube(line, np.interp(t[:, 0], (0, 0.25, 1), (1.6, 1.0, 0.45)), front=1.0, line=1.0)
    lamp = bpy.data.lights.new("wound", "POINT")
    lamp.energy, lamp.color, lamp.shadow_soft_size = 2.6e4, (1.0, 0.33, 0.06), 3
    thing = bpy.data.objects.new("wound", lamp)
    thing.location = way * 14 + np.array((4, -9, 0))
    bpy.context.scene.collection.objects.link(thing)
    # THE HEAD'S OUTLINE: a cool light from behind on the left and above, so that it is seen when the picture is small.
    kit.lamp((-34, 46, 52), (2, 0, 17), 26, 34, (1.0, 0.86, 0.74))
    kit.lamp((40, 44, 40), (4, 0, 17), 22, 22, (1.0, 0.50, 0.24))
    lights((0, 0, 0), 60, 0.55)
    straight_view(59, (0, 0, 4.5))


def everywhere_at_once():
    """One enemy, dark, and the same burning dagger coming at it from every side."""
    dark = charred(2.4, 0, 0.05, (0.018, 0.016, 0.015), (0.09, 0.075, 0.068))
    put_figure("hunched", dark, black_steel(0.7), None, np.eye(3) * 0.20, (0, 0, -18.5), 0.7, step=1.0, hood=False, cloak=False, bulk=1.2, horns=True)
    for k in range(7):
        a = 2 * np.pi * (k + 0.28) / 7
        out = np.array((np.cos(a), 0, np.sin(a)))
        way = -out + 0.10 * np.array((-np.sin(a), 0, np.cos(a)))
        way[1] = 0.16
        place = out * 33.5 + (0, -3, 0)
        put_dagger(pointing(way, 25 + 40 * (k % 3)), place, 0.66, lambda c: np.clip((c[:, 2] - 4) / 30, 0.0, 1) * 0.85)
        swing = np.linspace(-0.62, 0.0, 26)
        arc = np.stack((np.cos(a + swing) * (20 - 5 * swing), 0 * swing - 1, np.sin(a + swing) * (20 - 5 * swing)), 1)
        fuel_tube(arc, np.interp(swing, (-0.62, 0.0), (0.1, 1.15)), back=1.0, line=0.85)
    lights((0, 0, 0), 70, 1.3)
    straight_view(62)


def ashwalk():
    """A body that runs and falls into glowing ash from its back on."""
    def far(c):
        """How far a place is from the ash's edge, to the right of it: the ash eats the body from the back on."""
        ragged = 13 * noise(c, 15, 4) + 7 * noise(c, 6, 5) + 3.5 * noise(c, 2.6, 6)
        return c[..., 0] + 0.25 * (c[..., 2] - 80) + 4 + ragged

    body = put_body("person_runs", _rotation((0, 0, 72)))
    at = fallen_to_ash(body, far)
    rng = np.random.default_rng(8)
    # WHERE THE BODY WAS there is ash in its shape still, and the farther it is from what is left, the farther it has blown.
    at = at[rng.choice(len(at), 4200)] + rng.normal(0, 1.2, (4200, 3))
    gone = np.clip(-far(at) / 45, 0, 1)
    at = at + np.stack((-46 * gone**1.5 * rng.uniform(0.3, 1.5, 4200), rng.normal(0, 5, 4200) * gone, 16 * gone**1.3 * rng.normal(0.4, 0.7, 4200)), 1)
    size, lit = rng.uniform(0.9, 2.7, 4200) * (1.1 - 0.5 * gone), rng.random(4200) < 0.62 - 0.35 * gone
    ash, ember = charred(3, 0, 0.1, (0.10, 0.09, 0.085), (0.28, 0.25, 0.23)), light_itself((1.0, 0.17, 0.014), 6)
    flakes(at[~lit], size[~lit], ash, 5)
    flakes(at[lit], size[lit] * 0.85, ember, 6)
    # AND THE REST streams back in a long band that winds.
    many = 1900
    t = rng.beta(1.0, 1.7, many)
    x = 4 - 118 * t
    z = 92 + rng.normal(0, 1, many) * (30 - 12 * t) + 20 * np.sin(2.6 * t + 0.4) * t
    y = rng.normal(0, 12, many)
    size = rng.uniform(0.5, 2.1, many) * (1.15 - 0.55 * t)
    lit = rng.random(many) < 0.55 - 0.25 * t
    at = np.stack((x, y, z), 1)
    flakes(at[~lit], size[~lit], ash, 3)
    flakes(at[lit], size[lit] * 0.8, ember, 4)
    for k in range(7):
        q = np.linspace(0, 1, 24)
        w = 54 + 13 * k + rng.uniform(-4, 4)
        fuel_tube(np.stack((-10 - (70 + 8 * (k % 3)) * q, 0 * q + 6, w + 20 * np.sin(2.6 * q + 0.5) * q + 4 * np.sin(9 * q + k)), 1), np.interp(q, (0, 0.3, 1), (2.4, 1.5, 0.2)), back=0.62)
    lights((0, 0, 90), 150, 0.95, key=0.75)
    straight_view(170, (-10, 0, 90))


def echo():
    """What stays behind: a copy of you made of embers, seen from the front, empty behind its hood."""
    crust = [charred(cell, 11, 0.10, (0.045, 0.024, 0.016), (0.42, 0.13, 0.055), "hot", 0.58) for cell in (12, 9)]
    for thing in put_body("person_stands"):
        c = as_it_is(thing)
        up = np.clip((c[:, 2] - 96) / 60, 0, 1)
        far = np.hypot(c[:, 0], (c[:, 2] - 160) / 1.2)
        face = thing.name.startswith(("face", "mask"))
        known_there(thing, fuel_back=0.95 * (up > 0.15) * (c[:, 1] > -12), fuel_front=0 * up, hot=np.clip(1.15 - 0.3 * up - far / 260, 0.25, 1) * (not face))
        iron = any("steel" in k.name for k in thing.data.materials)
        thing.data.materials.clear()
        thing.data.materials.append(light_itself((1.0, 0.75, 0.4), 16) if thing.name.startswith("eyes") else charred(12, 0, 0.1, (0.008, 0.005, 0.004), (0.03, 0.016, 0.01)) if face else crust[iron])
    lights((0, 0, 145), 100, 1.8, key=0.55)
    straight_view(108, (0, 0, 145), 4)


def grid(low, high, step):
    x, y = np.meshgrid(np.arange(low[0], high[0], step), np.arange(low[1], high[1], step))
    return x, y


def groundbreaker():
    """The floor breaks open toward us: thick slabs stand up on both sides of the crack, the fire is deep down in it, and it is white where it still runs on."""
    rng = np.random.default_rng(12)
    line = np.array(((-52, 480), (-14, 350), (-44, 240), (2, 150), (-26, 62), (16, -20), (-2, -92)), float)
    x, y = grid((-400, -270), (400, 760), 1.7)
    at = np.stack((x, y, 0 * x), -1)
    far, along = shapes.from_line(x, y, line)
    sites = rng.uniform((-340, -280), (340, 480), (95, 2))
    _, border, _, _ = shapes.near_piece(x + 14 * noise(at, 60, 21), y + 14 * noise(at, 60, 22), sites)
    gap = far - np.interp(along, (0, 0.7, 0.97, 1), (20, 21, 14, 4)) - 3 * noise(at, 14, 3)
    fall = np.clip(-gap / 5, 0, 1)
    # BEFORE IT, where the blow still goes, the floor only has thin cracks.
    ahead = np.full(x.shape, 1e9)
    for end in ((-66, -205), (24, -225), (92, -160)):
        d, t = shapes.from_line(x, y, shapes.jagged(rng, line[-1], end, 11, 9))
        ahead = np.minimum(ahead, d - 2.3 * (1 - t) - 0.9 * noise(at, 9, 5))
    thin = np.clip(1 - ahead / 1.6, 0, 1)
    z = 4 * ridges(at @ _rotation((0, 0, 31)).T, 44, 7) - 5 * np.exp(-border / 2.5) - fall * (46 + 10 * noise(at, 20, 9)) - 9 * thin
    front = np.exp(-np.hypot(x - line[-1, 0], y - line[-1, 1]) / 42)
    hot = np.clip(-gap / 7 - 0.75, 0, 1) * np.clip(0.50 + 0.30 * noise(at, 26, 11) + 0.9 * front, 0.2, 1) * np.clip(1.15 - y / 560, 0.2, 1)
    ground(x, y, z, broken_stone(16, (0.040, 0.036, 0.034), (0.13, 0.115, 0.105)), hot=np.maximum(hot, thin * np.clip(front * 1.3 - 0.05, 0, 0.7)), deep=np.clip(np.maximum(fall, thin) + 0.0, 0, 1) * 0.9, fuel_back=0 * x,
           fuel_front=0.55 * (hot > 0.55), gone=0 * x)
    stone = broken_stone(0, (0.105, 0.093, 0.085), (0.50, 0.45, 0.41))
    long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    for side in (-1, 1):
        s = long[-1] - 4
        while s > 40:
            size = rng.uniform(84, 122)
            mid = s - size / 2
            here = np.array([np.interp(mid, long, line[:, k]) for k in (0, 1)])
            a, b = (np.array([np.interp(q, long, line[:, k]) for k in (0, 1)]) for q in (max(mid - 26, 0), min(mid + 26, long[-1])))
            way = (b - a) / np.linalg.norm(b - a)
            out = np.array((-way[1], way[0])) * side
            out = out if out[0] * side > 0 else -out
            deep = rng.uniform(84, 118)
            # THE SLAB'S OWN SHAPE: along the crack in its first number, away from it in its second; it hinges on its far edge.
            shape = np.array(((-0.52, 0.0), (0.12, -0.13), (0.52, 0.04), (0.44, 0.72), (0.05, 1.05), (-0.42, 0.84))) * (size, deep) + rng.uniform(-6, 6, (6, 2)) - (0, deep)
            tilt = np.radians(np.interp(mid / long[-1], (0, 0.6, 1), (22, 36, 46)) + rng.uniform(-6, 6))
            up = np.array((0, 0, 1.0))
            flat = np.stack((np.r_[way, 0], np.r_[out, 0], up), 1)
            lean = flat @ np.array(((1, 0, 0), (0, np.cos(tilt), -np.sin(tilt)), (0, np.sin(tilt), np.cos(tilt)))).T
            place = np.r_[here + out * (30 + deep * np.cos(tilt)), 3.0]
            slab(rng, shape, rng.uniform(24, 33), lean, place, stone)
            s -= size * rng.uniform(0.93, 1.02)
    for q, watts in ((0.15, 0.6), (0.33, 0.8), (0.5, 1.0), (0.66, 1.2), (0.80, 1.4), (0.92, 1.6)):
        spot = [np.interp(q * long[-1], long, line[:, k]) for k in (0, 1)]
        glow_at((*spot, -14), watts * 5.5e5, 8)
    glow_at((line[-1, 0], line[-1, 1] + 4, 46), 9e5, 12, (1.0, 0.36, 0.08))
    core = np.array(((12, -50, -20), (9, -72, -9), (2, -90, 0), (3, -103, 3)), float)
    fuel_tube(core, (1.2, 2.8, 3.6, 0.8), line=1.0)
    places = np.stack((rng.uniform(-120, 120, 18), rng.uniform(-110, 60, 18), rng.uniform(35, 170, 18)), 1)
    put_rocks(rng, places, rng.uniform(3, 11, 18), stone)
    lights((0, 20, 0), 420, 0.25, key=1.75)
    kit.camera((0, -390, 500), (0, 22, 4), 38)


def molten_crush():
    """The hammer's head, white with heat, and the drops it throws forward where it strikes."""
    turn = _rotation((0, 0, -20)) @ _rotation((0, 50, 0)) @ _rotation((206, 0, 0))
    place = np.array((-7.5, 0, 6.5))
    put_hammer(turn, place, 0.98, lambda c: np.clip((c[:, 0] + 12) / 28, 0, 1) ** 1.2, lambda c: (0.7 * (c[:, 0] > 14), 0 * c[:, 0]))
    rng = np.random.default_rng(5)
    foot = place + turn @ np.array((23.5, 0, 0))
    hot = light_itself((1.0, 0.42, 0.09), 13)
    red = light_itself((1.0, 0.16, 0.014), 8)
    for k in range(46):
        a = np.radians(rng.uniform(-14, 194))
        far = rng.uniform(5, 31)
        size = rng.uniform(0.35, 1.55) * (1.25 - far / 42)
        out = np.array((np.cos(a), rng.uniform(-0.5, 0.2), abs(np.sin(a)) * 0.75))
        at_ = foot + (0, -6, 0) + out * far - np.array((0, 0, 0.007 * far**2))
        long = out * (1.6 + 2.4 * size) - np.array((0, 0, 0.03 * far))
        q = np.linspace(-1, 1, 9)[:, None]
        corners, faces, _ = tube_mesh(at_ + q * long, size * np.array((0.05, 0.18, 0.34, 0.52, 0.74, 0.95, 1.0, 0.75, 0.25)), 10)
        thing = kit.new_mesh("drop", corners, faces)
        thing.data.materials.append(hot if k % 3 else red)
    for _ in range(13):
        a = np.radians(rng.uniform(-8, 188))
        q = np.linspace(0, 1, 16)
        out = np.array((np.cos(a), -0.2, abs(np.sin(a)) * 0.7))
        reach = rng.uniform(11, 27)
        fuel_tube(foot + (0, -4, 0) + np.outer(q * reach, out) - np.outer(0.010 * (q * reach) ** 2, (0, 0, 1)), np.interp(q, (0, 0.2, 1), (1.9, 1.3, 0.1)), front=0.55, line=0.45)
    # THE FLOOR it lands on, cracked.
    x, y = grid((-60, -30), (60, 50), 0.35)
    sites = rng.uniform((-60, -30), (60, 50), (60, 2))
    _, border, _, _ = shapes.near_piece(x, y, sites)
    far = np.hypot(x - foot[0], (y - foot[1]) * 1.2)
    at_ = np.stack((x, y, 0 * x), -1)
    crack = np.clip(1 - border / (0.35 + 1.5 * np.exp(-far / 14)), 0, 1)
    ground(x, y, foot[2] - 1.0 - 3.5 * np.exp(-far / 9) + 1.2 * ridges(at_, 9, 5) - 2.2 * crack, broken_stone(13), hot=crack * np.exp(-far / 22) * 1.2, deep=crack * 0.7, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((np.hypot(x, y) - 34) / 20, 0, 1))
    lights((0, 0, 0), 70, 0.8, key=1.3)
    straight_view(66, (0, 0, 2), 17)


def break_the_world():
    """The hammer's head in the middle, and the whole floor round it broken into a few great slabs that have sunk and tipped, deep fire far down between them."""
    rng = np.random.default_rng(31)
    sites = []
    for r, many, turn in ((190, 5, 0.35), (400, 8, 0.1), (640, 11, 0.3), (900, 14, 0.0)):
        for k in range(many):
            a = 2 * np.pi * (k + turn + rng.uniform(-0.16, 0.16)) / many
            sites.append(np.array((np.cos(a), np.sin(a))) * r * rng.uniform(0.93, 1.07))
    sites = np.array([(0.0, 0.0), *sites])
    stone = broken_stone(0, (0.115, 0.102, 0.093), (0.55, 0.50, 0.455))
    for k in range(len(sites)):
        home = np.hypot(*sites[k])
        # WHERE THE HAMMER went in there is no slab left, only the hole with the fire in it.
        if home > 800 or k == 0:
            continue
        shape = cell(sites, k)
        middle = shape.mean(0)
        open_ = np.interp(home, (0, 200, 420, 700), (12, 19, 15, 7))
        shape = (shape - middle) * (1 - 2 * open_ / np.ptp(shape, axis=0).mean())
        # EACH HAS SUNK as far as it lies near the hammer, and tips to it, but none like the one beside it.
        sunk = 150 * np.clip(1 - home / 620, 0, 1) - (-1) ** k * rng.uniform(22, 78) * (home > 50) * np.interp(home, (200, 640), (1, 0.45))
        inward = -sites[k] / max(home, 1)
        steep = np.radians(rng.uniform(10, 30)) * (home > 50)
        axis = np.array((-inward[1], inward[0], 0)) if home > 50 else np.array((1.0, 0, 0))
        cross = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
        turn = np.eye(3) + np.sin(steep) * cross + (1 - np.cos(steep)) * cross @ cross
        if (turn @ np.r_[inward, 0])[2] > 0:
            turn = turn.T
        turn = turn @ _rotation((rng.uniform(-7, 7), rng.uniform(-7, 7), 0))
        slab(rng, shape, rng.uniform(80, 120), turn, np.r_[middle, -sunk], stone, blunt=3.0)
    x, y = grid((-900, -800), (900, 1000), 4)
    at, r = np.stack((x, y, 0 * x), -1), np.hypot(x, y)
    # THE FIRE is narrow and only in the middle of each gap; toward the stone it is dark red, then black.
    _, border, _, _ = shapes.near_piece(x + 12 * noise(at, 60, 12), y + 12 * noise(at, 60, 13), sites)
    hot = np.clip(1.06 - border / 25, 0, 1) ** 1.2 * np.clip(0.80 + 0.45 * noise(at, 55, 11), 0.3, 1) * np.clip(1.25 - r / 800, 0.06, 1)
    under = np.clip((205 - r - 26 * noise(at, 60, 14)) / 60, 0, 1)
    hot = np.maximum(hot, under * np.clip(0.42 + 0.75 * ridges(at, 95, 15) ** 3, 0, 1))
    ground(x, y, -245 + 95 * under + 20 * noise(at, 80, 4), broken_stone(9), hot=hot, deep=0.9 + 0 * x, fuel_back=0 * x, fuel_front=0.45 * (r < 330) * (hot > 0.6), gone=0 * x)
    for a in np.linspace(0, 2 * np.pi, 5, endpoint=False) + 0.4:
        glow_at((np.cos(a) * 170, np.sin(a) * 170, -170), 6e6, 30, (1.0, 0.20, 0.025))
    # THE HAMMER, head down, much larger than a hand could hold: it is what one must see first.
    put_hammer(_rotation((10, -17, 0)) @ _rotation((180, 0, 0)) @ _rotation((0, 0, 24)), (8, -6, 12), 11.5, None, None, 0.42)
    many = 34
    a, out = rng.uniform(0, 2 * np.pi, many), rng.uniform(265, 470, many)
    places = np.stack((np.cos(a) * out, np.sin(a) * out * 0.8, rng.uniform(40, 330, many)), 1)
    put_rocks(rng, places, rng.uniform(7, 30, many), stone, (1.0, 0.8, 0.7))
    # THE DUST: where it comes from, a ring low round the head.
    q = np.linspace(0, 2 * np.pi, 60)
    fuel_tube(np.stack((np.cos(q) * 235, np.sin(q) * 215, 0 * q - 20), 1), 50, back=1.0)
    lights((0, 0, 0), 900, 0.22, key=1.75)
    kit.camera((0, -800, 930), (0, 20, -20), 42)


def crater():
    """A deep hole with a broken rim, glowing stone at its bottom, and the pieces of the floor still flying."""
    rng = np.random.default_rng(17)
    x, y = grid((-560, -420), (560, 620), 2.2)
    at = np.stack((x, y, 0 * x), -1)
    a = np.arctan2(y, x)
    r = np.hypot(x, y)
    edge = 215 + 26 * noise(np.stack((np.cos(a) * 3, np.sin(a) * 3, 0 * a), -1), 1.0, 3) + 14 * noise(at, 34, 4)
    sites = rng.uniform((-570, -430), (570, 630), (230, 2))
    which, border, dx, dy = shapes.near_piece(x + 22 * noise(at, 70, 21) + 9 * noise(at, 22, 22), y + 22 * noise(at, 70, 23) + 9 * noise(at, 22, 24), sites)
    lean = rng.uniform(-0.55, 0.55, (230, 2))
    s = r / edge
    wall = np.where(s < 1, -165 * (1 - np.clip((s - 0.42) / 0.58, 0, 1) ** 1.5), 0)
    rim = 58 * np.exp(-np.clip(s - 1, 0, 9) / 0.24) * (s >= 1) + 58 * np.clip((s - 0.80) / 0.2, 0, 1) * (s < 1)
    broken = np.exp(-np.abs(s - 1.05) / 0.30)
    z = wall + rim * (0.45 + 0.75 * rng.random(230)[which] * (s > 0.97) + 0.35 * (s <= 0.97)) + broken * (lean[which][..., 0] * dx + lean[which][..., 1] * dy) + 9 * ridges(at, 46, 7) * (0.4 + broken) - 13 * np.exp(-border / 3.5) * np.clip(broken * 1.6, 0, 1)
    z = z + np.clip((0.98 - s) / 0.1, 0, 1) * (26 * ridges(at, 74, 8, 3) + 16 * noise(at, 40, 9))
    pool = np.clip((0.64 + 0.10 * noise(at, 40, 31) - s) / 0.12, 0, 1)
    # THE GLOWING STONE has a dark crust that has broken into pieces.
    floor_ = rng.uniform((-190, -190), (190, 190), (34, 2))
    _, between, _, _ = shapes.near_piece(x + 20 * noise(at, 44, 41) + 8 * noise(at, 15, 42), y + 20 * noise(at, 44, 43) + 8 * noise(at, 15, 44), floor_)
    crust = np.clip(1 - between / 13, 0, 1)
    hot = pool * np.clip(0.22 + 0.9 * crust, 0, 1)
    ground(x, y, z, broken_stone(15), hot=np.clip(hot, 0, 1), deep=np.clip((0.99 - s) / 0.22, 0, 1) * 0.80, fuel_back=0 * x, fuel_front=0.35 * (s < 0.36) * (crust > 0.7), gone=np.clip((r - 400) / 200, 0, 1))
    many = 26
    b = rng.uniform(0.05, np.pi - 0.05, many)
    far, up = rng.uniform(90, 330, many), rng.uniform(70, 330, many)
    places = np.stack((np.cos(b) * far * 0.8, 130 + 60 * np.sin(b), up * 0.8 + 60), 1)
    put_rocks(rng, places, rng.uniform(9, 33, many) * np.linspace(1.15, 0.6, many), charred(22, 5, 0.07, (0.075, 0.066, 0.060), (0.26, 0.23, 0.21), None, 0.44), (1.0, 0.8, 0.7))
    lights((0, 0, 0), 560, 0.5, key=1.5)
    pit = bpy.data.lights.new("pit", "POINT")
    pit.energy, pit.color, pit.shadow_soft_size = 3.5e6, (1.0, 0.27, 0.04), 60
    thing = bpy.data.objects.new("pit", pit)
    thing.location = (0, 0, -60)
    bpy.context.scene.collection.objects.link(thing)
    kit.camera((0, -590, 740), (0, 24, 0), 42)


def upthrust():
    """Great stones that break out of the floor one behind the other, each larger than the last, fire in their cracks."""
    rng = np.random.default_rng(9)
    stone = charred(52, 22, 0.05, (0.085, 0.074, 0.067), (0.36, 0.315, 0.285), "hot", 0.54)
    t = np.array((0.0, 0.27, 0.60, 1.0))
    places = np.stack((-138 + 218 * t, 110 - 170 * t, 0 * t), 1)
    tall, wide = np.array((74, 120, 176, 262)), np.array((26, 38, 53, 74))

    def pillar(place, high, broad, lean):
        corners, faces = hull(shapes.spike(rng, high, broad), broad * 0.05)
        corners = corners + corners * (1, 1, 0.2) / broad * (1.6 * (ridges(corners, 26, 3) - 0.6) * broad * 0.12)[:, None]
        thing = kit.new_mesh("pillar", corners @ (_rotation(lean) @ _rotation((0, 0, rng.uniform(0, 360)))).T + place, faces, smooth=False)
        thing.data.materials.append(stone)
        kit.paint(thing, "hot", np.clip(1.0 - 1.15 * corners[:, 2] / high, 0.0, 1))
        kit.paint(thing, "fuel_back", 0.8 * (corners[:, 2] < 0.1 * high))
    for k in range(4):
        pillar(places[k], tall[k], wide[k], (rng.uniform(-4, 4), (24, 20, 16, 11)[k], 0))
        for a in (0.4, 2.6, 4.4):
            a += rng.uniform(-0.4, 0.4)
            share = rng.uniform(0.34, 0.55)
            pillar(places[k] + np.array((np.cos(a), np.sin(a), 0)) * wide[k] * 1.05, tall[k] * share, wide[k] * 0.55, (-24 * np.sin(a), 26 * np.cos(a) + 6, 0))
    x, y = grid((-330, -260), (330, 330), 2.0)
    line = places[:, :2]
    far, along = shapes.from_line(x, y, line)
    at = np.stack((x, y, 0 * x), -1)
    sites = rng.uniform((-340, -270), (340, 340), (110, 2))
    which, border, dx, dy = shapes.near_piece(x, y, sites)
    lean = rng.uniform(-0.4, 0.4, (110, 2))
    near = np.exp(-far / 62)
    crack = np.clip(1 - border / (2 + 13 * near), 0, 1)
    ground(x, y, 34 * near + near * (lean[which][..., 0] * dx + lean[which][..., 1] * dy) + 7 * ridges(at, 40, 5) - 22 * crack * (0.2 + near), broken_stone(15), hot=crack * np.clip(near * 1.5 - 0.15, 0, 1), deep=crack * 0.7,
           fuel_back=0 * x, fuel_front=0.7 * (crack > 0.6) * (near > 0.5), gone=np.clip((np.hypot(x, y) - 210) / 130, 0, 1))
    places = np.stack((rng.uniform(-150, 190, 16), rng.uniform(-60, 90, 16), rng.uniform(60, 330, 16)), 1)
    put_rocks(rng, places, rng.uniform(4, 13, 16), charred(8, 0, 0.1, (0.085, 0.074, 0.067), (0.30, 0.27, 0.25)))
    lights((0, 0, 60), 470, 0.55, key=1.6)
    kit.camera((-40, -620, 330), (6, 0, 98), 34)


def conflagration():
    """A low ring of hellfire on the ground, and you standing dark in the middle of it."""
    x, y = grid((-260, -240), (260, 260), 1.6)
    r = np.hypot(x, y)
    at = np.stack((x, y, 0 * x), -1)
    s = np.abs(r - 172 - 7 * noise(at, 40, 3))
    ring = np.clip(1 - s / 17, 0, 1)
    ground(x, y, 5 * ridges(at, 30, 7), broken_stone(8, (0.045, 0.040, 0.037), (0.13, 0.115, 0.105)), hot=np.clip(ring * 1.4, 0, 1), deep=0.4 + 0 * x, fuel_back=0.0 * x, fuel_front=0 * x, gone=np.clip((r - 190) / 45, 0, 1))
    for part, keys in ((np.linspace(0.03, np.pi - 0.03, 90), "back"), (np.linspace(np.pi - 0.03, 2 * np.pi + 0.03, 90), "front")):
        fuel_tube(np.stack((172 * np.cos(part), 172 * np.sin(part), 0 * part + 4), 1), 9.0, **{keys: 1.0})
    put_figure("stands", cloth((0.026, 0.022, 0.020), (0.10, 0.085, 0.075)), black_steel(1.0), cloth((0.026, 0.017, 0.014), (0.10, 0.065, 0.05)), np.eye(3) * 1.25, step=0.75)
    for a in np.linspace(0, 2 * np.pi, 8, endpoint=False):
        p = bpy.data.lights.new("ring", "POINT")
        p.energy, p.color, p.shadow_soft_size = 1.5e6, (1.0, 0.30, 0.05), 20
        thing = bpy.data.objects.new("ring", p)
        thing.location = (165 * np.cos(a), 165 * np.sin(a), 34)
        bpy.context.scene.collection.objects.link(thing)
    lights((0, 0, 60), 330, 0.4, key=0.8)
    kit.camera((0, -520, 330), (0, 0, 66), 41)


def pall_of_ending():
    """From above: a hooded figure on ground that has lost its colour as far as the aura reaches; outside of it the earth is dark and grown over."""
    rng = np.random.default_rng(6)
    reach = 205.0
    x, y = grid((-560, -400), (560, 760), 2.0)
    at = np.stack((x, y, 0 * x), -1)
    r = np.hypot(x, y) + 13 * noise(at, 48, 3) + 6 * noise(at, 15, 4)
    dead = np.clip((reach - r) / 14, 0, 1)
    sites = rng.uniform((-430, -410), (430, 470), (300, 2))
    _, border, _, _ = shapes.near_piece(x + 11 * noise(at, 32, 21) + 4 * noise(at, 11, 22), y + 11 * noise(at, 32, 23) + 4 * noise(at, 11, 24), sites)
    crack = np.clip(1 - border / 2.4, 0, 1) * dead
    z = 5 * ridges(at, 60, 7) * (1 - 0.5 * dead) + dead * 1.2 * np.clip(border / 5, 0, 1) - 7 * crack
    n = kit.Nodes("earth")
    fine, wide = n.noise(5, 7, 0.7), n.noise(42, 5, 0.6)
    living = n.mix((0.010, 0.012, 0.006), (0.030, 0.034, 0.014), n.fit(wide, 0.32, 0.68))
    grey = n.mix((0.105, 0.102, 0.097), (0.290, 0.283, 0.268), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.36, 0.64))
    colour = n.mix(n.mix(living, grey, n.layer("dead")), (0.006, 0.006, 0.007), n.layer("crack"))
    n.set(Base_Color=colour, Roughness=0.92, Specular_IOR_Level=0.2, Normal=n.bump(fine, 1.6))
    ground(x, y, z, n.material, dead=dead, crack=crack * 0.95)
    # GRASS outside, thick and dark; inside only a few blades are left, grey and lying down.
    for name, many, colours, inside in (("grass", 26000, ((0.012, 0.018, 0.006), (0.050, 0.062, 0.020)), False), ("dead_grass", 2600, ((0.10, 0.097, 0.09), (0.34, 0.33, 0.30)), True)):
        a, far = rng.uniform(0, 2 * np.pi, many * 2), np.sqrt(rng.uniform(0, 1, many * 2)) * 570
        spot = np.stack((np.cos(a) * far, np.sin(a) * far, 0 * a), 1)
        ragged = np.hypot(*spot[:, :2].T) + 13 * noise(spot, 48, 3) + 6 * noise(spot, 15, 4)
        spot = spot[(ragged < reach - 8) & (ragged > 45) if inside else ragged > reach - 5][:many]
        m = len(spot)
        high = rng.uniform(10, 25, m) * (0.62 if inside else 1)
        lean, way = rng.uniform(0.15, 0.7, m) * (2.2 if inside else 1), rng.uniform(0, 2 * np.pi, m)
        out = np.stack((np.cos(way), np.sin(way), 0 * way), 1)
        side = np.stack((-np.sin(way), np.cos(way), 0 * way), 1) * rng.uniform(0.9, 1.7, m)[:, None]
        half = spot + out * (high * lean * 0.35)[:, None] + np.outer(high * 0.6, (0, 0, 1))
        tip = spot + out * (high * lean)[:, None] + np.outer(high * np.clip(1.05 - 0.4 * lean, 0.1, 1), (0, 0, 1))
        corners = np.stack((spot - side, spot + side, half + side * 0.7, half - side * 0.7, tip), 1).reshape(-1, 3)
        k = np.arange(m)[:, None] * 5
        blades = kit.new_mesh(name, corners, [*(k + (0, 1, 2, 3)).tolist(), *(k + (3, 2, 4)).tolist()], smooth=False)
        g = kit.Nodes(name)
        g.set(Base_Color=g.mix(*colours, g.fit(g.noise(26, 4, 0.6), 0.35, 0.65)), Roughness=0.8)
        blades.data.materials.append(g.material)
    put_body("person_stands", _rotation((0, 0, 14)) * 1.62)
    lights((0, 0, 60), 460, 0.5, cold=True, key=1.35)
    kit.camera((0, -500, 660), (0, 22, 50), 36)


PICTURES = {k.__name__: k for k in (slipstream, emberpierce, everywhere_at_once, ashwalk, echo, groundbreaker, molten_crush, break_the_world, crater, upthrust, conflagration, pall_of_ending)}


# rendering --------------------------------------------------------------------------------------------------------------------------------


def seen(path, size):
    scene = bpy.context.scene
    r = scene.render
    r.resolution_x = r.resolution_y = size
    r.resolution_percentage, r.film_transparent = 100, True
    r.image_settings.file_format, r.image_settings.color_depth, r.image_settings.color_mode = "OPEN_EXR", "32", "RGBA"
    r.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"
    out = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(out)
    bpy.data.images.remove(image)
    path.unlink()
    return out.reshape(size, size, 4)[::-1]


def fuel_paint():
    n = kit.Nodes("fuel")
    join = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, name in enumerate(("fuel_back", "fuel_front", "fuel_line")):
        n.put(join.inputs[k], n.layer(name))
    shine = n.tree.nodes.new("ShaderNodeEmission")
    n.tree.links.new(join.outputs[0], shine.inputs[0])
    n.tree.links.new(shine.outputs[0], n.end.inputs["Surface"])
    return n.material


def main():
    folder, size, samples, *names = sys.argv[sys.argv.index("--") + 1:]
    folder, size = pathlib.Path(folder), int(size)
    folder.mkdir(parents=True, exist_ok=True)
    pictures = dict(PICTURES)
    for more in ("demonic", "demonic_b", "demonic_c", "death", "death_b", "void", "void_b", "war", "war_b"):
        # ONLY WHAT IS NEEDED: a fault in one file does not stop the pictures of the others.
        if set(names) - set(pictures):
            pictures |= importlib.import_module("skillpic_" + more).PICTURES
    for name in names:
        kit.fresh_scene()
        kit.use_graphics_card(int(samples))
        pictures[name]()
        scene = bpy.context.scene
        only = [k for k in scene.objects if k.get("fuel_only")]
        for k in only:
            k.hide_render = True
        form = seen(folder / f"{name}.exr", size)
        for k in only:
            k.hide_render = False
        for k in scene.objects:
            k.hide_render = bool(k.get("cloud")) or k.hide_render
        scene.cycles.samples, scene.cycles.use_denoising = 12, False
        scene.view_layers[0].material_override = fuel_paint()
        scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0
        fuel = seen(folder / f"{name}_fuel.exr", size)
        np.savez(folder / f"{name}.npz", form=form.astype(np.float16), fuel=fuel[..., :3].astype(np.float16))
        print("DONE", name, flush=True)


if __name__ == "__main__":
    main()
