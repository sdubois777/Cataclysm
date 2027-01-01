"""Shell and thorns' light meshes with their pictures: what `gear_look_shell.py` hands to the export of every look (`player_gear_export.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py [--geometry] --background --factory-startup --python tools/models/player_shell_bake.py --
    B nets <bodies' folder> <the leather's work folder> <work folder> <Sex>      the fine pieces on the middle body (`fine_<Sex>.pkl`, outside git), the light nets
                                                      on all five (`light_<Sex>_<which>.npz`), and once triangles, places in the pictures, weights (`light_<Sex>.npz`)
    B bake <work folder> <Sex> [slots=Chest,...] [size=1.0]      `bake_<Sex>_<Slot>_<Solid|Soft>_<colour|normal|orm|wear>.png`
    python tools/models/player_robes_bake.py out Shell <work folder> <out folder>      the export's pictures and page, and each set's `Wear`

THE CASQUE IS BUILT ON THE SKULL NEARLY EVERY FACE OF A SEX HAS (`player_worn_on_heads.WHOSE`): that head's points stand in for the body's own head while it is made.
Every net stands apart from the others with its own fine piece round it while it is baked. What is baked is THE CLEAN PIECE and how early each place wears, as in
`player_robes_bake.py`, whose passes are used. BELLY BANDS AND SLEEVES ARE BAKED A FIFTH LIGHTER than the material says (`LIGHTER`): they lie in the shade of what
stands over them, and were lost in it.
"""

from __future__ import annotations

import dataclasses
import pathlib
import pickle
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import gear_look_shell as look  # noqa: E402
import player_both_sliders as both  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_robes_bake as rb  # noqa: E402
import player_robes_light as light  # noqa: E402
import player_shell_light as sl  # noqa: E402
import player_worn_on_heads as on_heads  # noqa: E402

LIGHTER, LIT = 1.22, ("band", "armband", "sleeve")
SIDES = {("Chest", light.SOLID): 4096, ("Chest", light.SOFT): 2048, ("Belt", light.SOLID): 512}
SIDE = 2048
#: cm the ray begins outside the light net: {how the piece's name begins: cm}; what is not named `PLAIN_REACH`
REACH = {"jerkin": 1.1, "neckcloth": 0.9, "trousers": 0.9, "wrap": 0.7, "shaft": 0.7, "shoe": 0.6, "glove": 0.6, "thumb": 0.35, "index": 0.35, "middle": 0.35, "ring": 0.35, "pinky": 0.35, "sleeve": 0.6,
         "sting": 0.25, "tooth": 0.2, "shield": 0.8, "wing": 0.6, "breast": 0.6, "shoulder0_": 0.7, "hip": 0.6}
PLAIN_REACH = 0.45
#: cm the shirt lies off the skin of the shoulder tops.
SHIRT = 0.12
#: The faces whose cheeks are broader than the common one's: the casque goes over them too. And the letters of each sex's faces.
WIDER = {"Man": ("ManK",), "Woman": ("WomanI", "WomanK")}
LETTERS = {"Man": "ABCDEFGHIJKLMNOP", "Woman": "ABCDEFGHIJKLM"}


def casque_on(bodies, body, trousers):
    """The casque on the skull nearly every face has, wide enough for the skulls of the few that have their own: where one of those stands further out, it
    is the one that is fitted. Eyes, brow and chin are the common face's."""
    import player_mail_laid as ml
    import player_shell_worn as worn

    faces = on_heads.WHOSE[body.sex], *on_heads.OTHERS[body.sex], *WIDER[body.sex]
    shapes, face_of = [look.with_head(body, face) for face in faces], ml.face_of
    common = pb.Body(bodies, body.sex, "Middle", shapes[0])
    every = pb.Body(bodies, body.sex, "Middle", np.vstack(shapes))
    every.faces = np.vstack([body.faces + k * len(body.corners) for k in range(len(shapes))])
    every.weights = np.vstack([body.weights] * len(shapes))
    every.arm = np.concatenate([body.arm] * len(shapes))
    ml.face_of = lambda _: face_of(common)
    try:
        return worn.build(every, trousers, ("HEAD",))
    finally:
        ml.face_of = face_of


#: From how far behind the middle of the casque's shell (cm) its inner side is left out.
BEHIND_THE_EAR = 1.0


def nets(words):
    bodies, leather, work, sex = (w for w in words if w != "again")
    bodies, work, start = pathlib.Path(bodies), pathlib.Path(work), time.time()
    body = pb.body_now(bodies, sex, "Middle")
    told = np.load(pathlib.Path(leather) / f"leather_{sex}_Middle_s5.npz")
    trousers = np.asarray(told["trousers"], float), np.asarray(told["trousers_faces"])
    kept_at = work / f"fine_{sex}.pkl"
    if "again" in words or not kept_at.exists():
        import player_shell_worn as worn            # needs Blender; all that comes after does not

        parts = worn.build(body, trousers, tuple(s for s in worn.SLOTS if s != "HEAD"))
        parts |= casque_on(bodies, body, trousers)
        kept_at.write_bytes(pickle.dumps(parts))
    parts = pickle.loads(kept_at.read_bytes())
    some, ways = sl.nets(parts, told)
    common = look.body(sex, "Middle")
    rb.SIDES, rb.SIDE = SIDES, SIDE
    sets = rb.sets_of(some)
    flat = [dataclasses.replace(net) for net in some]           # before the cloth is laid out of the skin: a point that moves must not move the pictures' layout
    print("## cloth on the middle body: skin stood %.2f cm out, %.2f left" % sl.out_of_the_skin(some, ways, common.corners, common.faces), flush=True)
    crown = common.corners[common.of_body:]
    middle = np.array([0.0, crown[crown[:, 2] > crown[:, 2].max() - 10][:, 1].mean(), crown[:, 2].max() - 10.0])
    heads = [on_heads.head(f"{sex}{letter}") for letter in LETTERS[sex]]
    heads = [head[(head[:, 2] > middle[2] - 15) & (np.linalg.norm(head - middle, axis=1) > 6)] for head in heads]
    print("## the casque lay %.2f cm in the widest of the faces" % sl.off_the_heads(some, heads, middle), flush=True)
    print("## a face stood %.2f cm out of the casque and the collar, %.2f left" % tuple(sl.out_of_the_faces(some, ways, [one["Middle"] for one in look.faces(sex)], common.faces, common.of_body)),
          flush=True)
    print("## the shoulders' shells lay %.2f cm in the skin" % sl.off_the_skin(some, common.corners, common.faces), flush=True)
    ends = {which: pb.body_now(bodies, sex, which).corners for which in rb.ENDS}
    shapes = sl.carried(some, body.corners, body.faces, ends, body.held(("hand", *pb.ARM[3:])) > 0.3)
    skins = {which: look.body(sex, which) for which in ("Middle", *rb.ENDS)}
    gone = [place for slot in look.HIDES for place in (*look.HIDES[slot], *look.COVERED.get(slot, ()))]
    its, shirt = sl.shirt_of(some, ways, common.corners, common.faces, both.triangles_of(export.drawn_skin(common, gone)))
    shapes = {"Middle": {net.name: net.points for net in some}, **shapes}
    for which, one in skins.items():
        looks = both.normals_of(one.corners, both.triangles_of(one.faces))[its]
        shapes[which]["shirt"], rim, hemmed = sl.turned_in(one.corners[its] + SHIRT * looks, looks, shirt)
    its, shirt = np.concatenate([its, its[rim]]), hemmed
    for which, points in {"Flat": {net.name: net.points for net in flat}, **shapes}.items():
        np.savez_compressed(work / f"light_{sex}_{which}.npz", **{name: p.astype(np.float32) for name, p in points.items()})
    held, kept, total = sl.weights_of(body, some), {}, {}
    for n, net in enumerate(some):
        corners, which, places = light.corners_of(net)
        if not ways[net.name]:
            corners, places = corners[:, ::-1], places[:, ::-1]
        if net.name.startswith("shield"):      # its inner side behind the ears: nobody sees it, and the test that asks for skin takes it for a shell the ear stands before
            own = net.points[corners]
            way, off = np.cross(own[:, 1] - own[:, 0], own[:, 2] - own[:, 0]), own.mean(1) - net.points.mean(0)
            stays = ((way[:, :2] * off[:, :2]).sum(1) > 0) | (off[:, 1] < BEHIND_THE_EAR) | (own[:, :, 2].max(1) > net.points[:, 2].max() - 9)
            corners, which, places = corners[stays], which[stays], places[stays]
        _, rects, side = sets[net.slot, net.material]
        kept |= {f"{net.name}/corners": corners, f"{net.name}/uv": rb.places_of(flat[n], n, rects, side, which, places).astype(np.float32), f"{net.name}/weights": held[net.name].astype(np.float32),
                 f"{net.name}/slot": np.array([net.slot, net.material]), f"{net.name}/fine": np.array(net.fine)}
        total[net.slot] = total.get(net.slot, 0) + len(corners)
    for side in ("1", "-1"):                                        # the sole is a rim round the foot: shut below, in the leather of the shoe's own underside
        net = next(net for net in some if net.name == "sole" + side)
        faces, across = sl.shut_below(net.points, net.charts[0].grid[0])
        shoe = kept[f"shoe{side}/uv"][shapes["Middle"][f"shoe{side}"][kept[f"shoe{side}/corners"]][:, :, 2].max(1) < 2.2]
        kept |= {f"sole{side}/corners": np.vstack([kept[f"sole{side}/corners"], faces]),
                 f"sole{side}/uv": np.vstack([kept[f"sole{side}/uv"], (np.median(shoe.reshape(-1, 2), axis=0) + (across - 0.5) * (0.03, 0.06)).astype(np.float32)])}
        total["Boots"] += len(faces)
    sleeve = kept["sleeve1/uv"].reshape(-1, 2)                     # the shirt is of the sleeve's linen: it reads a piece of the sleeve's pictures, laid on it from the front
    at, rim = shapes["Middle"]["shirt"][:, [0, 2]], (sleeve.min(0) * 0.6 + sleeve.max(0) * 0.4, np.ptp(sleeve, axis=0).min() * 0.2)
    at = rim[0] + (at - at.min(0)) / np.ptp(at, axis=0).max() * rim[1]
    at, lies = at[shirt], shapes["Middle"]["shirt"][shirt].mean(1)
    told = {}                                                       # and where the jerkin is the nearest cloth, it may look out of that: there each triangle takes the leather of the jerkin's next one
    for name in ("jerkin", "neckcloth", "sleeve1", "sleeve-1"):
        own = shapes["Middle"][name][kept[f"{name}/corners"]]
        asked = np.concatenate([own.mean(1), *(own[:, k] for k in range(3)), *((own[:, k] + own[:, k - 1]) / 2 for k in range(3))])
        far = np.linalg.norm(lies[:, None] - asked[None], axis=2)
        told[name] = far.min(1), far.argmin(1) % len(own)
    leather = np.flatnonzero(told["jerkin"][0] <= np.min([far for far, _ in told.values()], axis=0) + 1.0)
    at[leather] = kept["jerkin/uv"][told["jerkin"][1][leather]]
    kept |= {"shirt/corners": shirt, "shirt/uv": at.astype(np.float32), "shirt/weights": body.weights[its].astype(np.float32), "shirt/slot": np.array(["Chest", light.SOFT]),
             "shirt/fine": np.array([], str)}
    total["Chest"] += len(shirt)
    np.savez_compressed(work / f"light_{sex}.npz", names=np.array([*(net.name for net in some), "shirt"]), bones=np.array(body.bones), **kept)
    print(f"## {sex}: {sum(total.values())} triangles of at most {sl.MOST}: {total}; {time.time() - start:.0f} s", flush=True)
    off = {}
    for net in some:                                     # whether each net looks the way its fine piece does
        corners = kept[f"{net.name}/corners"]
        own = {name: parts[name] for name in parts if name.startswith(net.fine[0]) and (name == net.name or net.name == "jerkin" and name == "jerkin")}
        fine = own[net.name]
        tree = on_kd(fine["points"])
        normals = pb.normals_of(np.asarray(fine["points"]), np.asarray(fine["faces"]))
        p = net.points[corners]
        way = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
        seen = np.array([normals[tree.find(q)[1]] for q in p.mean(1)])
        wrong = (way * seen).sum(1) < 0
        off[net.name] = float(np.linalg.norm(way[wrong], axis=1).sum() / 2), float(np.linalg.norm(way, axis=1).sum() / 2)
    print("## turned against the fine piece, cm2 (of): ", {k: (round(a, 1), round(b)) for k, (a, b) in off.items() if a > 0.02 * b}, flush=True)


def on_kd(points):
    from mathutils.kdtree import KDTree

    tree = KDTree(len(points))
    for i, q in enumerate(points):
        tree.insert(q, i)
    tree.balance()
    return tree


def lit(look):
    return dataclasses.replace(look, tone=tuple(LIGHTER * k for k in look.tone))


def fine_things(parts):
    """The fine pieces in the scene with their own materials, condition 1."""
    import bpy
    import player_shell_real as real

    given, out = dict(real.LOOKS), {}
    for group, some in (("lit", {k: v for k, v in parts.items() if k.startswith(LIT)}), ("plain", {k: v for k, v in parts.items() if not k.startswith(LIT)})):
        real.LOOKS = {k: lit(v) for k, v in given.items()} if group == "lit" else given
        before = set(bpy.data.objects), set(bpy.data.materials)
        real.dressed(some, _Nobody, 1.0)
        out |= {t.name: t for t in bpy.data.objects if t not in before[0] and t.name in some}
        for material in set(bpy.data.materials) - before[1] if group == "lit" else ():
            if material.name.startswith("shell"):
                tree = material.node_tree
                node = next(n for n in tree.nodes if n.label == "clean colour")
                was = node.inputs[6].links[0].from_socket if node.inputs[6].is_linked else None
                more = tree.nodes.new("ShaderNodeVectorMath")
                more.operation, more.inputs["Scale"].default_value = "SCALE", LIGHTER
                tree.links.new(was, more.inputs[0])
                for k in (6, 7):
                    tree.links.new(more.outputs[0], node.inputs[k])
    real.LOOKS = given
    return out


class _Nobody:
    """The stage wants a body to dress; while the pieces are baked there is none."""
    corners, faces = np.array([(0.0, 0.0, -900.0), (1.0, 0.0, -900.0), (0.0, 1.0, -900.0)]), np.array([(0, 1, 2)])


def bake(words):
    import blender_kit as kit
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, sex = (w for w in words if "=" not in w)
    work, start = pathlib.Path(work), time.time()
    kit.fresh_scene()
    kit.use_graphics_card(16)
    scene = bpy.context.scene
    scene.cycles.use_denoising = False
    parts = pickle.loads((work / f"fine_{sex}.pkl").read_bytes())
    kept, points = rb.whole(work / f"light_{sex}.npz"), rb.whole(work / f"light_{sex}_Flat.npz")      # as they lay on the fine pieces
    names = [str(n) for n in kept["names"]]
    fine = fine_things(parts)
    print(f"## {len(fine)} fine pieces stand, {time.time() - start:.0f} s", flush=True)
    target = bpy.data.materials.new("target")
    target.use_nodes = True
    picture = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = picture
    how = scene.render.bake
    how.use_selected_to_active, how.margin, how.margin_type, how.normal_g, how.normal_space = True, 12, "EXTEND", "POS_Y", "TANGENT"
    sets = {}
    for name in names:
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        if name == "shirt":
            continue
        if slot in options.get("slots", ",".join(light.SLOTS)).split(","):
            sets.setdefault((slot, material), []).append(name)
    for (slot, material), own in sets.items():
        side = int(SIDES.get((slot, material), SIDE) * float(options.get("size", 1.0)))
        for thing in bpy.data.objects:
            thing.hide_render = True
        groups, k = {}, 0
        for name in own:
            groups.setdefault(REACH.get(sl.begins(name, REACH), PLAIN_REACH), []).append(name)
        lows = []
        for reach, some in groups.items():
            corners, places, at, count, mine = [], [], [], 0, []
            for name in some:
                shift = np.array((rb.APART * (k % 12), rb.APART * (k // 12), 0.0))
                k += 1
                corners.append(kept[f"{name}/corners"] + count)
                places.append(kept[f"{name}/uv"])
                at.append(points[name] + shift)
                count += len(points[name])
                for begin in (str(v) for v in kept[f"{name}/fine"]):
                    for piece, thing in fine.items():
                        if piece == name or (begin != name and piece.startswith(begin)):
                            thing.location, thing.hide_render = shift.tolist(), False
                            mine.append(thing)
            low = kit.new_mesh("low", np.vstack(at), np.vstack(corners))
            low.data.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(places).astype(np.float32).ravel())
            low.data.materials.append(target)
            low.data.polygons.foreach_set("use_smooth", [True] * len(low.data.polygons))
            lows.append((low, reach, mine))
        seen = {}
        for what in rb.PASSES:
            image = bpy.data.images.new(what, side, side, float_buffer=True, is_data=True)
            picture.image = image
            undo = rb.shown_as(what) if what != "normal" else None
            scene.cycles.samples = 8 if what == "orm" else 4
            for number, (low, reach, mine) in enumerate(lows):
                for thing in bpy.data.objects:
                    thing.select_set(False)
                for thing in (*mine, low):
                    thing.select_set(True)
                bpy.context.view_layer.objects.active = low
                how.use_clear, how.cage_extrusion, how.max_ray_distance = number == 0, reach, 2.4 * reach
                bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT")
            if undo:
                undo()
            flat = np.empty(side * side * 4, np.float32)
            image.pixels.foreach_get(flat)
            seen[what] = flat.reshape(side, side, 4)[::-1]
            bpy.data.images.remove(image)
        for low, *_ in lows:
            bpy.data.objects.remove(low)
        stem = f"bake_{sex}_{slot}_{rb.export.MATERIALS[material]}"
        missed = rb.saved(work, stem, seen, rb.covered(np.vstack([kept[f"{name}/uv"] for name in own]), side))
        print(f"## baked {stem}: {side} points, {len(own)} nets, {missed:.2%} of what is read met nothing, {time.time() - start:.0f} s", flush=True)


if __name__ == "__main__":
    said = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    {"nets": nets, "bake": bake}[said[0]](said[1:])
