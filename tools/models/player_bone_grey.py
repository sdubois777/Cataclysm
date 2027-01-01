"""Bone and grave linen in plain grey: the whole figure with all seven pieces, or some of them.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_bone_grey.py --
    B <work folder> <Sex> [views=front,side,back,head,...] [slots=HEAD,...] [under=<the linen's folder>] [iron=<files of another set's pieces>,...] [pose=down] [file=first|worn] [wide=900] [word=_x]

Each stuff has its own grey, as light or dark as it will be, and no colour. Views, lamps and floor are the mail's (`player_mail_grey`), with some of
this look's own; `game` and `gameback` are the game's camera on the calibrated stage. `pose=down`: the arms hang as in the game's standing pose.
"""

from __future__ import annotations

import math
import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import gear_stage  # noqa: E402
import player_bone_cloth as bc  # noqa: E402
import player_bone_worn as worn  # noqa: E402
import player_clothes_worn as pw  # noqa: E402
import player_mail_grey as mg  # noqa: E402
import player_shell_real as real  # noqa: E402

GREY = {"skin": (0.34, 0.6), "bone": (0.45, 0.5), "sinew": (0.36, 0.6), "silver": (0.25, 0.4), "linen": (0.22, 0.95), "thread": (0.20, 0.95), "cord": (0.15, 0.9), "leather": (0.06, 0.66), "hide": (0.05, 0.66), "dark": (0.03, 0.8),
        "strap": (0.10, 0.6), "shirt": (0.45, 0.95), "iron": (0.22, 0.42)}
#: turn of the figure, place looked at, how far away, the camera's height over it, how wide in cm, height of the picture in widths
NEAR = {"nape": (190.0, (0, 6.0, 152.0), 150.0, 230.0, 30.0, 1.0), "flank": (128.0, (0, 0, 124.0), 300.0, 20.0, 50.0, 1.0), "flank2": (-118.0, (0, 0, 124.0), 300.0, 20.0, 50.0, 1.0), "head": (24.0, (0, 0, 164.0), 260.0, 8.0, 46.0, 1.0), "headback": (200.0, (0, 0, 156.0), 260.0, 30.0, 56.0, 1.0), "waist": (12.0, (0, 0, 102.0), 300.0, 20.0, 56.0, 1.0), "hand": (62.0, (47.0, -14.0, 106.0), 300.0, 40.0, 44.0, 1.0),
        "foot": (38.0, (0, 0, 21.0), 300.0, 70.0, 58.0, 1.0), "backnear": (180.0, (0, 0, 124.0), 300.0, 20.0, 62.0, 1.0), "chest": (14.0, (0, 0, 130.0), 300.0, 12.0, 58.0, 1.0), "shoulder": (140.0, (20.0, 3.0, 145.0), 300.0, 80.0, 44.0, 1.0),
        "spine": (165.0, (0.0, 12.0, 128.0), 300.0, 40.0, 24.0, 1.0), "legs": (110.0, (0, 0, 72.0), 320.0, 20.0, 74.0, 1.0), "headfront": (0.0, (0, 0, 156.0), 260.0, 2.0, 62.0, 1.0), "headside": (90.0, (0, 0, 156.0), 260.0, 4.0, 62.0, 1.0),
        "headbehind": (180.0, (0, 0, 156.0), 260.0, 6.0, 62.0, 1.0), "palm": (-60.0, (47.0, -14.0, 106.0), 300.0, -20.0, 40.0, 1.0)}
ARMS_DOWN = [("upperarm_l", (0, 1, 0), 27), ("upperarm_r", (0, 1, 0), -27), ("lowerarm_l", (1, 0, 0), 8), ("lowerarm_r", (1, 0, 0), 8)]
STIFF = ("bone", "sinew", "silver")


def hung(body, parts):
    """The body and all parts with the arms hanging: what is stiff moves as one, what is soft as the skin under it."""
    from mathutils import Vector
    from mathutils.kdtree import KDTree

    pw.POSES["down"] = ARMS_DOWN
    frames = pw.frames_of(body, "down")
    of_face = lambda q: body.weights[body.faces[body.skin_tree.find_nearest(Vector(q))[2]]].mean(0)  # noqa: E731

    def eased_weights(points, far):
        """Weights that change gently: read at places about `far` cm apart, averaged with their neighbours, then mixed for every point."""
        places = np.array(list({tuple(v): q for v, q in zip(np.round(points / far).astype(int).tolist(), points, strict=True)}.values()))
        raw, tree = np.array([of_face(q) for q in places]), KDTree(len(places))
        for i, q in enumerate(places):
            tree.insert(Vector(q), i)
        tree.balance()
        calm = np.array([raw[[i for _, i, _ in tree.find_range(Vector(q), 2.2 * far)]].mean(0) for q in places])

        def read(p):
            out = np.empty((len(p), calm.shape[1]), np.float32)
            for i, q in enumerate(p):
                near = tree.find_n(Vector(q), 5)
                share = np.array([1 / (d + 0.15 * far) ** 2 for _, _, d in near])
                out[i] = share @ calm[[k for _, k, _ in near]] / share.sum()
            return out
        return read

    family = lambda name: name[:-8] if name.endswith("_threads") else name  # noqa: E731   loose threads go with their linen
    readers = {}
    for name, part in parts.items():
        p = part["points"]
        if part["kind"] in STIFF:
            w = np.mean([of_face(q) for q in p[:: max(len(p) // 40, 1)]], 0)
            part["points"] = pw.posed(p, np.broadcast_to(w, (len(p), len(w))), frames)
            continue
        if family(name) not in readers:
            whole = parts.get(family(name), part)["points"].copy()
            readers[family(name)] = eased_weights(whole[:: max(len(whole) // 60000, 1)], 1.6)
        for a in range(0, len(p), 200000):
            part["points"][a : a + 200000] = pw.posed(p[a : a + 200000], readers[family(name)](p[a : a + 200000]), frames)
    return pw.posed(body.corners, body.weights, frames)


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, sex = (w for w in words if "=" not in w)
    wide, word, slots = int(options.get("wide", 900)), options.get("word", ""), options.get("slots", ",".join(worn.SLOTS)).split(",")
    body, began = bc.Person(worn.BODIES, work, sex), time.time()
    parts, _ = worn.parts_of(pathlib.Path(work) / f"{options.get('file', 'worn')}_{sex}.npz")
    parts = {k: v for k, v in parts.items() if v["slot"] in slots}
    if "trousers" in parts and "BOOTS" in slots and any(v["slot"] == "BOOTS" for v in parts.values()):
        p, faces = parts["trousers"]["points"], parts["trousers"]["faces"]
        parts["trousers"]["faces"] = faces[p[faces][..., 2].max(1) > worn.BOOT_TOP - 4.0]
    corners = body.corners
    if options.get("pose") == "down":
        corners = hung(body, parts)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 48)))
    looks = {k: kit.plain(k, (c, c, c), rough) for k, (c, rough) in GREY.items()}
    kit.new_mesh("skin", corners, body.faces).data.materials.append(looks["skin"])
    real.others(options, f"{sex}_Middle", looks["shirt"], looks["iron"])
    for key, part in parts.items():
        thing = real.mesh_of(key, part["points"], part["faces"])
        thing.data.materials.append(looks[part["kind"]])
        if part["kind"] == "linen" and key.startswith(("linen_", "strip_")):
            solid = thing.modifiers.new("thick", "SOLIDIFY")
            solid.thickness, solid.offset, solid.use_even_offset = 0.09, 0.0, False
    print("## loaded", len(parts), "parts", round(time.time() - began), "s", flush=True)
    fixed = set(bpy.data.objects)
    for view in options.get("views", "front,side,back").split(","):
        for thing in set(bpy.data.objects) - fixed:
            bpy.data.objects.remove(thing)
        out = pathlib.Path(work) / f"grey_{sex}{word}_{view}.png"
        if view.startswith("game"):
            far, steep, degrees, dots = mg.GAME
            turn = {"game": 25.0, "gameback": 205.0}[view]
            aim = gear_stage.light()
            kit.camera(mg.turned((0, -far * math.cos(math.radians(steep)), 90 + far * math.sin(math.radians(steep))), turn), (0, 0, 90), degrees)
            aim(40.0 - turn)
            kit.picture(out, (dots, dots), look=gear_stage.LOOK)
            bpy.context.scene.world = None
            shown = bpy.context.scene.view_settings
            shown.view_transform, shown.exposure = "AgX", 0.0
            continue
        if view in NEAR:
            turn, at, far, over, width, tall = NEAR[view]
        else:
            turn, high, far, over, width, tall = mg.VIEWS[view]
            at = (0, 0, high)
        kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False).data.materials.append(kit.plain("floor", (0.05,) * 3, 0.9))
        kit.background((0.5, 0.5, 0.5), 0.25)
        for lamp, aim_at, size, watts in (((-230, -260, 300), 95, 150, 230), ((300, -120, 120), 80, 220, 60), ((120, 320, 260), 110, 160, 150)):
            kit.lamp(mg.turned(lamp, turn), (0, 0, aim_at), size, watts, (1.0, 1.0, 1.0))
        kit.camera(np.array(mg.turned((0, -far, over), turn)) + at, at, 2 * math.degrees(math.atan(0.5 * width / far)))
        kit.picture(out, (wide, int(wide * tall)))
    print("## made", word, options.get("views", ""), round(time.time() - began), "s", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
