"""The dead of the skill bar's pictures: the project's own skeleton (real human bones of a CC0 set, laid on the game's joints by `dead_bones.py`), posed.

    python skillpic_dead.py <folder with dead_bones.py> <rest_pose.json> <folder of the bodies>

This writes `dead_bones_fitted.npz`, once. In a picture `bones(pose)` gives the corners, the faces and the bone each face belongs to. A pose names
directions: x to the figure's left, y backwards, z up; the front looks to -y. Centimetres.
"""

from __future__ import annotations

import json
import os
import pathlib
import sys

import numpy as np

FINGERS = ("thumb", "index", "middle", "ring", "pinky")
STANDS = {"pelvis": (0, 0, 0), "belly": (0, 0, 0), "chest": (0, 0, 0), "neck": (0, 0, 0), "head": (0, 0, 0), "jaw": 4,
          "upperarm_l": (0.30, 0.05, -1), "forearm_l": (0.16, -0.25, -1), "hand_l": (0.05, -0.25, -1), "upperarm_r": (-0.30, 0.05, -1), "forearm_r": (-0.16, -0.25, -1), "hand_r": (-0.05, -0.25, -1),
          "thigh_l": (0.10, -0.04, -1), "calf_l": (0.02, 0.08, -1), "foot_l": (0.25, -1, -0.45), "thigh_r": (-0.10, -0.04, -1), "calf_r": (-0.02, 0.08, -1), "foot_r": (-0.25, -1, -0.45), "fists": (0.25, 0.25), "lift": (0, 0, 0)}
KNOWN = {}


def turned(degrees, about):
    a, k = np.radians(degrees), np.asarray(about, float) / np.linalg.norm(about)
    cross = np.array(((0, -k[2], k[1]), (k[2], 0, -k[0]), (-k[1], k[0], 0)))
    return np.eye(3) + np.sin(a) * cross + (1 - np.cos(a)) * cross @ cross


def bent(angles):
    """Forward, to its left side, round itself: degrees about x, y and z."""
    return turned(angles[2], (0, 0, 1)) @ turned(angles[1], (0, 1, 0)) @ turned(angles[0], (1, 0, 0))


def from_to(a, b):
    """The shortest turn that takes the direction a to b."""
    a, b = np.asarray(a, float) / np.linalg.norm(a), np.asarray(b, float) / np.linalg.norm(b)
    axis = np.cross(a, b)
    size = np.linalg.norm(axis)
    if size < 1e-9:
        return np.eye(3)
    return turned(np.degrees(np.arctan2(size, a @ b)), axis)


def solved(pose, joints, parents):
    """Where every joint is and how it is turned: {joint: (place, turn)}."""
    p = {**STANDS, **pose}
    trunk = {"pelvis": bent(p["pelvis"])}
    for k, share in (("spine_01", 0.33), ("spine_02", 0.66), ("spine_03", 1.0)):
        trunk[k] = trunk["pelvis"] @ bent(np.array(p["belly"]) * share)
    for k, share in (("spine_04", 0.5), ("spine_05", 1.0)):
        trunk[k] = trunk["spine_03"] @ bent(np.array(p["chest"]) * share)
    trunk["neck_01"] = trunk["spine_05"] @ bent(np.array(p["neck"]) * 0.5)
    trunk["neck_02"] = trunk["spine_05"] @ bent(p["neck"])
    trunk["head"] = trunk["neck_02"] @ bent(p["head"])
    turn = dict(trunk)
    for n, s in enumerate("lr"):
        turn[f"clavicle_{s}"] = trunk["spine_05"]
        for bone, name, after in (("upperarm", "upperarm", "lowerarm"), ("lowerarm", "forearm", "hand"), ("hand", "hand", "middle_01"), ("thigh", "thigh", "calf"), ("calf", "calf", "foot"), ("foot", "foot", "ball")):
            over = {"upperarm": "clavicle", "lowerarm": "upperarm", "hand": "lowerarm", "thigh": "pelvis", "calf": "thigh", "foot": "calf"}[bone]
            above = turn[over if over == "pelvis" else f"{over}_{s}"]
            now = above @ (joints[f"{after}_{s}"] - joints[f"{bone}_{s}"])
            turn[f"{bone}_{s}"] = from_to(now, p[f"{name}_{s}"]) @ above
        rolled = p.get(f"roll_{s}", 0)
        if rolled:
            turn[f"hand_{s}"] = turned(rolled, p[f"hand_{s}"]) @ turn[f"hand_{s}"]
        # THE FINGERS close round the axis across the palm: from the forefinger's knuckle to the little one's.
        across = joints[f"pinky_01_{s}"] - joints[f"index_01_{s}"]
        along = joints[f"middle_01_{s}"] - joints[f"hand_{s}"]
        palm = np.cross(along, across) * (1 if s == "l" else -1)
        way = 1 if np.cross(across, along) @ palm > 0 else -1
        way *= p.get(f"inward_{s}", 1)
        close = p["fists"][n]
        for finger in FINGERS:
            for k, much in enumerate((62, 88, 58) if finger != "thumb" else (18, 34, 42), 1):
                over = f"{finger}_metacarpal_{s}" if k == 1 and finger != "thumb" else f"hand_{s}" if k == 1 else f"{finger}_0{k - 1}_{s}"
                above = turn.get(over, turn[f"hand_{s}"])
                axis = across if finger != "thumb" else across * 0.6 + along * 0.8
                turn[f"{finger}_0{k}_{s}"] = above @ turned(way * much * close, axis)
    done = {}

    def put(name):
        if name not in done:
            over = parents.get(name)
            if over is None or over not in joints:
                done[name] = joints[name] + np.asarray(p["lift"], float), turn.get(name, np.eye(3))
            else:
                place, swung = put(over)
                done[name] = place + swung @ (joints[name] - joints[over]), turn.get(name, swung)
        return done[name]
    for name in joints:
        put(name)
    return done


def loaded():
    if not KNOWN:
        d = np.load(pathlib.Path(os.environ["SKILLPIC_BODIES"]) / "dead_bones_fitted.npz", allow_pickle=False)
        KNOWN.update({k: d[k] for k in d.files})
        KNOWN["at"] = dict(zip([str(k) for k in d["joint_names"]], d["joint_places"], strict=True))
        KNOWN["over"] = {str(a): str(b) or None for a, b in zip(d["joint_names"], d["joint_over"], strict=True)}
    return KNOWN


def bones(pose, only=None, without=None):
    """The skeleton in a pose: corners, faces (three or four corners each) and the joints. `only` and `without` pick bones by how their names begin."""
    k = loaded()
    done = solved(pose, k["at"], k["over"])
    names = [str(n) for n in k["joint_names"]]
    new = np.zeros_like(k["corners"], dtype=float)
    for i in np.flatnonzero(k["share"].max(0) > 0):
        share = k["share"][:, i:i + 1]
        place, turn = done[names[i]]
        new += share * ((k["corners"] - k["at"][names[i]]) @ turn.T + place)
    # THE LOWER JAW opens about the line between its two joints, in front of the ears.
    jaw = k["piece"] < k["jaws"]
    place, turn = done["head"]
    open_ = {**STANDS, **pose}["jaw"]
    hinge = place + turn @ np.array((0, 0.5, 6.5))
    new[jaw] = (new[jaw] - hinge) @ (turn @ turned(open_, (1, 0, 0)) @ turn.T).T + hinge
    pieces = [str(n) for n in k["piece_names"]]
    keep = np.array([(only is None or n.startswith(tuple(only))) and not (without and n.startswith(tuple(without))) for n in pieces])[k["piece"]]
    faces = [tuple(int(c) for c in f if c >= 0) for f in k["faces"] if keep[f[0]]]
    used = np.unique([c for f in faces for c in f])
    row = np.full(len(new), -1)
    row[used] = np.arange(len(used))
    return new[used], [tuple(row[c] for c in f) for f in faces], done


def fit(scripts, rest, out):
    sys.path.insert(0, str(scripts))
    import dead_bones as d
    rest = json.loads(pathlib.Path(rest).read_text())
    joints = d.joints_of(rest["base"])
    names = [k for k in joints if k in rest["parents"]]
    found = d.fitted(joints)
    order = sorted(found, key=lambda n: (not n.startswith("jaw"), n))
    corners, faces, share, piece = [], [], [], []
    many = 0
    for i, n in enumerate(order):
        one = found[n]
        corners.append(one.corners)
        f = np.array(one.faces, int)
        if f.shape[1] == 3:
            f = np.c_[f, np.full(len(f), -1)]
        faces.append(np.where(f >= 0, f + many, -1))
        s = np.zeros((len(one.corners), len(names)))
        for k, v in one.hangs.items():
            s[:, names.index(k)] = v
        share.append(s)
        piece.append(np.full(len(one.corners), i))
        many += len(one.corners)
    np.savez_compressed(pathlib.Path(out) / "dead_bones_fitted.npz", corners=np.concatenate(corners), faces=np.concatenate(faces), share=np.concatenate(share), piece=np.concatenate(piece), piece_names=order,
                        jaws=sum(n.startswith("jaw") for n in order), joint_names=names, joint_places=np.array([joints[k] for k in names]), joint_over=[rest["parents"][k] or "" for k in names])
    print("FITTED", len(order), "bones,", many, "corners,", sum(n.startswith("jaw") for n in order), "of the lower jaw")


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    fit(*sys.argv[1:4])
