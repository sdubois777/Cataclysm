"""The pictures of the light body: colour and normals, baked once for each kind of dead and shared by all its corpses.

    blender --background --python light_bake.py -- <folder> [kinds] [patches] [head]

Three sets of 2048: `dead_a` (the four dead of the free base mesh, a quarter each), `dead_b` (the open man, the linen
of the hip cloths, hair, torn ends, the dark filling), `head` (the giant's own). For each a `_colour.png` and a
`_normal.png` (green points down, as Unreal reads it). Baked with Blender's own bake from the fine bodies in their rest
pose onto the light ones of `kinds.pickle` and `head_low.pickle`.

The colour is the fine model's (look.py) WITHOUT what differs from corpse to corpse: the light body's tint brings that
back, and `softened` (below, and the same sum in the material) keeps it away from white.
"""

import pickle
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE), str(HERE / "head")]
import blender_kit as kit  # noqa: E402
import bpy  # noqa: E402
import dress  # noqa: E402
import light_build as lb  # noqa: E402
import place  # noqa: E402
from field import noise  # noqa: E402

FINE = "C:/od1_shots/boss"
A = lambda *q: np.array(q, float)  # noqa: E731
SIZE = 2048
SETS = ("dead_a", "dead_b", "head")
SOIL = A(.085, .066, .046)
GREY = {"open": .75, "heavy": .62, "young": .55, "crone": .72, "drowned": .34}
FLESH = A(.15, .05, .04)
DRY = "dry" in sys.argv


def plain_skin(tone, rest, kind, seed):
    """look.dead without the corpse's own gain and without the lightening by height: soil and bruises are the kind's."""
    rng = np.random.default_rng(seed)
    light = np.maximum(tone @ A(.25, .60, .15), 1e-4)[:, None]
    red = np.clip((tone[:, :1] / np.maximum(tone[:, 1:2], 1e-4) - 1.5) / .55, 0, 1)
    hue = tone / light
    hue = 1 + (hue - 1) * np.maximum(GREY[kind], red)
    out = hue * .155 * (light / .155) ** (.52 + .25 * red)
    p = rest + rng.uniform(-300, 300, 3)
    soil = np.clip((noise(p, 13, 1) + .6 * noise(p, 4, 2) - .10) / .55, 0, 1)[:, None] * .75
    bruise = np.clip((noise(p, 10, 3) - .20) / .4, 0, 1)[:, None] * .5
    out = out * (1 - red * .88) + A(.026, .010, .007) * red
    out = out * (1 - bruise * (1 - A(.80, .62, .66)))
    return out * (1 - soil) + SOIL * soil


def plain_linen(colour, rest, seed):
    rng = np.random.default_rng(seed)
    p = rest + rng.uniform(-300, 300, 3)
    stain = np.clip((noise(p, 9, 4) + .5 * noise(p, 3, 5) - .15) / .5, 0, 1)[:, None] * .38
    return np.asarray(colour) * (1 - stain) + lb.DIRT * stain


def pictures():
    out = {}
    for name in SETS:
        for kind, fill, space in (("colour", (.1, .1, .1, 1), "sRGB"), ("normal", (.5, .5, 1, 1), "Non-Color")):
            image = bpy.data.images.new(f"{name}_{kind}", SIZE, SIZE, alpha=False)
            image.generated_color = fill
            image.colorspace_settings.name = space
            out[name, kind] = image
    return out


def target(thing, images, name):
    """A material on the light body whose picked picture is the one the bake writes into."""
    k = kit.Nodes("onto_" + thing.name)
    nodes = {}
    for kind in ("colour", "normal"):
        nodes[kind] = k.tree.nodes.new("ShaderNodeTexImage")
        nodes[kind].image = images[name, kind]
    thing.data.materials.append(k.material)
    return k.tree, nodes


def bake(low, high, tree, nodes, out_by, far):
    scene = bpy.context.scene
    for o in bpy.data.objects:
        o.select_set(o in high)
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    b = scene.render.bake
    b.use_selected_to_active, b.cage_extrusion, b.max_ray_distance, b.margin, b.use_clear = bool(high), out_by, far, 8, False
    b.normal_space, b.normal_r, b.normal_g, b.normal_b = "TANGENT", "POS_X", "NEG_Y", "POS_Z"
    for kind, what, passes in (("colour", "DIFFUSE", {"COLOR"}), ("normal", "NORMAL", set())):
        for n in nodes.values():
            n.select = False
        nodes[kind].select = True
        tree.nodes.active = nodes[kind]
        if DRY:                                        # only to see that the scene can be built, in a run without the graphics card
            continue
        if passes:
            bpy.ops.object.bake(type=what, pass_filter=passes)
        else:
            bpy.ops.object.bake(type=what)
    for o in [low, *high]:
        bpy.data.objects.remove(o)


def with_uv(thing, uv):
    thing.data.uv_layers.new(name="uv").data.foreach_set("uv", np.asarray(uv, np.float32).ravel())
    return thing


def kinds(folder, images, looks):
    skin, cloth, hair = looks
    low = pickle.load(open(f"{folder}/kinds.pickle", "rb"))
    dead = pickle.load(open(f"{FINE}/five.pickle", "rb"))
    for number, (kind, d) in enumerate(dead.items()):
        rest = d.get("rest", d["corners"])
        stuff = np.asarray(d["stuff"])
        tone = plain_skin(d["colour"], rest, kind, 40 + number)
        high = []
        for s in np.unique(stuff):
            if s in ("linen", "cords"):
                continue
            c = plain_linen(lb.LINEN[kind], rest, 60 + number) if s in ("cloth", "rope") else np.full(3, .012) if s == "hair" else tone * .6 if s == "eyes" else tone
            f = d["faces"][stuff == s]
            use, back = np.unique(f, return_inverse=True)
            high.append(dress.thing(f"{kind}_{s}", d["corners"][use], back.reshape(f.shape), np.broadcast_to(c, rest.shape)[use], rest[use], cloth if s in ("cloth", "rope") else hair if s == "hair" else skin))
        k = low[kind][0]
        which, left, bottom = lb.SQUARE[kind]
        thing = with_uv(kit.new_mesh(f"{kind}_low", d["corners"][k["pick"]], k["faces"].tolist()), A(left, bottom) + k["uv"] * .5)
        tree, nodes = target(thing, images, SETS[which])
        bake(thing, high, tree, nodes, 3.0, 9.0)
        print("LIGHT baked", kind, flush=True)


def patches(images, looks):
    skin, cloth, hair = looks
    n = 96
    u, v = np.meshgrid(np.linspace(0, 1, n + 1), np.linspace(0, 1, n + 1))
    grid = np.stack([u.ravel() * 100, np.zeros(u.size), v.ravel() * 100], 1)
    faces = [(i * (n + 1) + j, i * (n + 1) + j + 1, (i + 1) * (n + 1) + j + 1, (i + 1) * (n + 1) + j) for i in range(n) for j in range(n)]
    dark = dress.flat("dark", (.006, .005, .0045))
    for name, colour, look in (("linen", plain_linen(lb.LINEN_MEAN * lb.HIP, grid + A(0, 0, 60), 7), cloth), ("hair", np.full((len(grid), 3), lb.HAIR_BAKED), hair),
                               ("flesh", plain_skin(np.broadcast_to(FLESH, grid.shape).copy(), grid, "open", 9), skin), ("dark", np.full((len(grid), 3), .006), dark)):
        a, b, w, h = lb.PATCH[name]
        thing = dress.thing(name, grid, faces, colour, grid, look)
        places = np.stack([a + w * u.ravel(), b + h * v.ravel()], 1)[np.array(faces)]
        with_uv(thing, places)
        tree = thing.data.materials[0].node_tree
        nodes = {}
        for kind in ("colour", "normal"):
            nodes[kind] = tree.nodes.new("ShaderNodeTexImage")
            nodes[kind].image = images["dead_b", kind]
        bake(thing, [], tree, nodes, 0.0, 0.0)
        print("LIGHT baked", name, flush=True)


def head(folder, images, looks):
    skin, cloth, hair = looks
    own, sewn = np.load(f"{FINE}/head/head.npz"), np.load(f"{FINE}/head/skin.npz")
    high = [dress.thing(f"head_{part}", place.world(own[part]), own[face], sewn[part], own[part], look)
            for part, face, look in (("flesh", "quads", skin), ("skull", "skull_t", skin), ("jaw", "jaw_t", skin), ("teeth", "teeth_t", skin), ("cord", "cord_q", hair))]
    high.append(dress.thing("head_hair", sewn["hair"], sewn["hair_q"], sewn["hair_c"], sewn["hair"], hair))
    k = pickle.load(open(f"{folder}/head_low.pickle", "rb"))["levels"][0]
    thing = with_uv(kit.new_mesh("head_low", k["x"], k["faces"].tolist()), k["uv"])
    tree, nodes = target(thing, images, "head")
    bake(thing, high, tree, nodes, 2.5, 9.0)
    print("LIGHT baked head", flush=True)


def main():
    folder, *what = sys.argv[sys.argv.index("--") + 1:]
    what = [w for w in what if w != "dry"] or ["kinds", "patches", "head"]
    kit.fresh_scene()
    kit.use_graphics_card(8)
    bpy.context.scene.cycles.use_denoising = False
    images = pictures()
    for name in SETS:                                  # a run of one part keeps the rest of an earlier run
        for kind in ("colour", "normal"):
            path = Path(folder) / f"{name}_{kind}.png"
            if path.exists():
                old = bpy.data.images.load(str(path))
                pixels = np.zeros(SIZE * SIZE * 4, np.float32)
                old.pixels.foreach_get(pixels)
                images[name, kind].pixels.foreach_set(pixels)
    looks = (dress.look("skin", .78, .55, 1.1), dress.look("cloth", .95, .8, .45, True), dress.look("hair", .7, .3, .6))
    if "kinds" in what:
        kinds(folder, images, looks)
    if "patches" in what:
        patches(images, looks)
    if "head" in what:
        head(folder, images, looks)
    if DRY:
        print("LIGHT dry run: nothing baked, nothing written", flush=True)
        return
    for (name, kind), image in images.items():
        image.filepath_raw, image.file_format = f"{folder}/{name}_{kind}.png", "PNG"
        image.save()
    print("LIGHT pictures written", flush=True)


if __name__ == "__main__":
    main()
