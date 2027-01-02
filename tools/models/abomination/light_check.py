"""Does the cut show? Looks at the light body in each pose along the ways the fight's camera can look.

    blender --background --python light_check.py -- <folder> <level> [pose ...]

Where something was cut away that a camera does see, the view falls through the hole onto the BACK of whatever lies
behind. The body's material draws both sides, so that shows as the inside of a corpse; with one side drawn it would be
the floor. For each way of looking this counts, of all rays that meet the body:

    hole       the first triangle met is seen from behind: something that belonged there was cut away
    daylight   no triangle at all is met from its front: with one side drawn the floor would show through the body

Ways: the camera's sixty degrees down and the shallow thirty of a body at the far edge of the screen, from eight sides.
Runs in Blender without rendering.
"""

import json
import pickle
import sys
from pathlib import Path

import numpy as np
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / "head")]
import light_build as lb  # noqa: E402

FINE = "C:/od1_shots/boss"


def looked_at(x, faces, way, count=170):
    tree = BVHTree.FromPolygons(x.tolist(), faces.tolist())
    a, b, c = (x[faces[:, k]] for k in range(3))
    toward = np.cross(b - a, c - a) @ way < 0            # the triangle shows its front to this way of looking
    u = lb.unit(np.cross(way, (0, 0, 1)))
    v = np.cross(u, way)
    middle = (x.min(0) + x.max(0)) / 2
    far = np.linalg.norm(x - middle, axis=1).max()
    met = hole = daylight = 0
    way_ = tuple(way)
    for s in np.linspace(-far, far, count):
        for t in np.linspace(-far, far, count):
            at = middle - way * (far + 50) + u * s + v * t
            first, front = None, False
            for _ in range(80):
                where, _, index, _ = tree.ray_cast(tuple(at), way_)
                if where is None:
                    break
                if first is None:
                    first = bool(toward[index])
                if toward[index]:
                    front = True
                    break
                at = np.asarray(where) + way * .02
            if first is None:
                continue
            met += 1
            hole += not first
            daylight += not front
    return met, hole, daylight


def main():
    folder, level, *names = sys.argv[sys.argv.index("--") + 1:]
    body = np.load(f"{folder}/body_{level}.npz")
    bones = json.load(open(f"{folder}/bones.json"))["bones"]
    every = lb.poses(bones, pickle.load(open(f"{FINE}/creep_parts.pickle", "rb"))["guide"], pickle.load(open(f"{FINE}/stand_parts.pickle", "rb"))["guide"])
    for name in names or every:
        x = lb.moved(body["corners"], body["bone"], body["weight"], bones, every[name])
        worst = (0, 0, "")
        total = np.zeros(3)
        for down in (60, 30):
            for side in range(0, 360, 45):
                a, e = np.radians(side), np.radians(down)
                way = -np.array((np.cos(a) * np.cos(e), np.sin(a) * np.cos(e), np.sin(e)))
                met, hole, day = looked_at(x, body["faces"], way)
                total += (met, hole, day)
                if hole / met > worst[0]:
                    worst = (hole / met, day / met, f"{down} degrees down, from {side}")
        print(f"LIGHT check level {level} {name}: hole {100 * total[1] / total[0]:.2f} of 100 rays, daylight {100 * total[2] / total[0]:.2f}; worst view ({worst[2]}) hole {100 * worst[0]:.2f}, daylight {100 * worst[1]:.2f}", flush=True)


if __name__ == "__main__":
    main()
