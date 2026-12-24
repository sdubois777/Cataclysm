"""The Corrupted Sentinel in Blender: one light body out of its shapes, and a look at it in both postures.

    python blender_slot.py --background --factory-startup -t 4 --python sentinel_models.py -- look <folder> [grey] [flesh] [side] [near] [game] [head] [bolt] [mortar]

It wears the Imp's pictures (`imp_pictures.py` writes them; they have to lie in the folder) and the Imp's material; the barrel has a material of its own.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import imp_models  # noqa: E402
import imp_pictures as pictures  # noqa: E402
import numpy as np  # noqa: E402
import sentinel_iron  # noqa: E402
import sentinel_rig as rig  # noqa: E402
import sentinel_shapes as shapes  # noqa: E402
import skill_models as shared  # noqa: E402
import stuck_parts  # noqa: E402
from field import noise, ridges, sides_for  # noqa: E402

bpy = kit.bpy
#: How much of its fine grain the skin loses on the large planes.
CALM = 0.75
#: How many triangles the flesh and the bare bone have, and how many rows a horn, claw, tooth and eye; their sides follow from how thick they are.
FLESH, SKULL = 6650, 1180
ROWS = {"horn": 8, "claw": 5, "tooth": 3, "eye": 9, "horn on the head": 18}


def lighter(name, corners, faces, most, keep=None):
    thing = kit.new_mesh(name, corners, faces)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    how = {"ratio": most / (2 * len(faces)), "use_collapse_triangulate": True}
    if keep is not None:
        group = thing.vertex_groups.new(name="keep")
        for level in range(5):
            group.add(np.flatnonzero((keep > level * 0.25) if level else keep >= 0).tolist(), level * 0.25, "REPLACE")
        how |= {"vertex_group": "keep", "vertex_group_factor": 0.5}
    for kind, values in (("SMOOTH", {"factor": 0.5, "iterations": 2}), ("DECIMATE", how)):
        change = thing.modifiers.new(kind, kind)
        for key, value in values.items():
            setattr(change, key, value)
        bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    uv = kit.unfolded(thing)
    mesh = thing.data
    out = np.array([k.co[:] for k in mesh.vertices]), np.array([k.vertices[:] for k in mesh.polygons]), np.array([k.normal[:] for k in mesh.vertices]), uv
    bpy.data.objects.remove(thing)
    return out


def part(corners, faces, own):
    """The faces in `own` with their corners; small crumbs that hang loose fall away."""
    faces = faces[own]
    name = np.arange(len(corners))
    for _ in range(400):
        low = name[faces].min(1)
        before = name.copy()
        np.minimum.at(name, faces, low[:, None])
        name = name[name]
        if (name == before).all():
            break
    names, many = np.unique(name[faces[:, 0]], return_counts=True)
    faces = faces[np.isin(name[faces[:, 0]], names[many > 120])]
    used, again = np.unique(faces, return_inverse=True)
    return corners[used], again.reshape(faces.shape)


def tail_of(corners):
    return np.clip((corners[:, 1] - 96) / 20, 0, 1)


def light_flesh(m, warning):
    corners, faces = kit.quads_of(m.flesh)
    away = m.flesh.slope(corners)
    # THE LARGE FORMS STAY CLEAN: only long flat cords under the skin; what is lumpy is at the tail's gaps and where the flesh is torn.
    tail = tail_of(corners)
    corners = corners + away * ((0.9 + 0.5 * tail) * (1 - 0.75 * calm(m, corners, away)) * (ridges(corners * (1, 0.45, 0.8), 8, 531, 2) - 0.62) + 0.5 * noise(corners, 22, 532))[:, None]
    # THE BARE BONE IS A THING OF ITS OWN: it reaches a little under the flesh round it.
    skull = part(corners - 1.2 * away, faces, bareness(m, corners[faces].mean(1)) > 0.36)
    corners, faces = part(corners, faces, bareness(m, corners[faces].mean(1)) < 0.5)
    head = np.linalg.norm(corners - shapes.JOINTS["head"] - (0, -35, -10), axis=1) / 50
    paws = np.min([np.linalg.norm(corners - shapes.JOINTS[f"{n}_{s}"] - (0, -10, 0), axis=1) / 26 for n in ("claws", "toes") for s in "lr"], 0)
    keep = np.clip(np.minimum(np.minimum(head, paws), 1.25 - 0.6 * tail_of(corners)), 0, 1)  # the smaller the number, the more triangles stay
    corners, faces, away, uv = lighter("flesh", corners, faces, FLESH, keep)
    known = colours(m, corners, away, warning)
    burns = known[:, 1][faces].mean(1) > 0.10
    middle = corners[faces].mean(1)
    for eye in m.eyes:
        burns &= np.linalg.norm(middle - eye, axis=1) > 10
    quiet = ((np.min([np.linalg.norm(middle - p, axis=1) / far for p, far in m.bare], 0) < 1) | (calm(m, corners, away)[faces].mean(1) > 0.5)) & ~burns
    places = np.empty((len(faces), 3, 2))
    for own, box in ((burns, pictures.COALS), (quiet, pictures.CALM), (~quiet & ~burns, pictures.BROKEN)):
        places[own] = kit.laid(corners, faces[own], uv[own], box, pictures.FINE, pictures.SIZE)
    points, sides, ways, uv = lighter("skull", *skull, SKULL)
    skull = points, sides, kit.laid(points, sides, uv, sentinel_iron.BONE, sentinel_iron.BONE_FINE, sentinel_iron.SIZE), ways
    return corners, faces, places, away, known, skull


def bareness(m, places):
    """Above a half where the skull lies bare: on the head's left side, with a torn edge."""
    near = 1.4 - np.min([np.linalg.norm(places - p, axis=1) / far for p, far in m.bare], 0)
    return np.where(places[:, 1] < -88, near + 0.22 * noise(places, 6, 912) + 0.05 * noise(places, 2.5, 913), 0) * (places[:, 0] > 1.0 + 3.0 * noise(places, 7, 914))


def calm(m, corners, away):
    """1 on the large planes of shoulder, ribs and thigh; 0 in the folds, on the neck and the head, on paws and tail, and round every wound."""
    flat = np.clip((m.flesh.shade(corners + 0.3 * away, away, (5.0, 11.0)) - 0.80) / 0.15, 0, 1)
    body = np.clip((corners[:, 1] + 78) / 14, 0, 1) * np.clip((corners[:, 2] - 26) / 12, 0, 1) * (1 - tail_of(corners))
    hurt = np.min([np.linalg.norm(corners - place, axis=1) / far for place, far, *_ in m.hot], 0)
    return flat * body * np.clip((hurt - 0.95) / 0.4, 0, 1)


def heats(m, corners, warning):
    """How hot each corner is. `warning` runs from 0 to 1 while the mortar loads: the places light up one after another, from the belly to the barrel."""
    heat = np.zeros(len(corners))
    for place, far, always, when, then in m.hot:
        most = always + (then - always) * float(np.clip((warning * 1.12 - when) / 0.12, 0, 1))
        heat = np.maximum(heat, most * np.clip(1.25 - np.linalg.norm(corners - place, axis=1) / far, 0, 1) ** 1.3)
    return heat


def colours(m, corners, away, warning=0.0):
    """As `colours` of the Imp: red how open, green how hot, blue how thick the ash, alpha how well the crust has held."""
    open_ = m.flesh.shade(corners + 0.3 * away, away, (3.0, 6.0, 12.0))
    heat = heats(m, corners, warning) * np.clip((0.86 - open_) * 2.8, 0, 1)
    heat *= np.clip(0.60 + 1.1 * noise(corners, 11, 903) + 0.35 * noise(corners, 3.5, 904), 0.05, 1)
    edge = np.clip((m.flesh.at(corners - 5.0 * away) / 5.0 + 1 - 0.10) / 0.35, 0, 1) * np.clip(away[:, 2] * 1.6 + 0.1, 0, 1)
    ash = np.clip(0.70 * away[:, 2] - 0.05 + 0.75 * noise(corners, 15, 905) + 0.3 * noise(corners, 5, 906), 0, 1) * np.clip(open_ * 1.4 - 0.2, 0, 1)
    ash = np.maximum(0.5 * ash, 0.85 * edge * np.clip(0.7 + 0.9 * noise(corners, 8, 909), 0, 1)) * np.clip((corners[:, 2] - 10) / 70, 0.1, 1)
    held = 0.26 + 0.46 * away[:, 2] + 0.80 * noise(corners, 15, 907) + 0.25 * noise(corners, 5, 908) + 0.35 * np.clip((corners[:, 2] - 95) / 35, -0.8, 1)
    # ON THE TAIL the plates have held and the gaps are flesh, whichever way they look: it is bent later.
    tail = np.clip((corners[:, 1] - 100) / 12, 0, 1)
    out = np.hypot(corners[:, 0], corners[:, 2] - shapes.ROOT[2]) / np.interp(corners[:, 1], shapes.STARTS[:-1], shapes.FAT)
    held = held * (1 - tail) + tail * (0.40 + 2.4 * (out - 0.93) + 0.45 * noise(corners, 9, 911))
    held -= 0.75 * np.clip((corners[:, 1] - shapes.GUN + 6) / 10, 0, 1)  # what has grown over the iron is raw flesh
    ash *= 1 - 0.55 * tail
    held -= 0.6 * np.clip(bareness(m, corners) * 2.2, 0, 1)  # round the bare bone the flesh is raw
    for eye in m.eyes:
        to = eye - corners
        far = np.linalg.norm(to, axis=1)
        heat = np.maximum(heat, 0.24 * np.clip(1 - (far - 2.4) / 5.0, 0, 1) ** 1.6 * np.clip(0.35 + (to * away).sum(1) / np.maximum(far, 1e-6), 0, 1))
    held = np.maximum(held, np.clip(heat * 5, 0, 1))
    # RED ABOVE 0.65 IS NO DARKER; it tells the skin how calm it is there: 1 on a large plane, 0.65 where all its grain shows.
    red = np.minimum(open_, 0.65) + 0.35 * calm(m, corners, away) * np.clip(open_ / 0.65, 0, 1) ** 4
    return np.stack((np.clip(red, 0, 1), heat, ash * (1 - np.clip(heat * 3, 0, 1)), 0.2 + 0.8 * np.clip(held, 0, 1)), 1)


def body(warning=0.0):
    """The flesh with all that grows from it, and the iron: for each its corners, faces, picture places, what the corners know, and the share of each bone."""
    m = shapes.made()
    corners, faces, places, away, known, skull = light_flesh(m, warning)
    share = shapes.weights(m.flesh.hung, corners, faces)
    corners = corners + away * (1.6 * (known[:, 3:] - 0.5))
    # THE TORN EDGE of the flesh stands above the bone and has a thickness: a wall goes from it down to the skull.
    edges = [(int(f[k]), int(f[(k + 1) % 3])) for f in faces for k in range(3)]
    there = set(edges)
    rims = [(a, b) for a, b in edges if (b, a) not in there]
    lifted = np.array(sorted({k for e in rims for k in e}))
    number = {int(k): len(corners) + n for n, k in enumerate(lifted)}
    raw = known[lifted] * (0.7, 0, 0, 0) + (0, 0, 0, 0.2)
    rows = [corners, corners[lifted] - 3.2 * away[lifted]], [tuple(map(int, f)) for f in faces], [tuple(map(tuple, p)) for p in places], [known, raw], [share, share[lifted]]
    x, y = pictures.BROKEN[0] + 0.05, pictures.BROKEN[1] + 0.05
    for a, b in rims:
        rows[1].append((b, a, number[a], number[b]))
        rows[2].append(((x + 0.03, y), (x, y), (x, y + 0.02), (x + 0.03, y + 0.02)))
    first = len(corners) + len(lifted)
    for piece in m.grown:
        sides, count = max(sides_for(piece.thick.max()), 14 * (piece.kind == "eye")), ROWS["horn on the head" if piece.kind == "horn" and piece.bone == "head" else piece.kind]
        points, quads, where = imp_models.light_grown(piece, sides, count, -np.pi / 2)
        out = points - np.repeat(points.reshape(count, sides, 3).mean(1), sides, 0)
        what = colours(m, points, out / (np.linalg.norm(out, axis=1, keepdims=True) + 1e-9))
        what[:, 0] = np.maximum(what[:, 0], 0.5)
        what[:, 1], what[:, 2], what[:, 3] = imp_models.EYES_HEAT * (piece.kind == "eye"), what[:, 2] * 0.4 * (piece.kind == "horn"), piece.kind != "eye"
        mine = np.zeros((len(points), len(shapes.BONES)))
        mine[:, shapes.BONES.index(piece.bone)] = 1
        rows[0].append(points)
        rows[1].extend(tuple(first + k for k in q) for q in quads)
        rows[2].extend(where)
        rows[3].append(what)
        rows[4].append(mine)
        first += len(points)
    flesh = np.vstack(rows[0]), rows[1], rows[2], np.vstack(rows[3]), np.vstack(rows[4])
    corners, faces, places, away, inner, share = sentinel_iron.made()
    open_ = m.flesh.shade(corners + 0.6 * away, away, (2.0, 5.0, 10.0)) * (1 - 0.15 * inner)
    known = np.stack((np.clip(open_, 0, 1), heats(m, corners, warning) * inner, 0 * inner, 1 + 0 * inner), 1)
    # THE BARE BONE goes with the iron, because it is on the iron's picture. Blue says which is which: 1 is bone.
    points, sides, laid, ways = skull
    one = np.ones(len(points))
    dark = m.flesh.shade(points + 1.5 * ways, ways, (3.0, 6.0, 12.0)) * np.clip((bareness(m, points) - 0.40) / 0.25, 0.15, 1)  # under the torn edge
    bones = shapes.weights(m.flesh.hung, points, [tuple(f) for f in sides])
    corners, away, known, share = (np.vstack(k) for k in ((corners, points), (away, ways), (known, np.stack((np.clip(dark, 0, 1), 0 * one, one, one), 1)), (share, bones)))
    faces, places = [*faces, *(tuple(int(k) + len(corners) - len(points) for k in f) for f in sides)], [*places, *(tuple(map(tuple, p)) for p in laid)]
    iron = corners, faces, places, known, share, away
    stays = [k for k, bone in enumerate(shapes.BONES) if bone.split("_")[0] in ("head", "jaw", "claws", "toes")]
    flesh, iron = ((*part[:4], share, *part[5:]) for part, share in zip((flesh, iron), stuck_parts.on_the_sentinel(flesh, iron, stays), strict=True))
    count = [sum(len(f) - 2 for f in part[1]) for part in (flesh, iron)]
    print("SM1 sentinel triangles: flesh", count[0], "iron", count[1], "together", sum(count), flush=True)
    return flesh, iron


def with_warning():
    """The body at rest and with the whole warning lit, and at which moment of the warning, 0 to 1, each corner lights up."""
    cold, lit, m = body(0.0), body(1.0), shapes.made()
    when = []
    for part in lit:
        best, first = np.zeros(len(part[0])), np.zeros(len(part[0]))
        for place, far, _, begins, then in m.hot:
            here = then * np.clip(1.25 - np.linalg.norm(part[0] - place, axis=1) / far, 0, 1)
            first, best = np.where(here > best, begins, first), np.maximum(here, best)
        when.append(first)
    return cold, lit, when


def forged(folder):
    """Black forged iron, from its three pictures; the slag deep inside glows where the corners are hot."""
    n = kit.Nodes("sentinel_iron")
    made = {}
    for name in ("colour", "normal", "rough_shade_heat"):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / f"sentinel_iron_{name}.png"), check_existing=True)
        if name != "colour":
            node.image.colorspace_settings.name = "Non-Color"
        made[name] = node.outputs[0]

    def three(socket):
        node = n.tree.nodes.new("ShaderNodeSeparateColor")
        n.put(node.inputs[0], socket)
        return node.outputs

    known = n.tree.nodes.new("ShaderNodeVertexColor")
    known.layer_name = "Col"
    open_, hot, bone = three(known.outputs[0])
    rough, shade, heat = three(made["rough_shade_heat"])
    red, green, blue = three(made["normal"])
    turned = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, part in enumerate((red, n.math("SUBTRACT", 1.0, green), blue)):
        n.put(turned.inputs[k], part)
    way = n.tree.nodes.new("ShaderNodeNormalMap")
    n.put(way.inputs["Color"], turned.outputs[0])
    dark = n.math("MULTIPLY", n.fit(open_, 0.05, 0.6), n.fit(shade, 0.1, 0.9))
    glow = n.math("MULTIPLY", hot, heat, clamp=True)
    n.set(Base_Color=n.mix((0.002, 0.002, 0.002), made["colour"], dark), Roughness=rough, Metallic=n.math("MULTIPLY", n.math("SUBTRACT", 1.0, bone), 0.75), Normal=way.outputs[0], Emission_Color=n.mix((0.55, 0.018, 0.002), (1.0, 0.26, 0.04), glow), Emission_Strength=n.math("MULTIPLY", glow, 4.0))
    return n.material


def greyed(material, tone=0.20):
    """The same surface with all its fine forms, but in one grey and without light of its own."""
    tree = material.node_tree
    skin = next(k for k in tree.nodes if k.type == "BSDF_PRINCIPLED")
    for name, value in (("Base Color", (tone, tone, tone, 1)), ("Emission Color", (0, 0, 0, 1)), ("Metallic", 0.0), ("Roughness", 0.55)):
        for joined in list(skin.inputs[name].links):
            tree.links.remove(joined)
        skin.inputs[name].default_value = value
    return material


def put(name, made, material, bones, place=(0, 0, 0), turn=0.0):
    corners, faces, places, known, share, *away = made
    thing = kit.new_mesh(name, rig.moved(corners, share, bones), faces)
    if len(thing.data.polygons) != len(faces):
        raise RuntimeError(f"{name}: Blender dropped a face, so its picture places no longer fit")
    if places:
        thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", np.array([p for f in places for p in f], np.float32).ravel())
    which = np.empty(len(thing.data.loops), int)
    thing.data.loops.foreach_get("vertex_index", which)
    thing.data.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", known[which].astype(np.float32).ravel())
    if away:  # how each corner looks outward is given, so that narrow edges look round
        thing.data.normals_split_custom_set_from_vertices(rig.looks(away[0], share, bones).tolist())
    thing.data.materials.append(material)
    thing.location, thing.rotation_euler = place, (0, 0, np.radians(turn))
    return thing


#: From where it is looked at: name, camera, at what, how wide, picture size.
VIEWS = {"side": ((-820, -30, 170), (0, 5, 150), 42, (1200, 900)), "near": ((-420, -560, 230), (0, 0, 130), 42, (1200, 900)), "back": ((-430, 560, 260), (0, 20, 130), 42, (1200, 900)), "left": ((420, -560, 230), (0, 0, 130), 42, (1200, 900)), "skull": ((190, -320, 125), (0, -130, 62), 34, (1200, 900)), "head": ((-170, -330, 125), (0, -130, 62), 34, (1200, 900))}


def look(folder, what):
    skins = [k for k in ("grey", "flesh", "black") if k in what] or ["grey"]
    postures = [k for k in rig.STANDS if k in what] or list(rig.STANDS)
    warm = {"bolt": 0.0, "mortar": 1.0}
    bodies = {posture: body(warm[posture]) for posture in postures}
    for skin in skins:
        for posture in postures:
            bones, made = rig.solve(rig.STANDS[posture]), bodies[posture]
            shared.stage(True)
            stuff = imp_models.material(folder, calm=CALM), forged(folder)
            if skin == "grey":
                stuff = tuple(greyed(k) for k in stuff)
            elif skin == "black":
                stuff = (kit.plain("black", (0, 0, 0), 1.0),) * 2
            things = [put(name, part, one, bones) for name, part, one in zip(("flesh", "iron"), made, stuff, strict=True)]
            spots = np.vstack([rig.moved(part[0], part[4], bones) for part in made])
            print("SM1 sentinel", posture, "wide", round(np.ptp(spots[:, 0])), "long", round(np.ptp(spots[:, 1])), "high", round(spots[:, 2].max()), "lowest", round(spots[:, 2].min(), 1), "mouth", rig.muzzle(bones)[0].round().tolist(), flush=True)
            for view, (eye, at, wide, size) in VIEWS.items():
                if view in what:
                    person = kit.person(place=(-20, -235, 0)) if view == "side" else []
                    kit.camera(eye, at, wide)
                    kit.picture(folder / f"{skin}_{posture}_{view}.png", size)
                    for part in person:
                        bpy.data.objects.remove(part)
            if "game" in what:
                for thing in things:
                    thing.rotation_euler = (0, 0, np.radians(38))
                kit.person(place=(195, -70, 0))
                kit.game_camera(800, (20, 0, 90))
                kit.picture(folder / f"{skin}_{posture}_game.png", (2880, 1620), (0.28, 0.18, 0.70, 0.86))


def ironwork(folder):
    """The iron alone, from two metres: in plain grey and as it is."""
    corners, faces, places, known, *rest = body(1.0)[1]
    own = [k for k, f in enumerate(faces) if known[f[0], 2] < 0.5]  # without the bare bone, which shares its picture
    iron = corners, [faces[k] for k in own], [places[k] for k in own], known, *rest
    bones = rig.solve(rig.Pose())
    bones |= {name: (np.eye(3), shapes.JOINTS[name] + (0, -shapes.GUN - 60, 40)) for name in ("gun",)}
    down = rig.nearest(rig.hangs(), np.array((0, 0, -1.0)))
    for name in ("chain_1", "chain_2"):
        above = shapes.parent(name)
        bones[name] = (down, bones[above][1] + bones[above][0] @ (shapes.JOINTS[name] - shapes.JOINTS[above]))
    for skin in ("grey", "iron"):
        shared.stage(True)
        put("iron", iron, greyed(forged(folder)) if skin == "grey" else forged(folder), bones)
        for view, (eye, at, wide) in {"mouth": ((95, 150, 175), (0, 32, 126), 50), "side": ((205, -20, 165), (0, 0, 118), 42), "other": ((-120, 130, 190), (0, 28, 126), 50)}.items():
            kit.camera(eye, at, wide)
            kit.picture(folder / f"alone_{skin}_{view}.png", (1200, 900))


def voidling(place, turn, folder=pathlib.Path("C:/om1_shots/v10")):
    """The Voidling as it stands in the game, for comparison."""
    sys.path.append("C:/om1/tools/models")
    import voidling_game

    old = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(folder / "Voidling_Idle.fbx"))
    move = next(k.animation_data.action for k in bpy.data.objects if k not in old and k.animation_data)
    for k in set(bpy.data.objects) - old:
        k.hide_render = True
    old = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(folder / "voidling_1.fbx"))
    new = set(bpy.data.objects) - old
    frame = next(k for k in new if k.type == "ARMATURE")
    frame.animation_data_create().action = move
    if hasattr(frame.animation_data, "action_slot") and move.slots:
        frame.animation_data.action_slot = move.slots[0]
    bpy.context.scene.frame_set(12)
    for k in new:
        if k.type == "MESH":
            k.data.materials.clear()
            k.data.materials.append(voidling_game.game_material(folder))
    holder = bpy.data.objects.new("voidling", None)
    bpy.context.scene.collection.objects.link(holder)
    for k in new:
        if k.parent is None:
            k.parent = holder
    holder.location, holder.rotation_euler = place, (0, 0, np.radians(turn))
    bpy.context.view_layer.update()
    seen = bpy.context.evaluated_depsgraph_get()
    high = max((k.evaluated_get(seen).matrix_world @ v.co).z for k in new if k.type == "MESH" for v in k.evaluated_get(seen).data.vertices)
    print("SM1 voidling high", round(high, 2), flush=True)
    return holder, high


def beside(folder, what):
    """Next to the Voidling, the middle imp and a man, all at the size they have in the game."""
    import imp_moves

    bodies = {k: body(w) for k, w in (("bolt", 0.0), ("mortar", 1.0))}
    for floor, light in (("light", True), ("dark", False)):
        for posture, made in bodies.items():
            shared.stage(light)
            bones = rig.solve(rig.STANDS[posture])
            for name, part, one in zip(("flesh", "iron"), made, (imp_models.material(folder, calm=CALM), forged(folder)), strict=True):
                put(name, part, one, bones, (0, 20, 0), 25)
            imp = imp_moves.Actor(folder, 1)
            imp.stands(imp_moves.moment("Wait", 0.4), (190, -40, 0), 30)
            holder, high = voidling((-190, -30, 0), 25)
            if high < 10:
                holder.scale = (100,) * 3
            kit.person(place=(290, 0, 0))
            kit.game_camera(800, (40, 0, 60))
            kit.picture(folder / f"beside_{posture}_{floor}.png", (2560, 1440), (0.24, 0.24, 0.76, 0.90))


def main():
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1 :]
    if what == "look":
        look(pathlib.Path(folder), rest)
    elif what == "beside":
        beside(pathlib.Path(folder), rest)
    elif what == "ironwork":
        ironwork(pathlib.Path(folder))


if __name__ == "__main__":
    main()
