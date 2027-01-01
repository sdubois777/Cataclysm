"""Bone and grave linen's pictures: what the light nets of `player_bone_light.py` are seen with in the game.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_bone_bake.py --
        <folder of worn_<Sex>.npz> <work folder> <Sex> [slots=Chest,...] [size=1.0]      `bake_<Sex>_<Slot>_<Solid|Soft>_<colour|normal|orm|wear>.png`
    python tools/models/player_robes_bake.py out Bone <work folder> <out folder>      the export's pictures and page, and each set's `Wear`

Every net stands apart from the others with its own fine piece and what is tied onto it (`player_bone_light.ON_IT`) while it is baked: the sinew round a rib and the ties across the coat are in
the pictures of what they lie on. WHAT STANDS OVER A PIECE AND NEVER LEAVES IT SHADES IT (`SHADED`): the coat is darker along its ribs. What is baked is THE CLEAN PIECE and how early each place
wears, as in `player_robes_bake.py`, whose passes are used.
"""

from __future__ import annotations

import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_bone_light as bl  # noqa: E402
import player_robes_bake as rb  # noqa: E402

#: cm the ray begins outside the light net: {how the piece's name begins: cm}
REACH = {"coat": 1.0, "placket": 0.5, "trousers": 0.9, "linen_": 0.8, "nape": 0.8, "outer": 0.8, "strip_": 0.7, "shin_end": 0.7, "yoke": 0.9, "roll": 0.8, "shaft": 0.7, "foot": 0.7, "sole": 0.4, "shin_": 0.7, "winding": 0.7, "forearm": 0.6,
         "palm": 0.6, "cord": 0.7, "teeth_cord": 0.25, "cord_tassel": 0.9, "band": 0.35, "rib": 0.55, "vertebra": 0.7, "fan": 0.55, "jaw": 0.5, "tooth": 0.3}
PLAIN_REACH = 0.4
SHADED = {"coat": ("rib_", "vertebra_"), "linen_2_left": ("fan_0_left", "fan_1_left", "fan_2_left", "fan_3_left"), "linen_2_right": ("fan_0_right", "fan_1_right", "fan_2_right", "fan_3_right")}
#: The coat's leather is never smoother than this: on the breast it shone like wet hide.
DULL = 0.62


def standing(some):
    """Copies of fine pieces in the scene, `some` [(piece, how far away)], as ONE thing: a bake asks every thing there is for each point of the picture."""
    import bpy

    scene, whole = bpy.context.scene.collection.objects, []
    for thing, shift in some:
        scene.link(thing)
        thing.location = shift.tolist()
        bpy.context.view_layer.update()
        if thing.modifiers:                                        # a linen sheet gets its thickness
            mesh = bpy.data.meshes.new_from_object(thing.evaluated_get(bpy.context.evaluated_depsgraph_get()), preserve_all_data_layers=True, depsgraph=bpy.context.evaluated_depsgraph_get())
        else:
            mesh = thing.data.copy()
        scene.unlink(thing)
        copy = bpy.data.objects.new("of it", mesh)
        copy.location = shift.tolist()
        whole.append(copy)
    for thing in scene:
        thing.select_set(False)
    for thing in whole:
        scene.link(thing)
        thing.select_set(True)
    bpy.context.view_layer.objects.active = whole[0]
    if len(whole) > 1:
        bpy.ops.object.join()
    return whole[0]


def heels_closed(pictures, kept, side):
    """The shoe's fine net is tucked in at the heel, so the small star that shuts the light one read the black inside of that tuck: it takes the picture's row beside it."""
    for name in (str(n) for n in kept["names"] if str(n).startswith("foot")):
        star = (kept[f"{name}/corners"] < 32).all(1)                              # the net's first two rows, `GRIDS`
        places = kept[f"{name}/uv"][star].reshape(-1, 2)
        (left, low), (right, high) = places.min(0), places.max(0)
        row = int((1 - high) * side) - 3
        across = slice(int(left * side), int(np.ceil(right * side)) + 1)
        for picture in pictures:
            picture[row:int((1 - low) * side) + 13, across] = picture[row - 1, across]


def main(words):
    import blender_kit as kit
    import bpy
    import player_bone_real as real

    options = dict(w.split("=", 1) for w in words if "=" in w)
    fine_, work, sex = (w for w in words if "=" not in w)
    work, start = pathlib.Path(work), time.time()
    kit.fresh_scene()
    kit.use_graphics_card(16)
    scene = bpy.context.scene
    scene.cycles.use_denoising = False
    kept, points = rb.whole(work / f"light_{sex}.npz"), rb.whole(work / f"light_{sex}_Flat.npz")
    names, sets = [str(n) for n in kept["names"]], {}
    for name in names:
        slot, material = (str(v) for v in kept[f"{name}/slot"])
        if slot in options.get("slots", ",".join(rb.light.SLOTS)).split(","):
            sets.setdefault((slot, material), []).append(name)
    for slots in ("HEAD,SHOULDERS,CHEST,HANDS,BELT,PANTS", "BOOTS"):              # apart: beside the boots the trousers are cut off at the calf
        real.dressed(fine_, sex, 1.0, {"slots": slots})
    fine = {t.name: t for t in bpy.data.objects if t.type == "MESH" and not t.name.startswith(("skin", "holes"))}
    for thing in list(scene.collection.objects):                                # out of the scene, until a piece needs them: what stands there slows every pass
        scene.collection.objects.unlink(thing)
    print(f"## {len(fine)} fine pieces stand, {time.time() - start:.0f} s", flush=True)
    target = bpy.data.materials.new("target")
    target.use_nodes = True
    picture = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = picture
    how = scene.render.bake
    how.use_selected_to_active, how.margin, how.margin_type, how.normal_g, how.normal_space = True, 12, "EXTEND", "POS_Y", "TANGENT"
    for (slot, material), own in sets.items():
        side = int(bl.SIDES.get((slot, material), bl.SIDE) * float(options.get("size", 1.0)))
        groups, lows, k = {}, [], 0
        for name in own:
            groups.setdefault(REACH.get(bl.begins(name, REACH), PLAIN_REACH), []).append(name)
        for reach, some in groups.items():                            # one net of all that the same ray reaches, each piece standing by itself
            corners, places, at, count, mine = [], [], [], 0, []
            for name in some:
                shift = np.array((rb.APART * (k % 12), rb.APART * (k // 12), 0.0))
                k += 1
                corners.append(kept[f"{name}/corners"] + count)
                places.append(kept[f"{name}/uv"])
                at.append(points[name] + shift)
                count += len(points[name])
                shade = tuple(SHADED.get(bl.begins(name, SHADED), ()))
                mine += [(fine[str(v)], shift) for v in kept[f"{name}/fine"]]
                if shade:
                    standing([(thing, shift) for piece, thing in fine.items() if piece.startswith(shade)])
            low = kit.new_mesh("low", np.vstack(at), np.vstack(corners))
            low.data.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(places).astype(np.float32).ravel())
            low.data.materials.append(target)
            low.data.polygons.foreach_set("use_smooth", [True] * len(low.data.polygons))
            lows.append((low, reach, standing(mine)))
        out = {}
        out["gilt"] = np.zeros((side, side, 4), np.float32)                     # there is no gold on this set
        for what in (w for w in rb.PASSES if w != "gilt"):
            image = bpy.data.images.new(what, side, side, float_buffer=True, is_data=True)
            picture.image = image
            undo = rb.shown_as(what) if what != "normal" else None
            scene.cycles.samples = 8 if what == "orm" else 4
            for number, (low, reach, mine) in enumerate(lows):
                for thing in bpy.context.scene.collection.objects:
                    thing.select_set(False)
                for thing in (mine, low):
                    thing.select_set(True)
                bpy.context.view_layer.objects.active = low
                how.use_clear, how.cage_extrusion, how.max_ray_distance = number == 0, reach, 2.4 * reach
                began = time.time()
                bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT")
                print(f"# {slot} {material} {what} {number}: {time.time() - began:.1f} s", flush=True)
            if undo:
                undo()
            flat = np.empty(side * side * 4, np.float32)
            image.pixels.foreach_get(flat)
            out[what] = flat.reshape(side, side, 4)[::-1].copy()
            bpy.data.images.remove(image)
        for thing in list(scene.collection.objects):
            if thing.name not in fine:
                mesh = thing.data
                bpy.data.objects.remove(thing)
                bpy.data.meshes.remove(mesh)
        if slot == "Chest" and material == rb.light.SOFT:
            leather = out["orm"][..., 1] > 1e-3
            out["orm"][..., 1][leather] = np.maximum(out["orm"][..., 1][leather], DULL)
        if slot == "Boots" and material == rb.light.SOFT:
            heels_closed(list(out.values()), kept, side)
        if material == rb.light.SOLID:                     # the game's hard parts rust where they break, and shine where they are rubbed: bone does not
            out["wear"][..., 2] = 0.0
            out["wear"][..., 0] *= 0.75
        stem = f"bake_{sex}_{slot}_{rb.export.MATERIALS[material]}"
        missed = rb.saved(work, stem, out, rb.covered(np.vstack([kept[f"{name}/uv"] for name in own]), side))
        print(f"## baked {stem}: {side} points, {len(own)} nets, {missed:.2%} of what is read met nothing, {time.time() - start:.0f} s", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
