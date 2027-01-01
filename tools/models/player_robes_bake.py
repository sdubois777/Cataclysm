"""The robes' light meshes with their pictures: what `gear_look_robes.py` hands to the export of every look (`player_gear_export.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py [--geometry] --background --factory-startup --python tools/models/player_robes_bake.py --
    B nets <bodies' folder> <work folder> <Sex> [which=Middle,Weight_Low,...]   the light nets on each body: `light_<Sex>_<which>.npz`; and once,
                                                      from the middle one: triangles, places in the pictures, weights: `light_<Sex>.npz`
    B bake <bodies' folder> <work folder> <Sex> [slots=Chest,...] [size=1.0]    `bake_<Sex>_<Slot>_<Solid|Soft>_<colour|normal|orm|wear>.png`
    python tools/models/player_robes_bake.py out <Look> <work folder> <out folder>    the export's pictures and page, and each set's `Wear` at half size
    B look <bodies' folder> <work folder> <Sex> [views=front,back] [poses=run 1,...] [which=Middle] [word=]   the light meshes in their pictures

ONE PICTURE FOR A SLOT AND MATERIAL. Every net stands apart from the others with its own fine pieces round it while it is baked, so that no
ray meets a neighbour. What is baked is THE CLEAN PIECE (`real_surfaces`, condition 1: hardly a thread is broken): its colour, its normal
with every fold and thread, occlusion with roughness and metal, and as a picture of its own HOW EARLY EACH PLACE WEARS: red rubbed, green
dirty, blue dry and cracked, and in alpha where gold thread lies.

THE LONG HANDWRAPS are nets of their own (`long_...`), slot `HandsLong`: `gear_look_robesbare.py` hands them on as a look of one slot.
"""

from __future__ import annotations

import dataclasses
import pathlib
import sys
import tempfile
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import player_clothes_body as pb  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_mended_pictures as mended  # noqa: E402
import player_robes_light as light  # noqa: E402

APART = 400.0
SIDES = {("Chest", light.SOFT): 4096, ("Belt", light.SOLID): 512}                # twice what the game gets, so that it is laid down finer than it is drawn
SIDE = 2048
REACH = {"Chest": 0.75, "Shoulders": 1.0, "Pants": 1.1, "Belt": 1.0, "Boots": 0.45, "Hands": 0.8, "HandsLong": 0.8, "Head": 0.3}
PASSES = ("colour", "orm", "wear", "gilt", "normal")
ENDS = export.ENDS


def fine_of(bodies, work, sex, which, tag="_m"):
    """(the body, what fell, every fine piece on it, the long handwraps too)."""
    import player_robes_real as real
    import player_robes_worn as worn

    body = pb.Body(pathlib.Path(bodies), sex, which)
    told = np.load(pathlib.Path(work) / f"robe_{sex}_{which}{tag}.npz")
    told = {k: told[k] for k in told.files}
    pieces, *_ = real.pieces_of(told, body, {})
    long = worn.handwraps(worn.Under(told, body, int(told["fine"])), long=True)
    return body, told, pieces | {f"long_{k}": v for k, v in long.items()}


def made_nets(told, pieces, counts):
    """The nets of one body, the long handwraps' among them. `counts` as in `player_robes_light.nets`."""
    out = light.nets(told, pieces, counts)
    for name in [n for n in pieces if n.startswith("long_")]:
        rows = counts.setdefault(name, int(round(light.shape_of(*pieces[name][:2])[0] / 64 * 11)) + 1)
        points, grid = light.sampled(*pieces[name][:2], light.spread(rows), (0, 0.1, 0.5, 0.9, 1) if "leather" not in name else (0, 0.1, 0.9, 1))
        out.append(light.Net(name, "HandsLong", light.SOFT, points, [light.Chart(name, grid)], (name,)))
    return out


def sets_of(some):
    """{(slot, material): (the nets' numbers, {(net, chart): rectangle in points}, the picture's side)}, laid out by the middle body."""
    out = {}
    for key in dict.fromkeys((net.slot, net.material) for net in some):
        side = SIDES.get(key, SIDE)
        numbers = [n for n, net in enumerate(some) if (net.slot, net.material) == key]
        groups = [{"key": ("net", n, name), "cm": wide, "most": (10 ** 6, 10 ** 6)} for n in numbers for name, wide in light.sizes(some[n]).items()]
        before, export.DENSEST, export.PAD = (export.DENSEST, export.PAD), 200.0, 8 * side // 2048 + 2
        try:
            dense = export.packed(groups, side)
        finally:
            export.DENSEST, export.PAD = before
        out[key] = numbers, {group["key"][1:]: group["rect"] for group in groups}, side
        print(f"## {key[0]} {key[1]}: {side} points, {len(groups)} rectangles, {dense:.1f} a cm, {sum(r[2] * r[3] for r in out[key][1].values()) / side ** 2:.0%} used", flush=True)
    return out


def places_of(net, number, rects, side, which, places):
    """The triangles' places in the picture [t, 3, 2], 0 to 1 from below left: columns across the rectangle, rows up it."""
    out = np.zeros((*places.shape[:2], 2))
    own = light.places_in(net)
    for k, chart in enumerate(net.charts):
        here = which == k
        x, y, wide, tall = rects[number, chart.name]
        across, up = own[chart.name]
        out[here, :, 0] = (x + across[places[here][..., 1]] * wide) / side
        out[here, :, 1] = 1.0 - (y + (1.0 - up[places[here][..., 0]]) * tall) / side
    return out


def nets(words):
    import player_clothes_worn as pw
    import player_robes_worn as worn

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, sex = (w for w in words if "=" not in w)
    work, counts = pathlib.Path(work), {}
    for body_ in dict.fromkeys(["Middle", *options.get("which", ",".join(ENDS)).split(",")]):
        body, told, pieces = fine_of(bodies, work, sex, body_)
        some = made_nets(told, pieces, counts)
        sets = sets_of(some) if body_ == "Middle" else None      # before the layers part: a point that moves must not move the pictures' layout
        flat = [dataclasses.replace(net) for net in some]
        joint = dict(zip(body.bones, body.joints, strict=True))
        limbs = {(limb, side): (joint[f"{a}_{s}"], joint[f"{b}_{s}"] - joint[f"{a}_{s}"])
                 for side, s in ((1, "l"), (-1, "r")) for limb, a, b in (("leg", "calf", "foot"), ("arm", "lowerarm", "hand"))}
        went = light.layered(some, limbs)
        np.savez_compressed(work / f"light_{sex}_{body_}.npz", **{net.name: net.points.astype(np.float32) for net in some})
        if body_ == "Middle":
            np.savez_compressed(work / f"flat_{sex}.npz", **{net.name: net.points.astype(np.float32) for net in flat})     # what is baked: on the fine piece
        if body_ == "Middle":
            kept, total = {}, {}
            held = worn.held_by(body, told, {net.name: (net.points,) for net in some if net.source is None and net.slot != "HandsLong"})
            skin = worn.KD(body.corners, body.weights)
            for n, net in enumerate(some):
                corners, which, places = light.corners_of(net)
                fine = [pieces[k] for k in pieces if k == net.name] or [pieces[net.name]]
                normals = [pb.normals_of(np.asarray(p), np.asarray(f)) for p, f, *_ in fine]
                corners, turned = light.turned_out(net, corners, which, (np.vstack([np.asarray(p) for p, *_ in fine]), np.vstack(normals)))
                places[turned] = places[turned][:, ::-1]
                _, rects, side = sets[net.slot, net.material]
                weights = held[net.name] if net.source is None and net.slot != "HandsLong" else skin(net.points) if net.source is None else held[net.name][net.source]
                kept |= {f"{net.name}/corners": corners, f"{net.name}/uv": places_of(flat[n], n, rects, side, which, places).astype(np.float32),
                         f"{net.name}/weights": pw.fewest(weights).astype(np.float32), f"{net.name}/slot": np.array([net.slot, net.material]), f"{net.name}/fine": np.array(net.fine)}
                total[net.slot] = total.get(net.slot, 0) + len(corners)
            np.savez_compressed(work / f"light_{sex}.npz", names=np.array([net.name for net in some]), bones=np.array(body.bones), **kept)
            print(f"## {sex}: {sum(v for k, v in total.items() if k != 'HandsLong')} triangles of at most {light.MOST}: {total}", flush=True)
        print(f"## nets {sex} {body_}: {sum(len(net.points) for net in some)} points in {len(some)} nets, set apart by at most {went:.2f} cm", flush=True)


def whole(path) -> dict:
    """A file's arrays, read at once: a bake that waits an hour must not hold the file open."""
    with np.load(path) as kept:
        return {name: kept[name] for name in kept.files}


def shown_as(what):
    """Turns every material of the scene to give off what is baked; answers how to turn them back."""
    import bpy

    back = []
    for material in bpy.data.materials:
        if not material.use_nodes or material.name.startswith("target"):
            continue
        tree = material.node_tree
        end = next((node for node in tree.nodes if node.type == "OUTPUT_MATERIAL"), None)
        skin = next((node for node in tree.nodes if node.type == "BSDF_PRINCIPLED"), None)
        if end is None or skin is None:
            continue
        glow = tree.nodes.new("ShaderNodeEmission")
        more = [glow]
        named = {node.label: node for node in tree.nodes if node.label}
        kept = lambda label, plain, colour=False, named=named: (named[label].outputs[2 if colour else 0] if label in named else plain)  # noqa: E731
        put = lambda socket, value, tree=tree: tree.links.new(value, socket) if hasattr(value, "is_output") else setattr(socket, "default_value", value)  # noqa: E731
        if what == "colour":
            put(glow.inputs["Color"], kept("clean colour", tuple(skin.inputs["Base Color"].default_value), True))
        elif what == "wear":
            put(glow.inputs["Color"], kept("wear", (0.0, 0.0, 0.0, 1.0)))
        elif what == "gilt":
            put(glow.inputs["Color"], kept("gilding", (0.0, 0.0, 0.0, 1.0)))
        else:
            joined, closed = tree.nodes.new("ShaderNodeCombineColor"), tree.nodes.new("ShaderNodeAmbientOcclusion")
            closed.samples, closed.inputs["Distance"].default_value = 16, 4.0
            more += [joined, closed]
            put(joined.inputs[0], closed.outputs["AO"])
            put(joined.inputs[1], kept("clean rough", float(skin.inputs["Roughness"].default_value)))
            put(joined.inputs[2], kept("clean metal", float(skin.inputs["Metallic"].default_value)))
            put(glow.inputs["Color"], joined.outputs[0])
        was = end.inputs["Surface"].links[0].from_socket
        tree.links.new(glow.outputs[0], end.inputs["Surface"])
        back.append((tree, end, was, more))

    def undo():
        for tree, end, was, more in back:
            tree.links.new(was, end.inputs["Surface"])
            for node in more:
                tree.nodes.remove(node)
    return undo


def bake(words):
    import blender_kit as kit
    import bpy
    import player_robes_real as real

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, sex = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    kit.fresh_scene()
    kit.use_graphics_card(16)
    bpy.context.scene.cycles.use_denoising = False
    start = time.time()
    body, told, pieces = fine_of(bodies, work, sex, "Middle")
    fine = real.dressed(pieces, told, body, 1.0)
    print(f"## the fine pieces stand, {time.time() - start:.0f} s", flush=True)
    baked(work, sex, fine, options, SIDES, REACH)


def baked(work, sex, fine, options, sides, reach, inside=None):
    """The pictures of the light nets in `work` from `fine`, {name: its object in the scene}; `sides` and `reach` as `SIDES` and `REACH`; a
    reach of several lengths is tried one after the other, each where those before met nothing. `inside`: the colour (0 to 255) the fine set shows from behind."""
    import blender_kit as kit
    import bpy

    start = time.time()
    kept, points = whole(work / f"light_{sex}.npz"), whole(work / f"flat_{sex}.npz")
    names = [str(n) for n in kept["names"]]
    target = bpy.data.materials.new("target")
    target.use_nodes = True
    picture = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = picture
    scene = bpy.context.scene
    how = scene.render.bake
    how.use_selected_to_active, how.use_clear, how.margin, how.margin_type, how.normal_g, how.normal_space = True, True, 12, "EXTEND", "POS_Y", "TANGENT"
    wanted = options.get("slots", ",".join(dict.fromkeys(str(kept[f"{n}/slot"][0]) for n in names))).split(",")
    sets = {}
    for name in names:
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        if slot in wanted:
            sets.setdefault((slot, material), []).append(name)
    for (slot, material), own in sets.items():
        side = int(sides.get((slot, material), SIDE) * float(options.get("size", 1.0)))
        for thing in list(bpy.data.objects):
            thing.hide_render = True
            thing.select_set(False)
        corners, places, at, count = [], [], [], 0
        for k, name in enumerate(own):
            shift = np.array((APART * k, 0.0, 0.0))
            corners.append(kept[f"{name}/corners"] + count)
            places.append(kept[f"{name}/uv"])
            at.append(points[name] + shift)
            count += len(points[name])
            begins = tuple(str(v) for v in kept[f"{name}/fine"])
            for piece, thing in fine.items():
                if piece in begins or piece.startswith(tuple(b for b in begins if b.endswith("_"))):
                    thing.location, thing.hide_render = shift.tolist(), False
                    thing.select_set(True)
        low = kit.new_mesh("low", np.vstack(at), np.vstack(corners))
        low.data.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(places).astype(np.float32).ravel())
        low.data.materials.append(target)
        low.data.polygons.foreach_set("use_smooth", [True] * len(low.data.polygons))
        low.select_set(True)
        bpy.context.view_layer.objects.active = low
        lengths = reach.get((slot, material), reach[slot])
        seen = {}
        for turn, far in enumerate(lengths if isinstance(lengths, tuple) else (lengths,)):
            how.cage_extrusion, how.max_ray_distance = far, 2.3 * far
            now = {}
            for what in PASSES:
                image = bpy.data.images.new(what, side, side, float_buffer=True, is_data=True)
                picture.image = image
                undo = shown_as(what) if what != "normal" else None
                scene.cycles.samples = 8 if what == "orm" else 4
                bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT")
                if undo:
                    undo()
                flat = np.empty(side * side * 4, np.float32)
                image.pixels.foreach_get(flat)
                now[what] = flat.reshape(side, side, 4)[::-1].copy()
                bpy.data.images.remove(image)
            print(f"## {slot} {material} from {far} cm: {time.time() - start:.0f} s", flush=True)
            if inside is not None:                                # a ray that began inside the cloth met its back: as if it had met nothing
                back = np.abs(export.to_shown(np.clip(now["colour"][..., :3], 0, 1)).astype(int) - inside).max(2) <= 2
                if export.MATERIALS[material] == "Soft":          # with its rim, mixed of both: on plain cloth a hole would be filled from it, dark
                    back = mended.wider(back, 3)
                for what in PASSES:
                    now[what][back] = 0.0
            if turn:                                              # what an earlier reach has seen stays
                new = ~((seen["colour"][..., :3].max(2) > 1e-5) | (seen["orm"][..., :3].max(2) > 1e-3))
                for what in PASSES:
                    seen[what][new] = now[what][new]
            else:
                seen = now
        bpy.data.objects.remove(low)
        stem = f"bake_{sex}_{slot}_{export.MATERIALS[material]}"
        missed = saved(work, stem, seen, covered(np.vstack(places), side))
        print(f"## baked {stem}: {side} points, {len(own)} nets, {missed:.2%} of what is read met nothing", flush=True)


def written(path, values):
    """[rows, columns, 3 or 4] of bytes as a PNG file, byte for byte: Blender's Python has no Pillow and its own writer changes colours by their alpha."""
    import struct
    import zlib

    high, wide, many = values.shape
    lines = np.concatenate([np.zeros((high, 1), np.uint8), values.reshape(high, -1)], 1).tobytes()
    out = b"\x89PNG\r\n\x1a\n"
    for kind, body in ((b"IHDR", struct.pack(">IIBBBBB", wide, high, 8, 2 if many == 3 else 6, 0, 0, 0)), (b"IDAT", zlib.compress(lines, 6)), (b"IEND", b"")):
        out += struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    path.write_bytes(out)


def covered(places, side):
    """[side, side]: the picture's points whose middle lies in a triangle of `places` [t, 3, 2]."""
    out = np.zeros((side, side), bool)
    p = np.stack([places[..., 0] * side - 0.5, (1 - places[..., 1]) * side - 0.5], -1)
    for a, b, c in p:
        area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(area) < 1e-9:
            continue
        (x0, y0), (x1, y1) = np.maximum(np.floor(np.minimum(np.minimum(a, b), c)), 0).astype(int), np.ceil(np.maximum(np.maximum(a, b), c)).astype(int) + 1
        x, y = np.meshgrid(np.arange(x0, min(x1, side)), np.arange(y0, min(y1, side)))
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / area
        v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / area
        out[y0:y0 + x.shape[0], x0:x0 + x.shape[1]] |= (u >= 0) & (v >= 0) & (u + v <= 1)
    return out


def filled(picture, hit, rounds=64):
    """`picture` where no ray met anything: from the nearest met places, step by step; further away the mean of all that was met."""
    picture, hit = np.where(hit[..., None], picture, 0.0), hit.copy()
    mean = picture[hit].mean(0)
    for _ in range(rounds):
        if hit.all():
            break
        near = {(step, axis): np.roll(hit, step, axis) for step, axis in ((1, 0), (-1, 0), (1, 1), (-1, 1))}
        rows, columns = np.nonzero(~hit & np.logical_or.reduce(list(near.values())))           # only the rim of what is known: a picture has 16 million points
        if not len(rows):
            break
        total, many = np.zeros((len(rows), picture.shape[2])), np.zeros(len(rows))
        for (step, axis), known in near.items():
            there = known[rows, columns]
            beside = picture[(rows - step) % hit.shape[0], columns] if axis == 0 else picture[rows, (columns - step) % hit.shape[1]]
            total += np.where(there[:, None], beside, 0.0)
            many += there
        picture[rows, columns] = total / many[:, None]
        hit[rows, columns] = True
    picture[~hit] = mean
    return picture


def saved(work, stem, seen, own):
    """The passes as four pictures; answers the share of the triangles' own places (`own`) where no ray met the fine piece. A miss is black in
    colour and in roughness, which no cloth is; its normal is flat and its alpha full, so neither tells it."""
    def eight(values):
        return np.rint(np.clip(values, 0, 1) * 255).astype(np.uint8)
    hit = (seen["colour"][..., :3].max(2) > 1e-5) | (seen["orm"][..., :3].max(2) > 1e-3)
    for what in PASSES:
        seen[what] = filled(seen[what], hit)
    normal = seen["normal"][..., :3]
    colour = np.concatenate([export.to_shown(np.clip(seen["colour"][..., :3], 0, 1)), np.full((*hit.shape, 1), 255)], 2)
    written(work / f"{stem}_colour.png", np.asarray(colour, np.uint8))
    written(work / f"{stem}_normal.png", eight(normal))
    written(work / f"{stem}_orm.png", eight(seen["orm"][..., :3]))
    written(work / f"{stem}_wear.png", eight(np.concatenate([seen["wear"][..., :3], seen["gilt"][..., :1]], 2)))
    return float((own & ~hit).sum() / max(own.sum(), 1))


def pictured(work, sex, slot, material):
    """A material that reads a set's four pictures as the game does."""
    import bpy

    out = bpy.data.materials.new(f"{slot} {material}")
    out.use_nodes = True
    nodes, links = out.node_tree.nodes, out.node_tree.links
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    read = {}
    for kind in ("colour", "normal", "orm"):
        read[kind] = nodes.new("ShaderNodeTexImage")
        read[kind].image = bpy.data.images.load(str(work / f"bake_{sex}_{slot}_{export.MATERIALS[material]}_{kind}.png"))
        read[kind].image.colorspace_settings.name = "sRGB" if kind == "colour" else "Non-Color"
    parts, bent = nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeNormalMap")
    links.new(read["colour"].outputs[0], skin.inputs["Base Color"])
    links.new(read["orm"].outputs[0], parts.inputs[0])
    links.new(parts.outputs[1], skin.inputs["Roughness"])
    links.new(parts.outputs[2], skin.inputs["Metallic"])
    links.new(read["normal"].outputs[0], bent.inputs["Color"])
    links.new(bent.outputs[0], skin.inputs["Normal"])
    return out


def look(words):
    import blender_kit as kit
    import bpy
    import gear_stage
    import player_clothes_worn as pw
    import player_robes_moves as robes_moves
    import player_robes_real as real

    pw.POSES.update(robes_moves.moves())
    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, sex = (w for w in words if "=" not in w)
    work, body_ = pathlib.Path(work), options.get("which", "Middle")
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 64)))
    body = pb.Body(pathlib.Path(bodies), sex, body_)
    kept, points = whole(work / f"light_{sex}.npz"), whole(work / f"light_{sex}_{body_}.npz")
    bare = "bare" in options
    names = [str(n) for n in kept["names"] if (str(kept[f"{n}/slot"][0]) in ("HandsLong", "Pants", "Boots") if bare else str(kept[f"{n}/slot"][0]) != "HandsLong")]
    low = body.corners[body.faces][:, :, 2] < 30
    faces = body.faces[~low.all(1)]
    if not bare:                                       # as the game hides the skin a piece covers whole: trunk, arms to the cuff, legs
        near = np.linalg.norm(body.corners - _near(points["coat"], body.corners), axis=1) < 5.0
        under = near & (body.corners[:, 2] < 146) & (np.abs(body.corners[:, 0]) < np.abs(points["cuff_left"][:, 0]).max() - 5) & (body.corners[:, 2] > 60)
        faces = faces[~under[faces].all(1)]
    skin = kit.new_mesh("skin", body.corners, faces)
    skin.data.materials.append(kit.plain("skin", *real.SKIN))
    things, made = {}, {}
    for name in names:
        key = tuple(str(v) for v in kept[f"{name}/slot"])
        made[key] = made.get(key) or pictured(work, sex, *key)
        thing = things[name] = kit.new_mesh(name, points[name], kept[f"{name}/corners"])
        thing.data.uv_layers.new(name="UVMap").data.foreach_set("uv", kept[f"{name}/uv"].ravel())
        thing.data.materials.append(made[key])
        thing.data.polygons.foreach_set("use_smooth", [True] * len(thing.data.polygons))
    aim = gear_stage.light()
    for pose in options.get("poses", "rest").split(","):
        if pose != "rest":
            frames = pw.frames_of(body, pose.replace("_", " "))
            moved = pw.posed(body.corners, body.weights, frames)
            floor = np.array((0, 0, moved[:, 2].min()))
            skin.data.vertices.foreach_set("co", (moved - floor).astype(np.float32).ravel())
            skin.data.update()
            for name, thing in things.items():
                thing.data.vertices.foreach_set("co", (pw.posed(points[name].astype(float), kept[f"{name}/weights"], frames) - floor).astype(np.float32).ravel())
                thing.data.update()
        for view in options.get("views", "front,back").split(","):
            for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
                bpy.data.objects.remove(thing)
            path = work / f"light_{sex}_{body_}_{pose.replace(' ', '_') + '_' if pose != 'rest' else ''}{view}{options.get('word', '')}.png"
            real.seen_from(aim, view, float(options.get("sun", 40.0)), path, int(options.get("wide", 800)))


def wear_cut(path, box, wide: int, tall: int):
    """The part `box` of a `Wear` picture: the three kinds of wear, and the alpha TURNED ROUND, 255 where no gold lies and 1 where it does. So a picture
    without an alpha (the leather's) says "no gold"; and none is 0, where the engine's import would take a neighbour's colour for the wear.
    COLOURS AND GOLD ARE CUT APART: made smaller as one, a picture loses its colours wherever its alpha is 0, and that is wherever no gold lies."""
    import io

    from PIL import Image

    def only(mode):
        held = io.BytesIO()
        picture.convert(mode).save(held, "PNG") if mode == "RGB" else picture.getchannel("A").save(held, "PNG")
        return held

    picture = Image.open(path).convert("RGBA")
    gold = np.clip(np.rint(export.cut_of(only("A"), box, wide, tall, "F")), 0, 255).astype(np.int16)
    return np.dstack([export.cut_of(only("RGB"), box, wide, tall, "RGBA")[..., :3], np.maximum(255 - gold, 1).astype(np.uint8)])


def whole_cloth(look_, to):
    """`look_.picture` for the writing of its pictures: of the slots in its `MENDED` the cloth's dark spots are filled first, the filled copies lie in `to`."""
    from PIL import Image

    given, known = look_.picture, {}

    def picture(where, sex, name):
        files = given(where, sex, name)
        if name.split("_")[2] not in getattr(look_, "MENDED", ()) or not name.endswith("_Soft"):
            return files
        if name not in known:
            some = {kind: np.array(Image.open(file)) for kind, file in files.items()}
            spots = mended.mend(some)
            for kind, one in some.items():
                Image.fromarray(one).save(to / files[kind].name)
            known[name] = {kind: to / file.name for kind, file in files.items()}
            print(f"## {name}: {len(spots)} dark spots filled, {sum(many for _, many, _ in spots)} points", flush=True)
        return known[name]

    return picture


def out(words):
    """The export's own pictures and page (`player_gear_export.pictures`), and beside them for every set `T_..._Wear.png` at half its size:
    how early each place is rubbed (red), dirty (green), dry (blue), and where NO gold thread lies (alpha). THE PAGE NAMES THEM UNDER `wear`,
    {look: picture}, apart from the three every place must have, so that an import which does not know them yet takes the page as it is."""
    import json

    from PIL import Image

    name, work, to = words[0], pathlib.Path(words[1]), pathlib.Path(words[2])
    look_ = export.look_of(name)
    folder = tempfile.TemporaryDirectory()
    look_.picture = whole_cloth(look_, pathlib.Path(folder.name))
    told = export.pictures(look_, work, to)
    told["wear"] = {}
    for sex in export.SEXES:
        for (slot, material), (_, groups, side, _) in export.sets_of(look_, work, sex, look_.pieces(work, sex, export.MIDDLE)).items():
            sheet = np.full((side, side, 4), (0, 0, 0, 255), np.uint8)
            for group in groups:
                x, y, wide, tall = group["rect"]
                file = look_.picture(work, sex, group["picture"])["wear"]
                sheet[y - export.PAD:y + tall + export.PAD, x - export.PAD:x + wide + export.PAD] = wear_cut(file, group["box"], wide, tall)
            wear = export.names(look_, slot, sex, material, "Wear")
            Image.fromarray(np.dstack([np.asarray(Image.fromarray(sheet[..., k]).resize((side // 2, side // 2), Image.BOX)) for k in range(4)])).save(to / f"{wear}.png")
            own = export.names(look_, slot, sex, material)
            told["wear"][own] = wear
            if neglect := getattr(look_, "NEGLECT", {}).get((slot, export.MATERIALS[material])):
                told.setdefault("neglect", {})[own] = neglect
            if bare := getattr(look_, "BARE", {}).get((slot, export.MATERIALS[material])):
                told.setdefault("bare", {})[own] = bare
            if (slot, material) in getattr(look_, "COMPOSED", {}):           # the engine adds to the roughness what the relief loses from afar
                told.setdefault("composed", {})[export.names(look_, slot, sex, material, "Masks")] = [export.names(look_, slot, sex, material, "Normal"), look_.COMPOSED[slot, material]]
    (to / f"{look_.NAME}.json").write_text(json.dumps(told, indent=1), encoding="utf-8")
    print(f"## {look_.NAME}: {len(told['pictures'])} pictures and {len(told['wear'])} of wear", flush=True)
    folder.cleanup()


def _near(points, places):
    from mathutils.kdtree import KDTree

    tree = KDTree(len(points))
    for i, q in enumerate(points):
        tree.insert(q, i)
    tree.balance()
    return np.array([tree.find(q)[0] for q in places])


if __name__ == "__main__":
    said = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    {"nets": nets, "bake": bake, "look": look, "out": out}[said[0]](said[1:])
