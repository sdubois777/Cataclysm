"""A real human skeleton on the joints of the player's own skeleton, as numbers only: no Blender in here.

The bones come from `human_bones.npz` (see `human_bones_extract.py`: Blender Studio, CC0). `fitted` lays every one of them between the two joints it
connects in a man, so that all clips made on those joints move a skeleton whose ends stay in their sockets. Directions are Blender's: the front is
-Y, the left hand is at +X, up is +Z, in centimetres.

WHAT IS CHANGED ON A BONE is its length (at most a tenth) and never its shape. The backbone, the ribs and the skull keep their places to each other:
the trunk of the player's skeleton is that of a man of 180 cm, and the bones are those of a man of 176 cm.
"""

from __future__ import annotations

import pathlib
from dataclasses import dataclass

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
FINGERS = ("index", "middle", "ring", "little")
SPINE = ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head")
#: The trunk goes up by this much, and its upper part back by that much: so high and so far behind lie the player's hips, neck and head.
UP, BACK = 0.9, 2.0
FLIP = np.array((-1.0, 1.0, 1.0))


@dataclass
class Bone:
    """One bone: corners, four-sided faces (the fourth is -1 where there are three), and how much of it hangs on which joint."""

    corners: np.ndarray
    faces: np.ndarray
    hangs: dict[str, np.ndarray]


def read(path=None) -> dict[str, tuple[np.ndarray, np.ndarray, np.ndarray]]:
    """Every bone as {name: (corners, faces, the joint nearer to the body)}. What a man has twice ends in `.l` and `.r`."""
    # SOURCE AND LICENCE: "Human Base Meshes" 1.4.1 by the Blender Studio, public domain (CC0); its collection "Skeleton - Realistic" and nothing else.
    kept = np.load(path or HERE / "human_bones.npz")
    out = {}
    for key in (k.removesuffix("|at") for k in kept if k.endswith("|at")):
        corners, faces, at = kept[key + "|corners"].astype(float), kept[key + "|faces"], kept[key + "|at"].astype(float)
        if len(faces) == 0:
            continue
        limb = not key.startswith(("spine", "hip", "sacral", "coccygeal", "skull", "ripcage"))
        if limb:
            back = np.where(faces[:, 3:] < 0, np.c_[faces[:, 2::-1], faces[:, 3]], faces[:, ::-1])
            out[key + ".l"], out[key + ".r"] = (corners, faces, at), (corners * FLIP, back, at * FLIP)
        else:
            out[key] = corners, faces, at
    return out


def unit(a):
    return np.asarray(a, float) / np.linalg.norm(a)


def frame(along, beside):
    """Three directions at right angles as columns: along a bone, as nearly as possible to `beside`, and the third."""
    a = unit(along)
    b = unit(np.asarray(beside, float) - a * (a @ np.asarray(beside, float)))
    return np.stack((a, b, np.cross(a, b)), 1)


def laid(corners, was, now, thick=1.0):
    """Bring a bone from between two points to between two others. `was` and `now` are (from, to, beside at the first end, beside at the other end).

    Where the two ends do not turn by the same angle, the bone is twisted along its length, as a forearm is.
    """
    (a, b, *sides), (p, q, *goals) = was, now
    a, b, p, q = (np.asarray(k, float) for k in (a, b, p, q))
    old, new = frame(b - a, sides[0]), frame(q - p, goals[0])
    own = (corners - a) @ old
    share = np.clip(own[:, 0] / np.linalg.norm(b - a), 0, 1)
    turn = 0.0
    if len(sides) > 1:
        first, last = (np.arctan2(*((unit(s) @ f)[[2, 1]])) for s, f in ((sides[1], old), (goals[1], new)))
        turn = (last - first + np.pi) % (2 * np.pi) - np.pi
    c, s = np.cos(turn * share), np.sin(turn * share)
    own = np.stack((own[:, 0] * np.linalg.norm(q - p) / np.linalg.norm(b - a), thick * (own[:, 1] * c - own[:, 2] * s), thick * (own[:, 1] * s + own[:, 2] * c)), 1)
    return own @ new.T + p


def trunk(points):
    points = np.asarray(points, float)
    return points + np.stack((0 * points[..., 2], BACK * np.clip((points[..., 2] - 100) / 28, 0, 1), 0 * points[..., 2] + UP), -1)


def along_the_back(joints, z) -> dict[str, np.ndarray]:
    """How much of something at the height `z` hangs on each joint of the back. The share passes softly from one to the next."""
    z = np.asarray(z, float)
    high = np.array([joints[k][2] for k in SPINE])
    gap = np.diff(high)
    passed = [np.ones_like(z)]
    for k in range(1, len(SPINE)):
        half = 0.45 * min(gap[k - 1], gap[k] if k < len(gap) else gap[k - 1])
        t = np.clip((z - high[k] + half) / (2 * half), 0, 1)
        passed.append(t * t * (3 - 2 * t))
    passed.append(np.zeros_like(z))
    return {name: passed[k] - passed[k + 1] for k, name in enumerate(SPINE)}


def _ribs(bones, joints, out):
    chest, collar = 133.0, 142.0  # the breastbone's long part, and its upper one that carries the first ribs and the collar bones
    for name in (k for k in bones if k.startswith("ripcage")):
        corners, faces, _ = bones[name]
        new = trunk(corners)
        if abs(corners[:, 0].mean()) < 1.0:  # the breastbone, in two pieces
            share = along_the_back(joints, np.full(len(new), collar if new[:, 2].mean() > 141 else chest))
        else:
            behind = np.argsort(np.abs(corners[:, 0]))
            behind = behind[corners[behind, 1] > 0][:12]
            root, breast = along_the_back(joints, new[behind, 2].mean()), along_the_back(joints, collar if new[behind, 2].mean() > 147 else chest)
            ahead = np.clip((2.0 - corners[:, 1]) / 13.0, 0, 1)
            share = {k: root[k] * (1 - ahead) + breast[k] * ahead for k in SPINE}
        out[name] = Bone(new, faces, share)


def _arm(bones, joints, out, s):
    j = {k: joints[f"{k}_{s}"] for k in ("clavicle", "upperarm", "lowerarm", "hand", "index_01", "middle_01", "ring_01", "pinky_01")}
    at = {k: bones[f"{k}.{s}"][2] for k in ("arm_humerus", "arm_ulna", "hand_center", *(f"proximal.{f}" for f in FINGERS))}
    ones = lambda name, bone: {bone: np.ones(len(bones[name][0]))}  # noqa: E731
    shoulder, elbow, wrist = at["arm_humerus"], at["arm_ulna"], at["hand_center"]

    # THE SHOULDER BLADE turns on the ribs until its socket lies at the joint; the collar bone keeps its end at the breastbone.
    blade, collar = bones[f"shoulder_scapula.{s}"][0], bones[f"clavicle.{s}"][0]
    inner = blade[np.argsort(np.abs(blade[:, 0]))[:40]].mean(0)
    now = (trunk(inner), j["upperarm"], (0, 0, 1))
    new = laid(blade, (inner, shoulder, (0, 0, 1)), now, 1.02)
    out[f"shoulder_scapula.{s}"] = Bone(new, bones[f"shoulder_scapula.{s}"][1], ones(f"shoulder_scapula.{s}", f"clavicle_{s}"))
    order = np.argsort(np.abs(collar[:, 0]))
    near, far = collar[order[:10]].mean(0), collar[order[-10:]].mean(0)
    goal = laid(far[None], (inner, shoulder, (0, 0, 1)), now, 1.02)[0]
    # ITS INNER END STAYS AT THE BREASTBONE and the rest goes with the shoulder; the bend is spread over a third of it, less than one sees.
    free = np.clip((collar - near) @ unit(far - near) / (0.35 * np.linalg.norm(far - near)), 0, 1)
    held = {k: v * (1 - free) for k, v in along_the_back(joints, 142.0).items() if v > 0}
    out[f"clavicle.{s}"] = Bone(laid(collar, (near, far, (0, 0, 1)), (trunk(near), goal, (0, 0, 1)), 1.05), bones[f"clavicle.{s}"][1], {**held, f"clavicle_{s}": free})

    # THE LINE THE ELBOW TURNS ABOUT is read from the bone: it runs through the two knobs at the lower end of the upper arm, where that is widest.
    knobs = bones[f"arm_humerus.{s}"][0]
    knobs = knobs[(knobs - shoulder) @ unit(elbow - shoulder) > 0.88 * np.linalg.norm(elbow - shoulder)]
    flat = knobs - knobs.mean(0)
    flat -= np.outer(flat @ unit(elbow - shoulder), unit(elbow - shoulder))
    bend_was, bend = np.linalg.svd(flat, full_matrices=False)[2][0], np.cross(j["lowerarm"] - j["upperarm"], j["hand"] - j["lowerarm"])
    bend_was = bend_was * np.sign(bend_was @ np.cross(elbow - shoulder, wrist - elbow))
    name = f"arm_humerus.{s}"
    out[name] = Bone(laid(bones[name][0], (shoulder, elbow, bend_was), (j["upperarm"], j["lowerarm"], bend), 1.0), bones[name][1], ones(name, f"upperarm_{s}"))
    over_was, over = at["proximal.little"] - at["proximal.index"], j["pinky_01"] - j["index_01"]
    for name in (f"arm_ulna.{s}", f"arm_radius.{s}"):
        out[name] = Bone(laid(bones[name][0], (elbow, wrist, bend_was, over_was), (j["lowerarm"], j["hand"], bend, over), 1.05), bones[name][1], ones(name, f"lowerarm_{s}"))

    # THE HAND is one piece as far as the knuckles; what is left over goes evenly along each bone of it.
    was, now = frame(at["proximal.middle"] - wrist, over_was), frame(j["middle_01"] - j["hand"], over)
    size = np.array((np.linalg.norm(j["middle_01"] - j["hand"]) / np.linalg.norm(at["proximal.middle"] - wrist), abs(over @ now[:, 1]) / abs(over_was @ was[:, 1]), 1.10))
    to_hand = lambda p: ((np.asarray(p, float) - wrist) @ was * size) @ now.T + j["hand"]  # noqa: E731
    name = f"hand_center.{s}"
    out[name] = Bone(to_hand(bones[name][0]), bones[name][1], ones(name, f"hand_{s}"))
    for finger in ("thumb", *FINGERS):
        named = "pinky" if finger == "little" else finger
        own = [f"metacarpal.{finger}.{s}", f"proximal.{finger}.{s}", *([f"middle.{finger}.{s}"] if finger != "thumb" else []), f"distal.{finger}.{s}"]
        hang = [f"{named}_{k}_{s}" for k in (("01", "02", "03") if finger == "thumb" else ("metacarpal", "01", "02", "03"))]
        before = None
        for k, (name, bone) in enumerate(zip(own, hang, strict=True)):
            corners, faces, a = bones[name]
            if k + 1 < len(own):
                b, q = bones[own[k + 1]][2], joints[hang[k + 1]]
            if k == 0:
                p = to_hand(a)
            elif k + 1 == len(own):  # the last one goes on in its own direction as far as it is long
                way_was, way_now = frame(before[1] - before[0], over_was), frame(before[3] - before[2], over)
                tip = corners[np.argmax((corners - a) @ (a - before[0]))]
                b, p = tip, joints[bone]
                q = p + 1.08 * (tip - a) @ way_was @ way_now.T
            else:
                p = joints[bone]
            out[name] = Bone(laid(corners, (a, b, over_was), (p, q, over), 1.10), faces, ones(name, bone))
            before = a, b, p, q


def _leg(bones, joints, out, s):
    hip, knee, ankle, ball = (joints[f"{k}_{s}"] for k in ("thigh", "calf", "foot", "ball"))
    hip_was, knee_was, ankle_was = (bones[f"{k}.{s}"][2] for k in ("leg_femur", "leg_tibula", "foot_talus"))
    ahead = (0, -1, 0)
    for name, was, now, bone in (("leg_femur", (hip_was, knee_was), (hip, knee), "thigh"), ("leg_tibula", (knee_was, ankle_was), (knee, ankle), "calf"), ("leg_fibula", (knee_was, ankle_was), (knee, ankle), "calf")):
        corners, faces, _ = bones[f"{name}.{s}"]
        out[f"{name}.{s}"] = Bone(laid(corners, (*was, ahead), (*now, ahead), 1.02), faces, {f"{bone}_{s}": np.ones(len(corners))})
    corners, faces, _ = bones[f"leg_patella.{s}"]
    half = np.full(len(corners), 0.5)
    out[f"leg_patella.{s}"] = Bone(laid(corners, (hip_was, knee_was, ahead), (hip, knee, ahead), 1.02), faces, {f"thigh_{s}": half, f"calf_{s}": half})
    ball_was = np.mean([bones[f"proximal.{k}.{s}"][2] for k in (1, 2, 3)], 0)
    turn = np.arctan2(*(ball - ankle)[:2]) - np.arctan2(*(ball_was - ankle_was)[:2])
    c, d, size = np.cos(-turn), np.sin(-turn), np.linalg.norm((ball - ankle)[:2]) / np.linalg.norm((ball_was - ankle_was)[:2])
    spin = size * np.array(((c, -d), (d, c)))
    for name in (k for k in bones if k.endswith(f".{s}") and (k.startswith(("foot_", "metatarsal")) or k.split(".")[1] in "12345")):
        corners, faces, _ = bones[name]
        new = np.c_[(corners[:, :2] - ankle_was[:2]) @ spin.T + ankle[:2], corners[:, 2] * ankle[2] / ankle_was[2]]
        out[name] = Bone(new, faces, {f"{'ball' if name.split('.')[0] in ('proximal', 'middle', 'distal') else 'foot'}_{s}": np.ones(len(corners))})


def fitted(joints, path=None) -> dict[str, Bone]:
    """The whole skeleton on these joints: {bone: Bone}. The lower jaw and its teeth are the bones whose names begin with `jaw`."""
    bones, out = read(path), {}
    for name in ("hip", "sacral", "coccygeal"):
        corners, faces, _ = bones[name]
        out[name] = Bone(trunk(corners), faces, {"pelvis": np.ones(len(corners))})
    for name in (k for k in bones if k.startswith("spine")):
        corners, faces, _ = bones[name]
        new = trunk(corners)
        body = new[new[:, 1] < np.quantile(new[:, 1], 0.4), 2].mean()
        out[name] = Bone(new, faces, {k: np.full(len(new), v) for k, v in along_the_back(joints, body).items() if v > 0})
    _ribs(bones, joints, out)
    for name in (k for k in bones if k.startswith("skull")):
        corners, faces, _ = bones[name]
        lower = name == "skull_01" or (name != "skull_00" and corners[:, 2].mean() < 158.75)
        out[name.replace("skull", "jaw") if lower else name] = Bone(trunk(corners), faces, {"head": np.ones(len(corners))})
    for s in "lr":
        _arm(bones, joints, out, s)
        _leg(bones, joints, out, s)
    missing = set(bones) - {k.replace("jaw", "skull") for k in out}
    if missing:
        raise RuntimeError(f"no place was found for {sorted(missing)}")
    return out


# moving it ---------------------------------------------------------------------------------------------------------------------------------


def matrix(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def joints_of(rest) -> dict[str, np.ndarray]:
    """The joints out of `{bone: (place, turning)}` as Unreal counts, with +Y in front."""
    return {name: np.array(place, float) * (1, -1, 1) for name, (place, _) in rest.items()}


def moved(corners, hangs, rest, now):
    """Corners after every joint has gone from `rest` to `now`, both `{bone: (place, turning)}` as Unreal counts."""
    flip = np.array((1.0, -1.0, 1.0))
    seen, new = np.asarray(corners, float) * flip, np.zeros_like(corners, dtype=float)
    for bone, share in hangs.items():
        turn = matrix(now[bone][1]) @ matrix(rest[bone][1]).T
        new += np.asarray(share)[:, None] * ((seen - np.array(rest[bone][0])) @ turn.T + np.array(now[bone][0]))
    return new * flip
