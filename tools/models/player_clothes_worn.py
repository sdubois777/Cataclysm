"""How the clothes go with the body: which bones hold each point, seven poses, the game's light nets, and what is measured.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_clothes_worn.py --
    B check <work folder> [Man Woman]       skin through cloth in the poses and at the nine mixes of weight and muscle

Runs inside Blender. The poses are drawn by hand after the game's movements (stand, run, a weapon in both hands, a swing), not taken
from its clips. Lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402

try:
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:         # outside Blender only the sums are of use
    Vector = BVHTree = None

PIECES = ("trousers", "shirt", "wraps", "cord")
MOST_BONES = 4

# A pose: (bone, axis, degrees), turned about the axes of the room: +X leans the trunk forward and swings a limb back, +Y lowers the
# left arm and raises the right, +Z turns to the body's left... each bone takes what hangs on it along.
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def both(bone, axis, degrees, mirrored=None):
    other = degrees if axis == X else -degrees
    return [(f"{bone}_l", axis, degrees), (f"{bone}_r", axis, other if mirrored is None else mirrored)]


POSES = {
    "standing": both("upperarm", Y, 20) + both("lowerarm", X, 6),
    "run 1": [("spine_02", X, 7), ("spine_04", Z, -9), ("thigh_l", X, -58), ("calf_l", X, 62), ("foot_l", X, 0), ("thigh_r", X, 26), ("calf_r", X, 42), ("foot_r", X, 25)]
    + both("upperarm", Y, 22) + [("upperarm_l", X, 38), ("lowerarm_l", X, -45), ("upperarm_r", X, -34), ("lowerarm_r", X, -55)],
    "run 2": [("spine_02", X, 7), ("spine_04", Z, 5), ("thigh_l", X, 6), ("calf_l", X, 18), ("thigh_r", X, -14), ("calf_r", X, 96), ("foot_r", X, 20)]
    + both("upperarm", Y, 22) + [("upperarm_l", X, -8), ("lowerarm_l", X, -55), ("upperarm_r", X, 14), ("lowerarm_r", X, -55)],
    "both hands": [("thigh_l", X, -22), ("calf_l", X, 26), ("thigh_r", X, 10), ("calf_r", X, 14), ("spine_03", Z, -10)]
    + [("upperarm_l", Y, 18), ("upperarm_l", X, -42), ("upperarm_l", Z, -28), ("lowerarm_l", X, -38), ("upperarm_r", Y, -18), ("upperarm_r", X, -26), ("upperarm_r", Z, 12), ("lowerarm_r", X, -48)],
    "swing 1": [("spine_02", X, -8), ("spine_04", Z, 22), ("thigh_l", X, -20), ("calf_l", X, 20), ("thigh_r", X, 16), ("calf_r", X, 16), ("clavicle_l", Y, -14), ("clavicle_r", Y, 14)]
    + [("upperarm_l", Y, 14), ("upperarm_l", X, -128), ("upperarm_l", Z, -14), ("lowerarm_l", X, -44), ("upperarm_r", Y, -14), ("upperarm_r", X, -132), ("upperarm_r", Z, 14), ("lowerarm_r", X, -48)],
    "swing 2": [("spine_02", X, 10), ("spine_03", Z, -14), ("spine_04", Z, -12), ("thigh_l", X, -48), ("calf_l", X, 52), ("thigh_r", X, 24), ("calf_r", X, 18), ("foot_r", X, 12)]
    + [("upperarm_l", Y, 16), ("upperarm_l", X, -70), ("upperarm_l", Z, -20), ("lowerarm_l", X, -14), ("upperarm_r", Y, -16), ("upperarm_r", X, -74), ("upperarm_r", Z, 26), ("lowerarm_r", X, -16)],
    "swing 3": [("spine_01", X, 12), ("spine_02", X, 12), ("spine_03", Z, -20), ("spine_04", Z, -16), ("thigh_l", X, -72), ("calf_l", X, 78), ("thigh_r", X, 34), ("calf_r", X, 24), ("foot_r", X, 20)]
    + [("upperarm_l", Y, 14), ("upperarm_l", X, -30), ("upperarm_l", Z, 10), ("lowerarm_l", X, -16), ("upperarm_r", Y, -20), ("upperarm_r", X, -38), ("upperarm_r", Z, 42), ("lowerarm_r", X, -20)],
}


def turned(axis, degrees):
    a, (x, y, z) = np.radians(degrees), axis
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]], float)
    return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * k @ k


def frames_of(body: pb.Body, pose: str):
    """For each bone, how it moves the skin it holds: a turn and a shift."""
    own = {}
    for bone, axis, degrees in POSES[pose]:
        own[bone] = turned(axis, degrees) @ own.get(bone, np.eye(3))
    out = np.zeros((len(body.bones), 3, 4))
    for i, bone in enumerate(body.bones):           # a bone stands after the bone it hangs on
        up = body.parents[i]
        r, t = (np.eye(3), np.zeros(3)) if up < 0 else (out[up, :, :3], out[up, :, 3])
        q, j = own.get(bone, np.eye(3)), body.joints[i]
        out[i, :, :3] = r @ q
        out[i, :, 3] = r @ (j - q @ j) + t
    return out


def posed(points, weights, frames):
    m = np.einsum("pb,bij->pij", weights, frames)
    return np.einsum("pij,pj->pi", m[:, :, :3], points) + m[:, :, 3]


def fewest(w):
    """At most four bones a point."""
    w = w.copy()
    drop = np.argsort(-w, axis=1)[:, MOST_BONES:]
    np.put_along_axis(w, drop, 0.0, axis=1)
    return w / np.maximum(w.sum(1, keepdims=True), 1e-9)


def skin_weights(body, points, faces, mask, rounds):
    """The weights of the skin next to each point, evened out along the cloth."""
    fs = body.faces[mask[body.faces].all(1)]
    tree = BVHTree.FromPolygons(body.corners.tolist(), fs.tolist())
    w = np.zeros((len(points), len(body.bones)))
    for i, p in enumerate(points):
        at, _, face, _ = tree.find_nearest(Vector(p))
        t = body.corners[fs[face]]
        d = np.linalg.norm(t - np.array(at), axis=1) + 0.05
        w[i] = ((1 / d)[:, None] * body.weights[fs[face]]).sum(0) / (1 / d).sum()
    return evened(w, faces, rounds)


def evened(w, faces, rounds, where=None):
    """Weights evened out along the cloth, among the points `where` says."""
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    if where is not None:
        e = e[where[e].all(1)]
    many = np.bincount(e.ravel(), minlength=len(w))[:, None]
    for _ in range(rounds):
        more = np.zeros_like(w)
        np.add.at(more, e[:, 0], w[e[:, 1]])
        np.add.at(more, e[:, 1], w[e[:, 0]])
        w = np.where(many > 0, 0.5 * w + 0.5 * more / np.maximum(many, 1), w)
    return w


def held_by(body: pb.Body, told) -> dict:
    """{piece: weights} for the four pieces of one body."""
    f, out = int(told["fine"]), {}
    trunk = body.trunk
    p = told["shirt_done"]
    w = skin_weights(body, p, told["shirt_done_faces"], trunk, 8 * f)
    cord_z = float(told["cord_at"])
    down = 1 - pc.smooth(p[:, 2], cord_z - 9, cord_z - 1)
    out["trousers"] = fewest(skin_weights(body, told["trousers_done"], told["trousers_faces"], trunk, 6 * f))
    # the skirt goes as the trousers under it go: half and half with the thighs, a raised one would come through it
    legs, own = BVHTree.FromPolygons(told["trousers_done"].tolist(), told["trousers_faces"].tolist()), told["trousers_faces"]
    hip = np.zeros_like(w)
    for i in np.flatnonzero(down > 0):
        hip[i] = out["trousers"][own[legs.find_nearest(Vector(p[i]))[2]]].mean(0)
    hip = evened(hip, told["shirt_done_faces"], 2 * f, down > 0)
    out["shirt"] = fewest(w * (1 - down[:, None]) + hip * down[:, None])
    out["wraps"] = fewest(skin_weights(body, told["wraps"], told["wraps_faces"], trunk, 2 * f))
    tree = BVHTree.FromPolygons(p.tolist(), told["shirt_done_faces"].tolist())
    faces = told["shirt_done_faces"]
    out["cord"] = np.array([out["shirt"][faces[tree.find_nearest(Vector(q))[2]]].mean(0) for q in told["cord"]])
    out["cord"] = fewest(out["cord"])
    return out


def points_of(told, piece):
    done = f"{piece}_done"
    return told[done] if done in told else told[piece]


def faces_of(told, piece):
    done = f"{piece}_done_faces"
    return told[done] if done in told else told[f"{piece}_faces"]


def tree_of(points, faces):
    return BVHTree.FromPolygons(np.asarray(points).tolist(), np.asarray(faces).tolist())


def at_the_rim(faces):
    """Which faces lie at an open edge."""
    e = np.sort(np.stack([faces[:, [k, (k + 1) % 4]] for k in range(4)], 1), 2)
    _, back, many = np.unique(e.reshape(-1, 2), axis=0, return_inverse=True, return_counts=True)
    return (many[back.ravel()].reshape(-1, 4) == 1).any(1)


class Cover:
    """Which points of the skin the clothes cover, and how many of them stand out before the cloth.

    A point counts as covered when the middle body's cloth lies before it within 9 cm along its own normal and an arm holds less
    than a third of it. The garment is remembered: a thigh is asked against the trousers, not against the shirt's hem above it."""

    def __init__(self, body, told):
        self.body, self.points = body, {}
        for piece in ("trousers", "shirt", "wraps"):
            tree = tree_of(points_of(told, piece), faces_of(told, piece))
            own = []
            for i in np.flatnonzero(body.arm < 0.33):
                way = Vector(body.normals[i])
                hit = tree.ray_cast(Vector(body.corners[i]), way, 9.0)
                if hit[0] is not None and hit[1].dot(way) > 0.3:
                    own.append(i)
            self.points[piece] = np.array(own, int)

    def out(self, skin, clothes, faces, least=0.05):
        """{piece: (how many points of skin stand out of it, how far the furthest, where)}"""
        found = {}
        for piece, own in self.points.items():
            tree = tree_of(clothes[piece], faces[piece])
            rim = at_the_rim(faces[piece])
            far = np.zeros(len(own))
            for k, i in enumerate(own):
                at, n, face, _ = tree.find_nearest(Vector(skin[i]), 6.0)
                if at is not None and not rim[face]:        # beyond a hem the skin is bare, not through the cloth
                    far[k] = (Vector(skin[i]) - at).dot(n)
            worst = own[far.argmax()] if len(own) else 0
            found[piece] = (int((far > least).sum()), float(far.max(initial=0)), self.body.corners[worst])
        return found


def told_of(found):
    return ", ".join(f"{piece} {many}" + (f" (furthest {far:.1f} cm at {at.round(0).astype(int).tolist()})" if many else "") for piece, (many, far, at) in found.items())


def outline(folder, name):
    """How broad the dressed body is in the front view, in cm: at the belt, at the chest, at the hips; and her own waist."""
    body, told = pb.Body(folder, *name.split("_", 1)), np.load(pathlib.Path(folder) / f"clothes_{name}.npz")
    p, belt = np.vstack([points_of(told, "shirt"), points_of(told, "trousers"), told["cord"]]), float(told["cord_at"])

    def broad(points, low, high):
        own = points[(points[:, 2] >= low) & (points[:, 2] <= high)]
        return float(np.ptp(own[:, 0]))

    skin = body.corners[body.trunk]
    at_belt = broad(p, belt - 1.2, belt + 1.0)
    chest, hips = max(broad(p, z, z + 2) for z in range(126, 136)), max(broad(p, z, z + 2) for z in range(80, 98))
    over = max(broad(p, z, z + 1) for z in np.arange(belt + 1, belt + 6))
    print(f"## {name}: belt at {belt:.0f} cm high, {at_belt:.1f} broad, own waist {broad(skin, belt - 1.5, belt + 1.5):.1f} ({at_belt / broad(skin, belt - 1.5, belt + 1.5):.2f}); "
          f"just over the belt {over:.1f}; chest {chest:.1f} ({chest / at_belt:.2f} of the belt), hips {hips:.1f} ({hips / at_belt:.2f})", flush=True)


def check(folder, sex):
    folder = pathlib.Path(folder)
    at = {w: pb.Body(folder, sex, w) for w in (pb.MIDDLE, *pb.ENDS) if (folder / f"clothes_{sex}_{w}.npz").is_file()}
    told = {w: dict(np.load(folder / f"clothes_{sex}_{w}.npz")) for w in at}
    middle, mid = at[pb.MIDDLE], told[pb.MIDDLE]
    held = held_by(middle, mid)
    np.savez_compressed(folder / f"held_{sex}.npz", **held)
    faces = {piece: faces_of(mid, piece) for piece in PIECES}
    f = int(mid["fine"])
    light = {piece: 2 * len(own) for piece, own in pc.light_faces(mid, f, sex).items()}
    print(f"## {sex}: triangles of the game's nets {light}, wraps {2 * len(faces['wraps']) // f ** 2}, cord and lace about {2 * len(faces['cord']) // f ** 2 * 3 // 4}")
    for piece in PIECES:
        same = all(np.array_equal(faces_of(told[w], piece), faces[piece]) for w in at)
        print(f"## {sex} {piece}: {len(points_of(mid, piece))} points, the same faces on all {len(at)}: {same}")
    cover = Cover(middle, mid)
    print(f"## {sex}: points of skin covered: { {k: len(v) for k, v in cover.points.items()} }. SKIN THROUGH THE CLOTH:")
    for weight in ("Weight_Low", None, "Weight_High"):
        for muscle in ("Muscle_Low", None, "Muscle_High"):
            ends = [w for w in (weight, muscle) if w]
            skin = middle.corners + sum(at[w].corners - middle.corners for w in ends)
            clothes = {piece: points_of(mid, piece) + sum(points_of(told[w], piece) - points_of(mid, piece) for w in ends) for piece in PIECES}
            print(f"## {sex} mix {' + '.join(ends) or 'Middle'}: {told_of(cover.out(skin, clothes, faces))}", flush=True)
    for pose in POSES:
        for which in at:
            frames = frames_of(at[which], pose)
            clothes = {piece: posed(points_of(told[which], piece), held[piece], frames) for piece in PIECES}
            print(f"## {sex} {pose} {which}: {told_of(cover.out(posed(at[which].corners, at[which].weights, frames), clothes, faces))}", flush=True)


if __name__ == "__main__" and "outline" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    for name in words[2:]:
        outline(words[1], name)
if __name__ == "__main__" and "check" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    for sex in words[2:] or pb.SEXES:
        check(words[1], sex)
