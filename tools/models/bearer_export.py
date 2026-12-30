"""Writes the Pallbearer with every movement as FBX for Unreal, and reads a file back to see that it says what was worked out.

    python blender_slot.py --background --factory-startup --python bearer_export.py -- <folder of the finished body> <folder of joints.json> <out> [body|clips|check] ...

THE BODY IS NOT IN THE REPOSITORY: `pallbearer.npz` holds its corners, faces, picture places, bone shares and which of the two materials a face has.
A chain is not a curve of the game but bones, two links to each: `bearer_rig.hang_chains` has let it swing for the whole movement, and that is written down.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import bearer_clips  # noqa: E402
import bearer_rig as rig  # noqa: E402
import creature_export as export  # noqa: E402
import numpy as np  # noqa: E402

kit, bpy = export.kit, export.kit.bpy
#: The names of the two materials' places in the file, in the order of the body's numbers.
MATERIALS = ("Pallbearer", "PallbearerCoffin")


class Bearer:
    """The Pallbearer as `creature_export` takes a creature: his bones and where they are at rest."""

    def __init__(self, man):
        self.man, self.JOINTS, self.above = man, dict(man.J), dict(rig.PARENT)
        for s in rig.SIDES:
            for name, _, middle in rig.chain_bones(man, man.links[s], s):
                self.JOINTS[name], self.above[name] = middle, "root"
        self.BONES = list(self.above)

    def parent(self, name):
        return self.above[name]

    def poses(self, clip):
        """Every bone in every picture, the chains with them."""
        make, whole, repeats, rate = bearer_clips.CLIPS[clip]
        count = round(whole * rate)
        stands = [make(self.man, whole * k / count) for k in range(count + 1)]
        frames = [rig.solve(self.man, k) for k in stands]
        chains = rig.hang_chains(self.man, frames, rate, [k.slip for k in stands], repeats)
        for s in rig.SIDES:
            for bones, places in zip(frames, chains[s], strict=True):
                bones.update({name: how for name, how, _ in rig.chain_bones(self.man, places, s)})
        return frames


def body(bearer, folder, path):
    kit.fresh_scene()
    bones = export.skeleton(bearer)
    kept = np.load(folder / "pallbearer.npz")
    thing = kit.new_mesh("Pallbearer", kept["corners"], kept["faces"].tolist())
    thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", kept["uv"].ravel().astype(np.float32))
    for name in MATERIALS:
        thing.data.materials.append(kit.plain(name, (0.1, 0.1, 0.1)))
    thing.data.polygons.foreach_set("material_index", kept["material"].astype(np.int32))
    thing.data.polygons.foreach_set("use_smooth", np.ones(len(thing.data.polygons), bool))
    for name, share in zip(kept["bones"], kept["weights"].T, strict=True):
        group = thing.vertex_groups.new(name=str(name))
        for corner in np.flatnonzero(share > 0):
            group.add([int(corner)], float(share[corner]), "REPLACE")
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones
    export.write(path)
    print("SM1 body", len(thing.data.polygons), "triangles", len(bearer.BONES), "bones, most to a corner", int((kept["weights"] > 0).sum(1).max()), flush=True)


def check(bearer, folder, clips=bearer_clips.CLIPS, who="Pallbearer"):
    """Reads each movement as a stranger would and compares every bone in every seventh picture with what was worked out."""
    worst = 0.0
    for clip, (_, _, _, rate) in clips.items():
        kit.fresh_scene()
        bpy.context.scene.render.fps = rate
        bpy.ops.import_scene.fbx(filepath=str(folder / f"{who}_{clip}.fbx"))
        bones = next(k for k in bpy.data.objects if k.type == "ARMATURE")
        poses = bearer.poses(clip)
        first, last = bones.animation_data.action.frame_range
        off, turned, start = abs((last - first) - (len(poses) - 1)), 0.0, {}
        for k in range(0, len(poses), 7):
            bpy.context.scene.frame_set(int(first) + k)
            for bone in bones.pose.bones:
                turn, place = poses[k][bone.name]
                off = max(off, np.linalg.norm(np.array(bones.matrix_world @ bone.head) - place))
                way = np.array((bones.matrix_world @ bone.matrix).to_3x3().normalized())
                one, other = start.setdefault(bone.name, (way, turn))
                turned = max(turned, float(np.degrees(np.abs(way @ one.T - turn @ other.T).max())))
        print("SM1 check", clip, "pictures", len(poses), "worst", round(float(off), 4), "cm,", round(turned, 3), "degrees", flush=True)
        worst = max(worst, off, turned)
    if worst > 0.1:
        raise RuntimeError(f"a bone is {worst:.2f} cm or degrees from where it should be")


def main():
    made, joints, out, *what = sys.argv[sys.argv.index("--") + 1 :]
    made, out, what = pathlib.Path(made), pathlib.Path(out), what or ["body", "clips", "check"]
    out.mkdir(parents=True, exist_ok=True)
    bearer = Bearer(rig.Man(joints))
    if "body" in what:
        body(bearer, made, out / "Pallbearer.fbx")
    if "clips" in what:
        kit.fresh_scene()
        bones, known = export.skeleton(bearer), {}
        for clip, (_, whole, repeats, rate) in bearer_clips.CLIPS.items():
            known[f"Pallbearer_{clip}"] = {"seconds": whole, "rate": rate, "repeats": repeats} | ({"blow": bearer_clips.BLOW} if clip == "Coffin_Blow" else {"blow": bearer_clips.FIST} if clip == "Fist" else {})
            export.clip(bearer, bones, bearer.poses(clip), rate, out / f"Pallbearer_{clip}.fbx")
        (out / "Pallbearer_clips.json").write_text(json.dumps(known, indent=1), encoding="utf-8")
    if "check" in what:
        check(bearer, out)


if __name__ == "__main__":
    main()
