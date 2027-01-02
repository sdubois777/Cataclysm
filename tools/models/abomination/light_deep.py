"""How deep the hard parts of Death's boss (its own head and the heads of its corpses) go into their neighbours in each movement.

    python light_deep.py <light folder> [<clip> ...]

A head is taken as a ball: its middle, and the middle distance of its skin from it. How deep a neighbour is in it = how far
inside that ball the deepest point of any other corpse or of the body lies; what the table gives is how much deeper than as
the giant stands at rest, in centimetres, the worst head of each movement: of the corpses' heads once for those the fight's camera sees
(no other skin between the head and the camera) and once for all, and the giant's own head by itself. Every third picture is measured, on the second level.
"""

from __future__ import annotations

import sys

import numpy as np

import light_moves as lm

CAMERA = lm.unit(np.array((.5 * np.sin(.6), -.5 * np.cos(.6), .866)))       # from the body toward the fight's camera
LIMIT = 6.0


def main():
    folder, *names = sys.argv[1:]
    body = lm.Body(folder)
    skin = np.load(f"{folder}/body_1.npz")
    corners, bone, weight = skin["corners"], skin["bone"], skin["weight"]
    main_bone = bone[np.arange(len(corners)), weight.argmax(1)]
    heads = []
    for k, n in enumerate(body.names):
        if (n == "head" or n.endswith("_head")) and (main_bone == k).sum() >= 12:
            family = [j for j in range(len(body.names)) if j == k or j == body.parent[k] or (body.parent[j] == body.parent[k] and n != "head")]
            heads.append((n, main_bone == k, ~np.isin(main_bone, family + ([body.index["jaw"], body.index["neck_01"]] if n == "head" else []))))

    def deep(x):
        out = []
        for _, mine, others in heads:
            middle = x[mine].mean(0)
            ball = np.median(np.linalg.norm(x[mine] - middle, axis=1))
            away = x[others] - middle
            far = np.linalg.norm(away, axis=1)
            along = away @ CAMERA
            hidden = ((along > ball) & (np.linalg.norm(away - along[:, None] * CAMERA, axis=1) < .7 * ball)).any()
            out.append((max(ball - far.min(), 0.0), not hidden))
        return out
    rest = [d for d, _ in deep(corners)]
    print(f"DEEP: {len(heads)} heads; at rest the deepest neighbour is {max(rest):.1f} cm inside a head's ball, {np.median(rest):.1f} in the middle one")
    over = []
    for name in names or lm.CLIPS:
        made = np.load(f"{folder}/moves/{name}.npz")
        worst = {True: (0.0, "", 0.0), False: (0.0, "", 0.0), "own": (0.0, "head", 0.0)}
        for f in range(0, len(made["times"]), 3):
            x = lm.moved(corners, bone, weight, body, made["turn"][f], made["place"][f])
            for (n, _, _), (d, seen), r in zip(heads, deep(x), rest, strict=True):
                for key in (("own",) if n == "head" else (True, False) if seen else (False,)):
                    if d - r > worst[key][0]:
                        worst[key] = (d - r, n, float(made["times"][f]))
        seen, every = worst[True], worst[False]
        over += [name] if seen[0] > LIMIT else []
        print(f"DEEP {name:18s} corpses' heads seen by the camera: {seen[0]:5.1f} cm ({seen[1]} at {seen[2]:.2f} s)   all: {every[0]:5.1f} cm ({every[1]} at {every[2]:.2f} s)"
              f"   its own head: {worst['own'][0]:5.1f} cm at {worst['own'][2]:.2f} s")
    print(f"DEEP: over {LIMIT:.0f} cm where the camera sees it: {', '.join(over) or 'none'}")


if __name__ == "__main__":
    main()
