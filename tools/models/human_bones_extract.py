"""Takes the whole skeleton out of the Blender Studio's human base meshes and writes it as one small file of numbers.

    blender --background --factory-startup --disable-autoexec --python human_bones_extract.py -- <human_base_meshes_bundle.blend> <human_bones.npz>

The bundle is version 1.4.1, "All provided assets are public domain under the CC0 license". Only the collection "Skeleton - Realistic" is read, and
of what exists twice only the left half: the right one is its mirror image. Each bone is written with few faces, before Blender smooths it, in
centimetres, the middle of the body at X = 0, the front at -Y. `<name>|at` is the place its maker gave it to turn about: for a limb the joint nearer
to the body. The skull and the cage of the ribs are written in the pieces that do not touch each other.
"""

from __future__ import annotations

import sys

import bpy
import numpy as np

SPLIT = ("skull", "ripcage")
MIDDLE = -741.1


def loose_parts(count, edges):
    owner = np.arange(count)
    while True:
        low = np.minimum(owner[edges[:, 0]], owner[edges[:, 1]])
        new = owner.copy()
        np.minimum.at(new, edges[:, 0], low)
        np.minimum.at(new, edges[:, 1], low)
        new = new[new]
        if (new == owner).all():
            return owner
        owner = new


def main():
    source, target = sys.argv[sys.argv.index("--") + 1 :][:2]
    bpy.ops.wm.open_mainfile(filepath=source, use_scripts=False)
    group = next(k for k in bpy.data.collections if k.name.startswith("Skeleton"))
    # A LAYER OF ITS OWN, or Blender works out all 382 bodies of the bundle.
    scene = bpy.data.scenes.new("bones")
    scene.collection.children.link(group)
    bpy.context.window.scene = scene
    kept = [k for k in group.all_objects if not k.name.endswith(".R")]
    for thing in kept:
        for change in thing.modifiers:
            if change.type == "SUBSURF":
                change.show_viewport = False
    seen, out = bpy.context.evaluated_depsgraph_get(), {}
    for thing in kept:
        name = thing.name.replace("GEO-skeletion.", "").removesuffix(".L")
        mesh = thing.evaluated_get(seen).to_mesh()
        corners = np.empty(len(mesh.vertices) * 3)
        mesh.vertices.foreach_get("co", corners)
        world = np.array(thing.matrix_world)
        corners = (corners.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]) * 100 - (MIDDLE, 0, 0)
        faces = [tuple(k.vertices) for k in mesh.polygons]
        edges = np.array([k.vertices[:] for k in mesh.edges])
        owner = loose_parts(len(corners), edges) if name in SPLIT else np.zeros(len(corners), int)
        pieces = sorted(np.unique(owner), key=lambda k: -(owner == k).sum())
        for number, piece in enumerate(pieces):
            mine = np.flatnonzero(owner == piece)
            new = np.full(len(corners), -1)
            new[mine] = np.arange(len(mine))
            own = [[new[c] for c in f] for f in faces if new[f[0]] >= 0]
            key = f"{name}_{number:02d}" if name in SPLIT else name
            square = np.array([f if len(f) == 4 else [*f, -1] for f in own if len(f) in (3, 4)], np.int32)
            if len(square) != len(own):
                raise RuntimeError(f"{key} has a face of more than four corners")
            out[f"{key}|corners"], out[f"{key}|faces"] = corners[mine].astype(np.float32), square
            out[f"{key}|at"] = (world[:3, 3] * 100 - (MIDDLE, 0, 0)).astype(np.float32)
            print("BONE", key, len(mine), len(own), corners[mine].min(0).round(1), corners[mine].max(0).round(1), flush=True)
    np.savez_compressed(target, **out)


if __name__ == "__main__":
    main()
