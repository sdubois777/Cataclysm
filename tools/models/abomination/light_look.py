"""The LIGHT giant in the fine model's own room, light and cameras, so the two can be laid side by side.

    blender --background --python light_look.py -- <folder> <level> <samples> <out prefix> [pose=<name>] <view> ...

`lit=<n>` lights the first n of the five faces (the game's FacesLit).
views: game (the fight's camera, 12 m), zoom, front, back, left, right, head: the cameras of look.py.
       ids: every corpse in a colour of its own, from the front; `bones` beside it writes the bones alone on a clear
       ground with the same camera (lay it over the ids picture).
pose:  stand (default), bent, arm_r, arm_l, creep: the poses of light_build.poses.

The material is what the game's will be: picture times tint times six, kept away from white, the normals of the bake,
and BOTH sides drawn, the back one dark, so that a cut which a camera does reach is a dark gap and never the floor.
"""

import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE), str(HERE / "head")]
import blender_kit as kit  # noqa: E402
import bpy  # noqa: E402
import light_build as lb  # noqa: E402
import place  # noqa: E402

sys.path.append("C:/om1_shots/work")                 # the room of every sheet (own-models, only read)
import room  # noqa: E402

A = lambda *q: np.array(q, float)  # noqa: E731
GREEN, PALE = (.20, 1, .34), (.55, 1, .66)
FACE_GLOW = 6.0                                     # how bright a lit face of a corpse is (the game's own figure is set in the engine)
BEHIND = 0.12                                       # how bright a triangle is that is seen from behind
NEAR = dict(front=((0, -900, 420), (0, 0, 270), 40), left=((900, -160, 380), (0, 0, 270), 40), right=((-900, -160, 380), (0, 0, 270), 40), back=((120, 950, 420), (0, 0, 270), 40),
            zoom=((0, -765, 1020), (0, -20, 250), 27), head=((0, -765, 1390), (0, -45, 452), 11), ids=((0, -900, 420), (0, 0, 270), 40))
_source = (HERE / "look.py").read_text()
_scope = {"kit": kit, "np": np}
exec(_source[_source.index("def glow("):_source.index("GREEN, PALE")], _scope)      # the fine picture's own glowing air, unchanged
glow = _scope["glow"]


def material(name, folder, soften, faces_lit=0):
    k = kit.Nodes(name)
    new, link = k.tree.nodes.new, k.tree.links.new
    colour, normal, tint = new("ShaderNodeTexImage"), new("ShaderNodeTexImage"), new("ShaderNodeAttribute")
    colour.image = bpy.data.images.load(f"{folder}/{name}_colour.png")
    normal.image = bpy.data.images.load(f"{folder}/{name}_normal.png")
    normal.image.colorspace_settings.name = "Non-Color"
    tint.attribute_name = "tint"
    by = new("ShaderNodeVectorMath")
    by.operation = "MULTIPLY"
    link(colour.outputs["Color"], by.inputs[0])
    link(tint.outputs["Color"], by.inputs[1])
    six = new("ShaderNodeVectorMath")
    six.operation = "SCALE"
    six.inputs["Scale"].default_value = lb.SIX
    link(by.outputs[0], six.inputs[0])
    last = six.outputs[0]
    if soften:                                       # out / (1 + (brightness / .41) ** 4) ** .25: nothing near white
        dot, over, four, one, root, scale = new("ShaderNodeVectorMath"), new("ShaderNodeMath"), new("ShaderNodeMath"), new("ShaderNodeMath"), new("ShaderNodeMath"), new("ShaderNodeVectorMath")
        dot.operation, over.operation, four.operation, one.operation, root.operation, scale.operation = "DOT_PRODUCT", "DIVIDE", "POWER", "ADD", "POWER", "SCALE"
        dot.inputs[1].default_value = (.25, .60, .15)
        link(last, dot.inputs[0])
        link(dot.outputs["Value"], over.inputs[0])
        over.inputs[1].default_value = .41
        link(over.outputs[0], four.inputs[0])
        four.inputs[1].default_value = 4
        link(four.outputs[0], one.inputs[0])
        one.inputs[1].default_value = 1
        link(one.outputs[0], root.inputs[0])
        root.inputs[1].default_value = -.25
        link(last, scale.inputs[0])
        link(root.outputs[0], scale.inputs["Scale"])
        last = scale.outputs[0]
    side, dark = new("ShaderNodeNewGeometry"), new("ShaderNodeMixRGB")      # the inside of a body, seen through a cut, is a dark gap
    dark.blend_type = "MULTIPLY"
    dark.inputs[2].default_value = (BEHIND, BEHIND, BEHIND, 1)
    link(side.outputs["Backfacing"], dark.inputs[0])
    link(last, dark.inputs[1])
    link(dark.outputs[0], k.skin.inputs["Base Color"])
    if faces_lit:                                    # FacesLit of the game's material: a face glows when 5 u < FacesLit, as strongly as v
        where, apart_, five, less, times = new("ShaderNodeUVMap"), new("ShaderNodeSeparateXYZ"), new("ShaderNodeMath"), new("ShaderNodeMath"), new("ShaderNodeMath")
        where.uv_map, five.operation, less.operation, times.operation = "lit", "MULTIPLY", "LESS_THAN", "MULTIPLY"
        link(where.outputs["UV"], apart_.inputs[0])
        link(apart_.outputs["X"], five.inputs[0])
        five.inputs[1].default_value = lb.FACES_LIT
        link(five.outputs[0], less.inputs[0])
        less.inputs[1].default_value = faces_lit
        link(less.outputs[0], times.inputs[0])
        link(apart_.outputs["Y"], times.inputs[1])
        strength = new("ShaderNodeMath")
        strength.operation = "MULTIPLY"
        strength.inputs[1].default_value = FACE_GLOW
        link(times.outputs[0], strength.inputs[0])
        k.skin.inputs["Emission Color"].default_value = (*PALE, 1)
        link(strength.outputs[0], k.skin.inputs["Emission Strength"])
    apart, down, join, bump = new("ShaderNodeSeparateColor"), new("ShaderNodeMath"), new("ShaderNodeCombineColor"), new("ShaderNodeNormalMap")
    down.operation = "SUBTRACT"
    down.inputs[0].default_value = 1
    link(normal.outputs["Color"], apart.inputs[0])
    link(apart.outputs[1], down.inputs[1])            # the picture's green points down, Blender's up
    link(apart.outputs[0], join.inputs[0])
    link(down.outputs[0], join.inputs[1])
    link(apart.outputs[2], join.inputs[2])
    link(join.outputs[0], bump.inputs["Color"])
    bump.uv_map = "uv"
    link(bump.outputs[0], k.skin.inputs["Normal"])
    k.skin.inputs["Roughness"].default_value = .8
    k.skin.inputs["Specular IOR Level"].default_value = .25
    return k.material


def flat(name):
    k = kit.Nodes(name)
    t = k.tree
    info, e = t.nodes.new("ShaderNodeAttribute"), t.nodes.new("ShaderNodeEmission")
    info.attribute_name = "own"
    t.links.new(info.outputs["Color"], e.inputs["Color"])
    t.links.new(e.outputs[0], k.end.inputs["Surface"])
    return k.material


def own_colours(body):
    """A colour for each corpse, far from its neighbours' in number; the head bone white, the filling nearly black."""
    piece = body["piece"][body["faces"][:, 0]]
    rng = np.random.default_rng(5)
    table = rng.uniform(.12, 1.0, (int(piece.max()) + 1, 3))
    table /= table.max(1, keepdims=True)
    out = table[piece]
    out[body["part"] == -1] = (.02, .02, .02)
    out[body["part"] == -2] = (.9, .9, .9)
    return out


def body_in_scene(body, x, normals, folder, plain, faces_lit=0):
    thing = kit.new_mesh("abomination", x, body["faces"].tolist())
    mesh = thing.data
    mesh.uv_layers.new(name="uv").data.foreach_set("uv", body["uv"].astype(np.float32).ravel())
    mesh.uv_layers.new(name="lit").data.foreach_set("uv", body["lit"].astype(np.float32).ravel())
    tint = mesh.attributes.new("tint", "FLOAT_COLOR", "POINT")
    tint.data.foreach_set("color", np.c_[body["tint"], np.ones(len(x))].astype(np.float32).ravel())
    if len(mesh.polygons) != len(body["faces"]):
        raise SystemExit(f"Blender kept {len(mesh.polygons)} of {len(body['faces'])} triangles: what is counted by triangle would no longer fit")
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    own = mesh.attributes.new("own", "FLOAT_COLOR", "FACE")
    own.data.foreach_set("color", np.c_[own_colours(body), np.ones(len(body["faces"]))].astype(np.float32).ravel())
    if plain:
        mesh.materials.append(flat("ids"))
    else:
        for k, name in enumerate(("dead_a", "dead_b", "head")):
            mesh.materials.append(material(name, folder, k < 2, faces_lit))
        mesh.polygons.foreach_set("material_index", body["set"].astype(np.int32))
    return thing


def bones_in_scene(bones, pose):
    """Each bone as a stick from its parent's joint to its own: large ones thick and white, a corpse's yellow, a head's or limb's red."""
    at = {b["name"]: pose[b["name"]][1] for b in bones}
    corners, faces, colours = [], [], []
    for b in bones:
        if b["parent"] is None:
            continue
        a, c = at[b["parent"]], at[b["name"]]
        large = b["part"] is None
        sub = not large and b["parent"] not in {x["name"] for x in bones if x["part"] is None}
        r = 3.2 if large else 1.3
        go = lb.unit(c - a)
        u = lb.unit(np.cross(go, (.3, .2, 1)))
        v = np.cross(go, u)
        n = len(corners)
        for p in (a, c):
            corners += [p + (u * np.cos(t) + v * np.sin(t)) * r for t in np.linspace(0, 2 * np.pi, 7)[:-1]]
        corners += [c + go * r * 2.2]
        faces += [(n + j, n + (j + 1) % 6, n + 6 + (j + 1) % 6, n + 6 + j) for j in range(6)] + [(n + 6 + j, n + 6 + (j + 1) % 6, n + 12, n + 12) for j in range(6)]
        colours += [(1, 1, 1) if large else (1, .1, .05) if sub else (1, .8, .05)] * 12
    thing = kit.new_mesh("bones", np.array(corners), [tuple(f[:3]) if f[2] == f[3] else f for f in faces], smooth=False)
    own = thing.data.attributes.new("own", "FLOAT_COLOR", "FACE")
    own.data.foreach_set("color", np.c_[np.array(colours), np.ones(len(colours))].astype(np.float32).ravel())
    thing.data.materials.append(flat("bone sticks"))
    return thing


def stand_in(at, turn):
    """Our own stand-in of the player (made by skill-pictures, only read), as look.py places it."""
    from mathutils import Matrix
    with bpy.data.libraries.load("C:/sp1_shots/person/person_stands.blend", link=False) as (_, want):
        want.collections = ["person"]
    group = want.collections[0]
    bpy.context.scene.collection.children.link(group)
    bpy.context.view_layer.update()
    move = Matrix.Translation(at) @ Matrix.Rotation(np.radians(turn), 4, "Z")
    for t in group.all_objects:
        t.name = "man_" + t.name
        if t.parent is None:
            t.matrix_world = move @ t.matrix_world
    return list(group.all_objects)


def lights(sockets, bones, pose):
    """The pale green of the fine picture at the chest and in the eyes, carried along by their bones."""
    rest = {b["name"]: np.asarray(b["at"], float) for b in bones}
    where = {}
    for s in sockets:
        turn, at = pose[s["bone"]]
        where[s["name"]] = (at + turn @ (np.asarray(s["at"], float) - rest[s["bone"]]), turn)
    scene = bpy.context.scene
    scene.cycles.volume_step_rate = .25

    def point(name, at, power, wide):
        lamp = bpy.data.lights.new(name, "POINT")
        lamp.energy, lamp.color, lamp.shadow_soft_size = power, (.42, 1, .55), wide
        o = bpy.data.objects.new(name, lamp)
        o.location = at
        scene.collection.objects.link(o)
    at, turn = where["chest_light"]
    e, f = turn @ A(1, 0, 0), turn @ lb.unit(np.cross(A(1, 0, 0), lb.unit(A(0, -.7, .7))))
    point("inside", at, .96, .06)
    glow("glow", at, 44, ((e * 6 + f * 3, (5, 5, 5), 4.4, PALE), (e * 2 - f * 2, (11, 9, 9), 1.1, GREEN), (e * -15 + f * 9, (8, 5, 5), .9, GREEN), (e * 14 - f * 13, (5, 8, 8), .6, GREEN)), 9.0)
    first = place.world(np.load("C:/od1_shots/boss/head/head.npz")["eyes"])[0]      # look.py: the first eye is the strong one
    for i, name in enumerate(("eye_l", "eye_r")):
        at, turn = where[name]
        share = 1.0 if abs(next(s["at"][0] for s in sockets if s["name"] == name) - first[0]) < 5 else .55
        point("eye", at + turn @ place.TURN @ A(0, -1, 2), .05 * share, .02)
        glow(f"eye_{i}", at, 8.0, ((A(0, 0, 0), 1.0, 95 * share, PALE), (A(0, 0, 0), 1.9, 8.0 * share, GREEN)))


def main():
    folder, level, samples, out, *views = sys.argv[sys.argv.index("--") + 1:]
    pose_name = next((v[5:] for v in views if v.startswith("pose=")), "stand")
    faces_lit = int(next((v[4:] for v in views if v.startswith("lit=")), 0))
    views = [v for v in views if not v.startswith(("pose=", "lit="))]
    body = dict(np.load(f"{folder}/body_{level}.npz"))
    saved = json.load(open(f"{folder}/bones.json"))
    bones = saved["bones"]
    import pickle
    fine = "C:/od1_shots/boss"
    pose = lb.poses(bones, pickle.load(open(f"{fine}/creep_parts.pickle", "rb"))["guide"], pickle.load(open(f"{fine}/stand_parts.pickle", "rb"))["guide"])[pose_name]
    x = lb.moved(body["corners"], body["bone"], body["weight"], bones, pose)
    room.enter(int(samples), wall=False)
    scene = bpy.context.scene
    plain = any(v in ("ids", "bones") for v in views)
    turn = np.array([pose[b["name"]][0] for b in bones])
    normals = sum(body["weight"][:, k, None] * np.einsum("nij,nj->ni", turn[body["bone"][:, k]], body["normal"]) for k in range(4))
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)
    thing = body_in_scene(body, x, normals, folder, plain, faces_lit)
    sticks = bones_in_scene(bones, pose) if "bones" in views else None
    if not plain:
        lights(saved["sockets"], bones, pose)
        a = np.linspace(0, 2 * np.pi, 65)[:-1]
        ring = np.array([(6500 * np.cos(t), 6500 * np.sin(t), z) for z in (-50, 5000) for t in a])
        behind = kit.new_mesh("behind", ring, [(i, (i + 1) % 64, 64 + (i + 1) % 64, 64 + i) for i in range(64)])
        import dress
        behind.data.materials.append(dress.flat("behind", (0, 0, 0), (.045, .047, .052), 1))
        behind.visible_shadow = behind.visible_diffuse = behind.visible_glossy = False
        stand_in((250, -330, 0), 200)
    room.stand(0)
    if plain:
        ours = {thing.name} | ({sticks.name} if sticks else set())
        for o in bpy.data.objects:
            if o.type in ("MESH", "LIGHT", "CURVE") and o.name not in ours:
                o.hide_render = True
        scene.view_settings.look, scene.view_settings.view_transform, scene.view_settings.exposure = "None", "Standard", 0
        scene.cycles.samples, scene.cycles.use_denoising, scene.world = 8, False, bpy.data.worlds.new("none")
        scene.render.film_transparent = True
    if "dry" in views:                                # only to see that the scene can be built, in a run without the graphics card
        print("LIGHT dry run: scene built, no picture", flush=True)
        return
    for v in views:
        if v == "game":
            room.shot(f"{out}game.png", (2560, 1080), at=(0, -120, 60), high=1.5)
            continue
        if v == "bones":
            thing.hide_render, sticks.hide_render = True, False
        elif sticks is not None:
            thing.hide_render, sticks.hide_render = False, True
        place_, at, wide = NEAR["ids" if v == "bones" else v]
        room.stand(-30 if v == "front" and not plain else 0)      # the front lies in its own shadow: turned towards the sun, the camera with it
        room.shot(f"{out}{v}.png", (1200, 1200), place_, at, wide)
        room.stand(0)


if __name__ == "__main__":
    main()
