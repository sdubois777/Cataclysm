"""Pictures of the player's clothes in plain grey.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_clothes_sheet.py --
    B <work folder> <Sex>_<which> front side back front:20 [pose=run_1] [size=0.6]          writes <work folder>/grey_<Sex>_<which>_<view>.png
"""

from __future__ import annotations

import pathlib
import sys

import bpy
import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import player_clothes_body as pb  # noqa: E402

TURNS = {"front": 0, "quarter": 35, "side": 90, "back": 180}
SKIN, CLOTH = (0.52, 0.5, 0.48), (0.25, 0.26, 0.28)


def thing(name, corners, faces, look, finer=0):
    t = kit.new_mesh(name, corners, faces)
    t.data.materials.append(look)
    if finer:
        s = t.modifiers.new("finer", "SUBSURF")
        s.levels = s.render_levels = finer
    return t


def scene_of(skin_look, cloth_look, folder, sex, which, pose=""):
    body = pb.Body(folder, sex, which)
    told = dict(np.load(folder / f"clothes_{sex}_{which}.npz"))
    if pose:
        import player_clothes_worn as worn

        held, frames = np.load(folder / f"held_{sex}.npz"), worn.frames_of(body, pose)
        body.corners = worn.posed(body.corners, body.weights, frames)
        for piece in worn.PIECES:
            done = f"{piece}_done" if f"{piece}_done" in told else piece
            told[done] = worn.posed(told[done], held[piece], frames)
        low = body.corners[:, 2].min()
        body.corners[:, 2] -= low
        for piece in worn.PIECES:
            told[f"{piece}_done" if f"{piece}_done" in told else piece][:, 2] -= low
    thing("skin", body.corners, body.faces, skin_look)
    for piece in ("trousers", "shirt", "wraps", "cord"):
        if piece in told:
            done = f"{piece}_done" if f"{piece}_done" in told else piece
            t = thing(piece, told[done], told[f"{done}_faces" if f"{done}_faces" in told else f"{piece}_faces"], cloth_look, 1)
            if piece in ("trousers", "shirt"):
                s = t.modifiers.new("thick", "SOLIDIFY")
                s.thickness, s.offset = 0.25, 0.0


def main(words):
    folder, name = pathlib.Path(words[0]), words[1]
    size = next((float(w[5:]) for w in words if w.startswith("size=")), 0.7)
    sex, which = name.split("_", 1)
    pose = next((w[5:].replace("_", " ") for w in words if w.startswith("pose=")), "")
    kit.fresh_scene()
    kit.use_graphics_card(48)
    scene_of(kit.plain("skin", SKIN, 0.65), kit.plain("cloth", CLOTH, 0.85), folder, sex, which, pose)
    pivot = bpy.data.objects.new("pivot", None)
    bpy.context.scene.collection.objects.link(pivot)
    for t in list(bpy.data.objects):
        if t.type == "MESH":
            t.parent = pivot
    kit.background((0.5, 0.55, 0.6), 0.35)
    kit.lamp((-220, -260, 330), (0, 0, 100), 80, 230)
    kit.lamp((280, -120, 160), (0, 0, 100), 160, 22)
    kit.lamp((60, 300, 260), (0, 0, 120), 90, 110)
    kit.camera((0, -800, 100), (0, 0, 97 if pose else 91), 10.6 if pose else 8.9)      # raised arms ask for a wider picture
    for view in [w for w in words[2:] if w.split(":")[0] in TURNS]:
        view, near = (view + ":").split(":")[:2]
        if near:                                    # front:20 looks at the height 20 from near
            old = bpy.context.scene.camera
            kit.camera((0, -800, float(near) + 60), (0, 0, float(near)), 4.4)
            bpy.data.objects.remove(old)
            view_name = f"{view}{near}"
        else:
            view_name = view
        pivot.rotation_euler[2] = -np.radians(TURNS[view])
        kit.picture(str(folder / f"grey_{name}_{pose.replace(' ', '')}{view_name}.png"), (int(660 * size), int(1000 * size)))


main(sys.argv[sys.argv.index("--") + 1:])
