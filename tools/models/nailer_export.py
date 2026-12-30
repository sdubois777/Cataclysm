"""Writes the Nailer with every movement as FBX for Unreal, his nail once more as a thing of its own, and reads the movements back.

    python blender_slot.py --background --factory-startup --python nailer_export.py -- <folder of the finished body> <folder of the joints> <out> [body|nail|clips|check] ...

THE BODY IS NOT IN THE REPOSITORY: `nailer.npz` holds its corners, faces, picture places and bone shares, `nail.npz` the nail. In the body's file the nail stands
twice, whole at `nail_hand` and whole at `nail_next` (`nailer_rig` says why), so nothing has to be hidden when he throws. `Nailer_Nail.fbx` is the one that flies.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import bearer_export  # noqa: E402
import creature_export as export  # noqa: E402
import nailer_clips  # noqa: E402
import nailer_rig as rig  # noqa: E402
import numpy as np  # noqa: E402

kit = export.kit


class Nailer:
    """The Nailer as `creature_export` takes a creature: his bones and where they are at rest."""

    def __init__(self, man):
        self.man, self.JOINTS, self.above = man, dict(man.J), dict(rig.PARENT)
        del self.JOINTS["coffin"]
        for name, middle in rig.chain_joints(man).items():
            self.JOINTS[name], self.above[name] = middle, "root"
        self.BONES = list(self.above)

    def parent(self, name):
        return self.above[name]

    def poses(self, clip):
        """Every bone in every picture, the loose chain ends with them."""
        make, whole, repeats, rate = nailer_clips.CLIPS[clip]
        throws, takes = nailer_clips.HANDS.get(clip, ((), ()))
        times = [whole * k / round(whole * rate) for k in range(round(whole * rate) + 1)]
        frames = [rig.solve(self.man, make(self.man, t), throws, takes, t) for t in times]
        return rig.bones_of(self.man, frames, rig.swing(self.man, frames, rate, repeats, nailer_clips.FLOOR.get(clip, (0.0, 0.0))))


def _thing(name, corners, faces, places):
    thing = kit.new_mesh(name, corners, faces.tolist())
    thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", places.ravel().astype(np.float32))
    thing.data.materials.append(kit.plain("Nailer", (0.1, 0.1, 0.1)))
    thing.data.polygons.foreach_set("use_smooth", np.ones(len(thing.data.polygons), bool))
    return thing


def body(nailer, folder, path):
    kit.fresh_scene()
    bones, man = export.skeleton(nailer), nailer.man
    kept, nail = np.load(folder / "nailer.npz"), np.load(folder / "nail.npz")
    held = nail["corners"] @ nail["stand"].T + nail["grip"]
    waits = (held - man.J["nail_hand"]) @ man.swap.T + man.J["nail_next"]
    first, many = len(kept["corners"]), len(held)
    thing = _thing("Nailer", np.concatenate((kept["corners"], held, waits)), np.concatenate((kept["faces"], nail["faces"] + first, nail["faces"] + first + many)), np.concatenate((kept["uv"], nail["uv"], nail["uv"])))
    for name, share in zip(kept["bones"], kept["weights"].T, strict=True):
        group = thing.vertex_groups.new(name=str(name))
        for corner in np.flatnonzero(share > 0):
            group.add([int(corner)], float(share[corner]), "REPLACE")
    for k, name in enumerate(("nail_hand", "nail_next")):
        thing.vertex_groups[name].add(range(first + k * many, first + (k + 1) * many), 1.0, "REPLACE")
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones
    export.write(path)
    print("SM1 body", len(thing.data.polygons), "triangles", len(nailer.BONES), "bones, most to a corner", int((kept["weights"] > 0).sum(1).max()), flush=True)


def lone_nail(nailer, folder, path):
    """The nail that flies: its middle at nought, its point towards plus x."""
    kit.fresh_scene()
    nail = np.load(folder / "nail.npz")
    turn = rig.base._shortest(nailer.man.nail["hand"][1], np.array((1.0, 0.0, 0.0))) @ nail["stand"]
    corners = nail["corners"] @ turn.T
    corners -= (corners.max(0) + corners.min(0)) / 2
    _thing("Nailer_Nail", corners, nail["faces"], nail["uv"])
    export.write(path)
    thick = [np.linalg.norm(np.ptp(corners[near], axis=0)[1:]) for near in (corners[:, 0] < corners[:, 0].min() + 3, corners[:, 0] > corners[:, 0].max() - 3)]
    print("SM1 nail", len(nail["faces"]), "triangles, long", np.ptp(corners, axis=0).round(1), "thick at minus x and at plus x", np.round(thick, 1), flush=True)


def main():
    made, joints, out, *what = sys.argv[sys.argv.index("--") + 1 :]
    made, out, what = pathlib.Path(made), pathlib.Path(out), what or ["body", "nail", "clips", "check"]
    out.mkdir(parents=True, exist_ok=True)
    nailer = Nailer(rig.Man(joints))
    if "body" in what:
        body(nailer, made, out / "Nailer.fbx")
    if "nail" in what:
        lone_nail(nailer, made, out / "Nailer_Nail.fbx")
    if "clips" in what:
        kit.fresh_scene()
        bones, known = export.skeleton(nailer), {}
        for clip, (_, whole, repeats, rate) in nailer_clips.CLIPS.items():
            known[f"Nailer_{clip}"] = {"seconds": whole, "rate": rate, "repeats": repeats} | ({"throws": nailer_clips.THROWS, "stand": nailer_clips.STAND_AT, "takes": nailer_clips.TAKES, "chains": nailer_clips.PULL} if clip == "Nails" else {})
            export.clip(nailer, bones, nailer.poses(clip), rate, out / f"Nailer_{clip}.fbx")
        (out / "Nailer_clips.json").write_text(json.dumps(known, indent=1), encoding="utf-8")
    if "check" in what:
        bearer_export.check(nailer, out, nailer_clips.CLIPS, "Nailer")


if __name__ == "__main__":
    main()
