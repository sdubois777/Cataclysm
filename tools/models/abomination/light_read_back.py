"""Reads the FBX files of Death's boss back and compares them with what they were written from.

    blender --background --factory-startup --python light_read_back.py -- <light folder> <out folder> [<clip> ...]

The body: its triangles, bones, three UVs, colours and material places, and where every bone stands. Each clip: as many
pictures as its seconds ask for, and every bone in every third picture where `light_moves.py` has it, in centimetres and
degrees. It ends with one line that says WORST, and with exit code 1 when a bone is more than 0.5 cm or 0.5 degrees off.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE)]
import bpy  # noqa: E402
import light_moves as lm  # noqa: E402

NAME = "Abomination"


def say(*words):
    print("READ BACK:", *words, flush=True)


def read(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path))
    bones = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    # Blender's reader joins a bone to the end of the one before it and then ignores its stored shifts: let go of that.
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for b in bones.data.edit_bones:
        b.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return bones


def world(bones, rest=False):
    out = {}
    for b in bones.pose.bones:
        m = np.array(bones.matrix_world @ (b.bone.matrix_local if rest else b.matrix))
        size = np.linalg.norm(m[:3, :3], axis=0)
        out[b.name] = (m[:3, :3] / size, m[:3, 3], float(size.mean()))
    return out


def main():
    folder, out, *asked = sys.argv[sys.argv.index("--") + 1:]
    folder, out = Path(folder), Path(out)
    saved = json.load(open(folder / "bones.json"))["bones"]
    at = {b["name"]: np.array(b["at"], float) for b in saved}
    names = [b["name"] for b in saved]
    wrong = []
    for level, file in enumerate(("", "_Second", "_Third")):
        body = read(out / f"{NAME}{file}.fbx")
        mesh = next(o for o in bpy.data.objects if o.type == "MESH")
        q = np.load(folder / f"body_{level}.npz")
        start = world(body, True)
        # THE READER MAY GIVE THE WHOLE A SIZE OF ITS OWN (a hundredth, with the object a hundred times as large): measured, not assumed.
        scale = float(np.mean([np.linalg.norm(at[n]) / np.linalg.norm(start[n][1]) for n in names if np.linalg.norm(at[n]) > 50]))
        off = max(float(np.linalg.norm(start[n][1] * scale - at[n])) for n in names)
        c = np.array([mesh.matrix_world @ v.co for v in mesh.data.vertices]) * scale
        say(f"{NAME}{file}.fbx:", len(mesh.data.polygons), "triangles of", len(q["faces"]), "|", len(start), "bones of", len(names), "| UVs", [u.name for u in mesh.data.uv_layers],
            "| colours", [a.name for a in mesh.data.color_attributes], "| places", [m.name for m in mesh.data.materials], "| vertex groups", len(mesh.vertex_groups),
            "| box", c.min(0).round(0).tolist(), c.max(0).round(0).tolist(), "of", q["corners"].min(0).round(0).tolist(), q["corners"].max(0).round(0).tolist(),
            "| bones off by at most", round(off, 4), "cm; the file's size is 1 /", round(scale, 3))
        if level == 0:                                               # A CLIP'S FILE HAS NO REST OF ITS OWN (its bones stand as in its first picture): the body's is the measure
            rest, size = start, scale
        if len(mesh.data.polygons) != len(q["faces"]) or set(start) != set(names) or len(mesh.data.uv_layers) != 3 or len(mesh.data.materials) != 3 or off > 0.5 \
                or not mesh.data.color_attributes or np.abs(c.min(0) - q["corners"].min(0)).max() > 1 or np.abs(c.max(0) - q["corners"].max(0)).max() > 1:
            wrong.append(f"{NAME}{file}.fbx")
    worst = (0.0, 0.0)
    for clip in [a for a in asked if a in lm.CLIPS] or list(lm.CLIPS):
        seconds, loops, _, _ = lm.CLIPS[clip]
        made = np.load(folder / "moves" / f"{clip}.npz")
        turn, place = made["turn"], made["place"]
        if loops:
            turn, place = np.concatenate([turn, turn[:1]]), np.concatenate([place, place[:1]])
        bones = read(out / f"{NAME}_{clip}.fbx")
        first, last = bones.animation_data.action.frame_range
        pictures = int(round(last - first)) + 1
        off = degrees = small = 0.0
        for f in range(0, min(pictures, len(turn)), 3):
            bpy.context.scene.frame_set(int(first) + f)
            has = world(bones)
            for k, n in enumerate(names):
                big = float(np.cbrt(abs(np.linalg.det(turn[f, k]))))
                if big < 0.5:                                        # the corpse that is thrown away: small, and nowhere that matters
                    small = max(small, abs(has[n][2] * size - big))
                    continue
                off = max(off, float(np.linalg.norm(has[n][1] * size - place[f, k])))
                r = has[n][0] @ rest[n][0].T @ (turn[f, k] / big).T
                degrees = max(degrees, float(np.degrees(np.arccos(np.clip((np.trace(r) - 1) / 2, -1, 1)))))
        say(clip, "pictures", pictures, "wanted", len(turn), "=", round((pictures - 1) / lm.FPS, 3), "s of", seconds, "| off cm", round(off, 4), "| turned", round(degrees, 3),
            "| the small one's size off", round(small, 4))
        worst = (max(worst[0], off), max(worst[1], degrees))
        if pictures != len(turn) or off > 0.5 or degrees > 0.5:
            wrong.append(clip)
    say("WORST cm", round(worst[0], 4), "degrees", round(worst[1], 3), "| wrong:", wrong or "nothing")
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
