"""The robes in movement: in how many pictures does a leg come through a tail of the coat?

    B <bodies' folder> <work folder> <Sex>_<which>         (B as in `player_robes_bake.py`, with --geometry)

The moves are poses of our own on the game's bones, in single pictures: a run's whole step in 12, the same step in a sharp turn in 12, a dash in 6,
a leap (crouch, off, knees drawn up, landing) in 10, an overhead blow with a lunge in 8. They are not the game's clips.

A LEG IS THROUGH where a place of the trousers, shin wraps or slippers lies outside a tail's outer side by more than `SEEN`: its nearest place on the
tail is inside the tail, not at its edge (beside a slit a leg is meant to be seen), and it lies on the side the wool shows.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import player_clothes_body as pb  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_light as light  # noqa: E402

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
SEEN = 0.35                     # cm: under this the wool's own thickness hides it
#: one leg over a run's step: (thigh, calf, foot) at a quarter each: knee high, under the body, pushed off, swinging through
STEP = ((-58, 62, 0), (6, 18, 0), (26, 42, 25), (-14, 96, 20))


def between(keys, t, closed=False):
    """The keys' values at `t` (0 to 1, or once round), eased from each to the next."""
    keys = np.asarray(keys, float)
    n = len(keys) if closed else len(keys) - 1
    at = (t % 1.0 if closed else min(t, 1 - 1e-9)) * n
    k = int(at)
    u = at - k
    return keys[k] + (keys[(k + 1) % len(keys)] - keys[k]) * (u * u * (3 - 2 * u))


def legs(left, right):
    return [(f"{bone}_{side}", X, float(v)) for side, of in (("l", left), ("r", right)) for bone, v in zip(("thigh", "calf", "foot"), of, strict=True)]


def arms(swing, bend=-50.0):
    return [("upperarm_l", Y, 22), ("upperarm_r", Y, -22), ("upperarm_l", X, swing), ("upperarm_r", X, -swing), ("lowerarm_l", X, bend), ("lowerarm_r", X, bend)]


def moves() -> dict:
    """{name of a picture: turns}, in the way `player_clothes_worn.POSES` has them."""
    import player_clothes_worn as pw

    out = {}
    for k in range(12):
        t = k / 12
        step = legs(between(STEP, t, True), between(STEP, t + 0.5, True))
        out[f"run {k}"] = [("spine_02", X, 7), ("spine_04", Z, -8 * np.cos(2 * np.pi * t)), *step, *arms(36 * np.cos(2 * np.pi * t))]
        out[f"turn {k}"] = [("pelvis", Y, 8), ("spine_02", Z, 24), ("spine_04", Z, 18), ("thigh_l", Z, 24), ("thigh_r", Z, 24), *step, *arms(30 * np.cos(2 * np.pi * t))]
    for k in range(6):
        t = (k + 1) / 6
        out[f"dash {k}"] = [("spine_02", X, 16 * t), *legs(between(((0, 0, 0), (-84, 74, 0)), t), between(((0, 0, 0), (42, 26, 24)), t)), *arms(40 * t)]
    left = ((0, 0, 0), (-78, 104, -24), (16, 8, 30), (-82, 98, 20), (-60, 70, 0), (-70, 92, -20))
    right = ((0, 0, 0), (-78, 104, -24), (12, 10, 30), (-34, 84, 25), (-26, 50, 10), (-66, 88, -20))
    for k in range(10):
        t = (k + 1) / 10
        out[f"leap {k}"] = [("spine_02", X, float(between((0, 24, -6, 14, 8, 22), t))), *legs(between(left, t), between(right, t)), *arms(20, -40)]
    keys = [dict(((bone, axis), degrees) for bone, axis, degrees in pw.POSES[f"swing {n}"]) for n in (1, 2, 3)]
    for k in range(8):
        names = list(dict.fromkeys(name for key in keys for name in key))
        out[f"swing {k}"] = [(*name, float(between([key.get(name, 0.0) for key in keys], k / 7))) for name in names]
    return out


def through(tails, normals, trees, inner, leg):
    """{tail: how far each place of `leg` lies outside it}: by the tail's nearest place and that place's outward way."""
    out = {}
    for name in tails:
        deep = out[name] = np.zeros(len(leg))
        for i, q in enumerate(leg):
            at, _, face, far = trees[name].find_nearest(q.tolist(), 9.0)
            if at is not None and inner[name][face]:
                deep[i] = max(0.0, float((q - np.array(at)) @ normals[name][face]))
    return out


def main(words):
    import player_clothes_worn as pw
    from mathutils.bvhtree import BVHTree

    bodies, work, name = (w for w in words if "=" not in w)
    work, (sex, which) = pathlib.Path(work), name.split("_", 1)
    body = pb.Body(pathlib.Path(bodies), sex, which)
    told = np.load(work / f"robe_{name}_m.npz")
    f = int(told["fine"])
    kept, points = np.load(work / f"light_{sex}.npz"), np.load(work / f"light_{sex}_{which}.npz")
    names = [str(n) for n in kept["names"]]
    lower = [n for n in names if n == "trousers" or n.startswith(("shaft", "slipper"))]
    coat = points["coat"].astype(float)
    net = light.coat_net({k: told[k] for k in told.files}, f)
    charts = {chart.name: chart.grid for chart in net.charts}
    pw.POSES.update(moves())
    found, said = {}, []
    pw.POSES["rest"], still = [], {}
    for pose in ("rest", *moves()):
        frames = pw.frames_of(body, pose)
        p = pw.posed(coat, kept["coat/weights"], frames)
        whose = np.concatenate([np.full(len(points[n]), n) for n in lower])
        side = np.where(np.concatenate([points[n][:, 0] for n in lower]) > 0, "left", "right")
        leg = np.vstack([pw.posed(points[n].astype(float), kept[f"{n}/weights"], frames) for n in lower])
        trees, normals, inner = {}, {}, {}
        for k in laid.TAILS:
            g = charts[k]
            faces = laid.grid_faces(*g.shape)
            q = p[g].reshape(-1, 3)
            way = np.cross(q[faces[:, 2]] - q[faces[:, 0]], q[faces[:, 3]] - q[faces[:, 1]])
            way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
            rest = coat[g].reshape(-1, 3)
            out = np.cross(rest[faces[:, 2]] - rest[faces[:, 0]], rest[faces[:, 3]] - rest[faces[:, 1]])
            if (out * (rest[faces].mean(1) * (1, 1, 0))).sum() < 0:
                way = -way
            r, c = np.divmod(np.arange(len(faces)), g.shape[1] - 1)
            trees[k], normals[k] = BVHTree.FromPolygons(q.tolist(), faces.tolist()), way
            inner[k] = (c > 0) & (c < g.shape[1] - 2) & (r > 1) & (r < g.shape[0] - 2)
        deep = through(laid.TAILS, normals, trees, inner, leg)
        if pose == "rest":                      # what lies outside at rest is a place this way of measuring takes wrongly: beside a slit, under the sash
            still = {tail: far > SEEN for tail, far in deep.items()}
            continue
        deep = {tail: np.where(still[tail], 0.0, far) for tail, far in deep.items()}
        parts = []
        for tail, far in deep.items():
            for part in dict.fromkeys(name.rstrip("-1") for name in whose):
                for leg_side in ("left", "right"):
                    here = far[(np.char.rstrip(whose, "-1") == part) & (side == leg_side)]
                    if (here > SEEN).any():
                        parts.append(f"{tail} by {leg_side} {part} {int((here > SEEN).sum())} places {here.max():.1f} cm")
        found[pose] = parts
        if parts:
            said.append(f"{pose}: " + ", ".join(parts))
    print(f"## {name}: a leg comes through a tail in {len(said)} of {len(found)} pictures; " + ("\n   ".join(["", *said]) or "none"), flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
