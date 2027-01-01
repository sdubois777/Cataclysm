"""The chest pieces of the other sets out of their exported meshes, for a shoulder piece that is worn over them too (`player_bone_light.py`).

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_other_chests.py -- <file to write> <out folder of a set> ...

writes one .npz: `<Set>_<Sex>/faces`, `/Middle` and the four ends of the sliders, in centimetres.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np


def chests(folder: pathlib.Path) -> dict:
    import bpy

    page, out = next(p for p in sorted(folder.glob("*.json")) if p.stem.lower() == folder.name.lower()), {}
    for name, mesh in json.loads(page.read_text(encoding="utf8"))["meshes"].items():
        if "_Chest_" not in name:
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.fbx(filepath=str(folder / mesh["file"]))
        thing = next(one for one in bpy.data.objects if one.type == "MESH")
        for one in bpy.data.objects:
            if one.type == "ARMATURE":
                one.data.pose_position = "REST"
        bpy.context.view_layer.update()
        place = np.array(thing.matrix_world)
        shapes = {key.name: np.array([point.co for point in key.data]) @ place[:3, :3].T + place[:3, 3] for key in thing.data.shape_keys.key_blocks}
        high = shapes["Basis"][:, 2].max()
        scale = 100.0 if high < 3 else 0.01 if high > 1000 else 1.0
        thing.data.calc_loop_triangles()
        own = f"{page.stem}_{name.rsplit('_', 1)[1]}"
        out[f"{own}/faces"] = np.array([face.vertices for face in thing.data.loop_triangles])
        out |= {f"{own}/{'Middle' if key == 'Basis' else key}": (points * scale).astype(np.float32) for key, points in shapes.items()}
        print(f"## {own}: {len(out[f'{own}/faces'])} triangles, up to {high * scale:.0f} cm", flush=True)
    return out


if __name__ == "__main__" and "--" in sys.argv:
    to, *folders = sys.argv[sys.argv.index("--") + 1:]
    np.savez_compressed(to, **{key: what for folder in folders for key, what in chests(pathlib.Path(folder)).items()})
