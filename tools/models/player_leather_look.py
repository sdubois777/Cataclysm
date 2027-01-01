"""The leather outfit in plain grey on a body: whole figure from the front, the side and the back.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_leather_look.py --
    B <bodies' folder> <work folder> <Sex>_<which> [tag=_b5] [views=front,side,back] [pieces=trousers,jacket] [wide=700] [upper=1: head to belt, and the view "game"]

Writes <work folder>/look_<name><tag>_<view>.png. The lamps turn with the camera, so that every view has the same raking light and a
fold reads the same from the front and from behind. The body is drawn as a grey figure; neither it nor a picture of it goes into git.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import player_clothes_body as pb  # noqa: E402

TURNS = {"front": 0.0, "half": 35.0, "side": 90.0, "back": 180.0, "halfback": 215.0, "game": 0.0}
GREY = {"skin": ((0.36, 0.36, 0.36), 0.65), "leather": ((0.075, 0.075, 0.075), 0.68), "cloth": ((0.125, 0.125, 0.125), 0.92), "linen": ((0.25, 0.25, 0.25), 0.92),
        "strap": ((0.045, 0.045, 0.045), 0.66), "lace": ((0.02, 0.02, 0.02), 0.75), "sole": ((0.025, 0.025, 0.025), 0.85), "steel": ((0.42, 0.42, 0.42), 0.45), "thread": ((0.2, 0.2, 0.2), 0.9), "hole": ((0.02, 0.02, 0.02), 0.9)}
KIND = {"trousers": "leather", "jacket": "leather"}


def turned(place, degrees):
    a = math.radians(degrees)
    x, y, z = place
    return (x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a), z)


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    tag, wide = options.get("tag", ""), int(options.get("wide", 700))
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(64)
    body = pb.Body(bodies, sex, which)
    told = np.load(work / f"leather_{name}{tag}.npz")
    looks = {kind: kit.plain(kind, colour, rough) for kind, (colour, rough) in GREY.items()}
    kit.new_mesh("skin", body.corners, body.faces).data.materials.append(looks["skin"])
    laid = work / f"laid_{name}{tag}.npz"
    if laid.exists() and options.get("laid", "1") == "1":            # with what is laid on it: the garments as they are then, and every part
        parts = np.load(laid)
        slots = options["slots"].split(",") if "slots" in options else None
        kit.new_mesh("jacket", parts["jacket"], parts["jacket_faces"]).data.materials.append(looks["leather"])
        kit.new_mesh("trousers", parts["trousers"], parts["trousers_faces"]).data.materials.append(looks["cloth"])
        for i in range(int(parts["count"])):
            if slots is None or str(parts[f"slot_{i}"]) in slots:
                faces = [tuple(int(v) for v in q if v >= 0) for q in parts[f"faces_{i}"]]
                kit.new_mesh(f"part{i}", parts[f"points_{i}"], faces).data.materials.append(looks[str(parts[f"kind_{i}"])])
    else:
        for piece in options["pieces"].split(",") if "pieces" in options else [k for k in KIND if k in told]:
            kit.new_mesh(piece, told[piece], told[f"{piece}_faces"]).data.materials.append(looks[KIND.get(piece, "leather")])
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(kit.plain("floor", (0.05, 0.05, 0.05), 0.9))
    kit.background((0.5, 0.5, 0.5), 0.25)
    for view in options.get("views", "front,side,back").split(","):
        turn = TURNS[view]
        for thing in [t for t in bpy.data.objects if t.type in ("LIGHT", "CAMERA")]:
            bpy.data.objects.remove(thing)
        kit.lamp(turned((-230, -260, 300), turn), (0, 0, 95), 150, 230, (1.0, 0.97, 0.93))     # the key: from the upper left, raking
        kit.lamp(turned((300, -120, 120), turn), (0, 0, 80), 220, 60, (0.9, 0.93, 1.0))        # the fill, low from the right
        kit.lamp(turned((120, 320, 260), turn), (0, 0, 110), 160, 150)                         # the rim behind
        if "upper" in options:                      # head to belt; "game" looks down from the game's camera, 60 degrees over the ground
            lift = math.radians(60.0 if view == "game" else 0.0)
            kit.camera(turned((0, -640 * math.cos(lift), 142 + 640 * math.sin(lift)), turn), (0, 0, 142), 8.6)
            kit.picture(work / f"look_{name}{tag}_{view}_upper.png", (wide, wide))
            continue
        kit.camera(turned((0, -640, 96), turn), (0, 0, 91), 10.0)
        kit.picture(work / f"look_{name}{tag}_{view}.png", (wide, int(wide * 1.9)))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
