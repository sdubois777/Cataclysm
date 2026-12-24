"""A dressed person for pictures: a stand-in for the player's character, never for the game, so triangles do not matter.

    blender --background --factory-startup --disable-autoexec --python person_models.py -- body <human_base_meshes_bundle.blend> <folder>
    blender --background --factory-startup --disable-autoexec --python person_models.py -- dress <folder> <a name out of POSES>
    blender --background --factory-startup --disable-autoexec --python person_models.py -- look <folder> <pose> ...
    blender --background --factory-startup --disable-autoexec --python person_models.py -- save <folder> <pose> ...

`body` takes "Body Male - Realistic" out of the Blender Studio's human base meshes 1.4.1 (public domain, CC0) and writes it as numbers, 180 cm tall,
the middle at X = 0, the front at -Y; the bundle is only read. `dress` moves it from the way it was made into a pose while the coat, its skirt, the hood
and the cape are simulated as cloth on it. `save` puts steel, belt, pouch, strap and sword on what came out and writes `person_<pose>.blend` with one
collection, `person`; `look` does the same and takes pictures of it, in plain grey and in colour. Lengths are centimetres. NOTHING HERE USES AN ART PACK.
"""

from __future__ import annotations

import heapq
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, spline, tube_mesh  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402
from mathutils.bvhtree import BVHTree  # noqa: E402
from mathutils.kdtree import KDTree  # noqa: E402

bpy = kit.bpy

#: Where each bone begins and ends in the body as it was made, for the left side (+X); the right side is its mirror image.
MIDDLE = {"pelvis": ((0, 0, 95), (0, 0, 104)), "belly": ((0, 0, 104), (0, 1, 120)), "chest": ((0, 1, 120), (0, 1, 148)), "neck": ((0, 1, 148), (0, -2, 158)), "head": ((0, -2, 158), (0, -4, 180))}
SIDE = {"collar": ((3, 0, 146), (18.5, 1.5, 144)), "upperarm": ((18.5, 1.5, 144), (31.5, 0.5, 117)), "forearm": ((31.5, 0.5, 117), (40, -6.5, 95)), "hand": ((40, -6.5, 95), (44, -12, 83)),
        "thigh": ((10, -1.5, 90), (15.5, 2, 48)), "calf": ((15.5, 2, 48), (18.3, 6.5, 10)), "foot": ((18.3, 6.5, 10), (24, -9, 2.5))}
ABOVE = {"pelvis": None, "belly": "pelvis", "chest": "belly", "neck": "chest", "head": "neck", "collar": "chest", "upperarm": "collar", "forearm": "upperarm", "hand": "forearm", "thigh": "pelvis", "calf": "thigh", "foot": "calf"}
BONES = {k: tuple(np.array(p, float) for p in v) for k, v in MIDDLE.items()} | {f"{k}_{s}": tuple(np.array(p, float) * (x, 1, 1) for p in v) for s, x in (("l", 1), ("r", -1)) for k, v in SIDE.items()}

#: How each bone turns: for the trunk degrees about x, y and z on top of the bone above it, for a limb the way it points in the end, and for all of
#: them how far it turns about itself. A leg is given by its foot: where the ankle is, where the knee points, how far the foot is turned and how far its
#: toes point down and how far they are bent up. `fists`: how far each hand is closed, left and right. `at`: how the hips are moved.
POSES = {
    "stands": {"at": (-4.5, 0, -2.6), "pelvis": (2, -5, -6), "belly": (-3, 4, 2), "chest": (4, 5, 4), "neck": (4, 0, 4), "head": (6, -2, 6),
               "upperarm_l": (0.36, 0.10, -1), "forearm_l": (0.20, -0.42, -1), "hand_l": (0.10, -0.40, -1), "upperarm_r": (-0.38, 0.12, -1), "forearm_r": (-0.22, -0.34, -1), "hand_r": (-0.10, -0.34, -1),
               "leg_l": ((18, -11, 10), (0.45, -1, 0), 24, 0, 4), "leg_r": ((-10, 4, 10), (-0.2, -1, 0), -14, 0, 4), "fists": (0.35, 0.40)},
    # RUNS toward -Y: the left leg is in front, the right one pushes off.
    "runs": {"at": (0, 0, -10), "pelvis": (16, 0, 10), "belly": (6, 0, -6), "chest": (8, 0, -14), "neck": (-10, 0, 4), "head": (-14, 0, 6),
             "upperarm_l": (0.42, 0.95, -0.62), "forearm_l": (0.05, 0.22, -1), "hand_l": (0.0, 0.0, -1), "upperarm_r": (-0.42, -0.55, -0.80), "forearm_r": (0.42, -1.0, 0.34), "hand_r": (0.42, -0.9, 0.50),
             "leg_l": ((9, -37, 13), (0.1, -1, 0.2), 2, -14, 8), "leg_r": ((-7, 50, 36), (-0.1, -1, -0.5), -4, 62, 38), "fists": (0.95, 0.95)},
    # STRIKES down from above the right shoulder, the weight on the left foot in front.
    "strikes": {"at": (0, -4, -15), "pelvis": (8, 0, 14), "belly": (4, 6, -10), "chest": (0, 6, -22), "neck": (4, 0, 10), "head": (4, 0, 18),
                "upperarm_l": (0.78, 0.30, -0.66), "forearm_l": (0.62, -0.62, -0.50), "hand_l": (0.55, -0.70, -0.40), "collar_r": (-1, 0.12, 0.25), "upperarm_r": (-0.86, -0.12, 0.36), "forearm_r": (0.10, 0.22, 1), "hand_r": (0.10, 0.30, 1), "round_the_forearm": {"hand_r": 32},
                "leg_l": ((20, -36, 10), (0.25, -1, 0), 10, 0, 4), "leg_r": ((-20, 31, 12), (-0.75, -1, 0), -48, 9, 12), "fists": (0.45, 1.0)},
    # THE NEXT ONES carry no sword; what they hold is put into their hands by the picture. The arms thrown wide, the head back.
    "wide": {"armed": False, "at": (0, 0, -5), "pelvis": (-4, 0, 0), "belly": (-9, 0, 0), "chest": (-12, 0, 0), "neck": (-12, 0, 0), "head": (-20, 0, 0),
             "upperarm_l": (1, 0.12, -0.02), "forearm_l": (0.9, -0.15, 0.55), "hand_l": (0.75, -0.1, 0.75), "upperarm_r": (-1, 0.12, 0.06), "forearm_r": (-0.9, -0.15, 0.48), "hand_r": (-0.8, -0.1, 0.7),
             "leg_l": ((23, -8, 10), (0.4, -1, 0), 20, 0, 4), "leg_r": ((-22, 10, 10), (-0.4, -1, 0), -24, 0, 4), "fists": (0.15, 0.15)},
    # RUNS BENT LOW, the left shoulder first.
    "low": {"armed": False, "at": (0, 0, -24), "pelvis": (34, 0, -8), "belly": (14, 0, -8), "chest": (12, 0, -20), "neck": (-18, 0, 12), "head": (-26, 0, 14),
            "upperarm_l": (0.30, -0.62, -0.62), "forearm_l": (-0.80, -0.50, 0.10), "hand_l": (-0.9, -0.3, 0.2), "upperarm_r": (-0.40, 0.92, -0.30), "forearm_r": (-0.10, 0.55, -0.80), "hand_r": (0.0, 0.4, -0.9),
            "leg_l": ((9, -34, 13), (0.15, -1, 0.2), 4, -10, 8), "leg_r": ((-9, 58, 30), (-0.1, -1, -0.5), -6, 58, 36), "fists": (0.95, 0.95)},
    # COMES DOWN out of the air with both fists over the head.
    "overhead": {"armed": False, "at": (0, 0, 0), "pelvis": (4, 0, 0), "belly": (-10, 0, 0), "chest": (-14, 0, 0), "neck": (10, 0, 0), "head": (14, 0, 0),
                 "collar_l": (1, 0.10, 0.45), "collar_r": (-1, 0.10, 0.45), "upperarm_l": (0.50, -0.22, 0.84), "forearm_l": (-0.42, 0.45, 0.80), "hand_l": (-0.3, 0.5, 0.8), "upperarm_r": (-0.50, -0.22, 0.84), "forearm_r": (0.34, 0.50, 0.80), "hand_r": (0.25, 0.55, 0.8),
                 "leg_l": ((15, -8, 44), (0.35, -1, 0.3), 10, 38, 0), "leg_r": ((-14, 40, 30), (-0.35, -1, -0.2), -8, 52, 0), "fists": (1.0, 1.0)},
    # TURNS with both hands far out to its right.
    "turns": {"armed": False, "at": (0, 0, -12), "pelvis": (6, 0, -14), "belly": (4, 0, -12), "chest": (4, 0, -18), "neck": (0, 0, -6), "head": (2, 0, -10),
              "upperarm_l": (-0.42, -0.82, -0.40), "forearm_l": (-0.92, -0.36, -0.10), "hand_l": (-0.95, -0.28, 0.0), "upperarm_r": (-0.88, -0.26, -0.40), "forearm_r": (-0.94, -0.32, 0.05), "hand_r": (-0.95, -0.25, 0.1),
              "leg_l": ((22, -22, 10), (0.4, -1, 0), 14, 0, 4), "leg_r": ((-24, 20, 10), (-0.8, -0.8, 0), -58, 0, 4), "fists": (1.0, 1.0)},
    # BOTH FISTS before the chest, the right one low and the left one high, as one holds a long shaft aslant.
    "across": {"armed": False, "at": (0, 0, -5), "pelvis": (0, 0, 0), "belly": (-3, 0, 0), "chest": (-5, 0, 0), "neck": (-4, 0, 0), "head": (-8, 0, 0),
               "upperarm_l": (0.62, -0.42, -0.52), "forearm_l": (-0.30, -0.62, 0.72), "hand_l": (-0.35, -0.55, 0.75), "upperarm_r": (-0.55, -0.12, -0.82), "forearm_r": (0.28, -0.95, 0.16), "hand_r": (0.35, -0.92, 0.15),
               "leg_l": ((20, -8, 10), (0.4, -1, 0), 20, 0, 4), "leg_r": ((-20, 8, 10), (-0.4, -1, 0), -20, 0, 4), "fists": (1.0, 1.0)},
    # THE RIGHT FIST raised upright beside the head, the left one low.
    "raises": {"armed": False, "at": (0, 0, -6), "pelvis": (0, 0, 8), "belly": (-2, 0, 4), "chest": (-4, 0, 8), "neck": (4, 0, -6), "head": (6, 0, -10),
               "upperarm_l": (0.45, 0.10, -0.90), "forearm_l": (0.10, -0.80, -0.55), "hand_l": (0.0, -0.8, -0.5), "upperarm_r": (-0.72, -0.55, -0.42), "forearm_r": (0.02, -0.28, 1), "hand_r": (0.05, -0.20, 1),
               "leg_l": ((20, -14, 10), (0.4, -1, 0), 18, 0, 4), "leg_r": ((-20, 12, 10), (-0.4, -1, 0), -24, 0, 4), "fists": (0.95, 1.0)},
    # ROARS: the feet far apart and the knees bent, the arms low and wide, the hands open, the head back.
    "roars": {"armed": False, "at": (0, 0, -14), "pelvis": (6, 0, 8), "belly": (-8, 0, 4), "chest": (-14, 0, 4), "neck": (-14, 0, -4), "head": (-20, 0, -8),
              "upperarm_l": (0.80, 0.10, -0.62), "forearm_l": (0.80, -0.62, 0.22), "hand_l": (0.62, -0.50, 0.60), "upperarm_r": (-0.72, 0.22, -0.70), "forearm_r": (-0.84, -0.50, 0.02), "hand_r": (-0.72, -0.50, 0.45),
              "leg_l": ((34, -22, 10), (0.6, -1, 0), 30, 0, 4), "leg_r": ((-33, 14, 10), (-0.7, -1, 0), -38, 0, 4), "fists": (0.20, 0.20)},
    # THE ARMS CROSSED over the chest, pulled tight, the head bent.
    "crossed": {"armed": False, "at": (0, 0, -4), "pelvis": (2, 0, 0), "belly": (6, 0, 0), "chest": (8, 0, 0), "neck": (10, 0, 0), "head": (12, 0, 0),
                "upperarm_l": (0.28, -0.62, -0.74), "forearm_l": (-0.78, -0.12, 0.62), "hand_l": (-0.75, 0.05, 0.66), "upperarm_r": (-0.28, -0.34, -0.90), "forearm_r": (0.80, -0.16, 0.58), "hand_r": (0.76, 0.05, 0.64),
                "leg_l": ((15, -6, 10), (0.3, -1, 0), 16, 0, 4), "leg_r": ((-15, 5, 10), (-0.3, -1, 0), -16, 0, 4), "fists": (0.85, 0.85)},
    # A WIDE HOOK with the right fist, the left hand open and far behind.
    "hooks": {"armed": False, "at": (0, -6, -14), "pelvis": (10, 0, 16), "belly": (6, 0, 12), "chest": (4, 0, 22), "neck": (0, 0, -14), "head": (0, 0, -20),
              "upperarm_l": (0.70, 0.62, -0.35), "forearm_l": (0.60, 0.20, -0.70), "hand_l": (0.5, 0.0, -0.8), "upperarm_r": (-0.55, -0.80, -0.12), "forearm_r": (0.50, -0.85, 0.12), "hand_r": (0.62, -0.78, 0.05),
              "leg_l": ((20, -20, 10), (0.3, -1, 0), 10, 0, 4), "leg_r": ((-18, 30, 13), (-0.4, -1, 0), -30, 14, 16), "fists": (0.10, 1.0)},
}


# the body -----------------------------------------------------------------------------------------------------------------------------------


def take_body(source, folder):
    with bpy.data.libraries.load(str(source), link=False) as (have, want):
        want.objects = [k for k in have.objects if k.startswith("GEO-body_male_realistic")]
    for thing in want.objects:
        bpy.context.scene.collection.objects.link(thing)
        for change in thing.modifiers:
            if change.type == "MULTIRES":
                change.levels = 1
    bpy.context.view_layer.update()
    skin = next(k for k in want.objects if ".eye" not in k.name)
    rough = np.empty(len(skin.data.vertices) * 3)
    skin.data.vertices.foreach_get("co", rough)
    world = np.array(skin.matrix_world)
    rough = rough.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]
    rough_faces = np.array([k.vertices[:] for k in skin.data.polygons if len(k.vertices) == 4])  # all but twenty small ones at the throat
    seen, corners, faces, eyes, n = bpy.context.evaluated_depsgraph_get(), [], [], [], 0
    for thing in sorted(want.objects, key=lambda k: len(k.name)):
        mesh = thing.evaluated_get(seen).to_mesh()
        p = np.empty(len(mesh.vertices) * 3)
        mesh.vertices.foreach_get("co", p)
        world = np.array(thing.matrix_world)
        corners.append(p.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3])
        faces.append(np.array([k.vertices[:] for k in mesh.polygons]) + n)
        eyes.append(np.full(len(corners[-1]), ".eye" in thing.name))
        n += len(corners[-1])
    skin = corners[0]
    low, high = skin.min(0), skin.max(0)
    corners, rough = ((k - ((low[0] + high[0]) / 2, 0, low[2])) * 180 / (high[2] - low[2]) for k in (np.concatenate(corners), rough))
    np.savez(folder / "body.npz", corners=corners, faces=np.concatenate(faces), eyes=np.concatenate(eyes), rough=rough, rough_faces=rough_faces)
    print("BODY", len(corners), "and", len(rough), "corners", flush=True)


def edges_of(faces):
    e = np.sort(np.concatenate([np.stack((faces[:, k], faces[:, (k + 1) % 4]), 1) for k in range(4)]), 1)
    return np.unique(e, axis=0)


def walked(count, edges, corners, starts):
    """How far each corner is from the nearest of `starts`, along the edges."""
    next_to = [[] for _ in range(count)]
    for a, b in edges:
        d = float(np.linalg.norm(corners[a] - corners[b]))
        next_to[a].append((b, d))
        next_to[b].append((a, d))
    far = np.full(count, np.inf)
    heap = [(0.0, int(k)) for k in starts]
    far[list(starts)] = 0
    while heap:
        d, k = heapq.heappop(heap)
        if d > far[k]:
            continue
        for j, more in next_to[k]:
            if d + more < far[j]:
                far[j] = d + more
                heapq.heappush(heap, (d + more, j))
    return far


def about(axis, angle):
    axis = np.asarray(axis, float) / np.linalg.norm(axis)
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + np.sin(angle) * k + (1 - np.cos(angle)) * k @ k


def closed_hands(corners, faces, fists):
    """The fingers bent at their three joints, each hand as far as `fists` says: 1 is a fist round a grip."""
    out = corners.copy()
    for side, x, shut in (("l", 1, fists[0]), ("r", -1, fists[1])):
        wrist, end = BONES[f"hand_{side}"]
        mine = np.flatnonzero((corners[:, 0] * x > 35.5) & (corners[:, 2] < 98))
        where = np.full(len(corners), -1)
        where[mine] = np.arange(len(mine))
        inside = faces[(where[faces] >= 0).all(1)]
        p, edges = corners[mine], edges_of(where[inside])
        far = walked(len(mine), edges, p, np.flatnonzero(p[:, 2] > 96.5))
        top = np.ones(len(mine), bool)
        for a, b in (edges.T, edges.T[::-1]):
            np.logical_and.at(top, a, far[a] >= far[b])
        tips, ways_ = [], []
        for k in sorted(np.flatnonzero(top & np.isfinite(far)), key=lambda k: -far[k]):
            # FIVE TIPS: along the skin the way from one to the next is longer than a finger is thick.
            # Between the thumb and the four others the edge of the palm is a peak too, but only the thumb's tip lies this far in and in front.
            finger = far[k] > 19 or (p[k, 0] * x < 41 and p[k, 1] < -17)
            if finger and len(tips) < 5 and all(w[k] > 6.5 for w in ways_):
                tips.append(k)
                ways_.append(walked(len(mine), edges, p, [k]))
        if len(tips) != 5:
            raise RuntimeError(f"found {len(tips)} fingers")
        back = np.array((0.90 * x, -0.12, 0.42))  # away from the back of the hand
        thumb = min(tips, key=lambda k: far[k])
        from_tip = np.stack(ways_)
        owner = from_tip.argmin(0)
        moved = p.copy()
        for k, tip in enumerate(tips):
            is_thumb = tip == thumb
            stops = (2.4, 5.2) if is_thumb else (2.1, 4.3, 7.6)
            bends = np.radians((30, 34) if is_thumb else (62, 88, 74)) * shut
            line = [p[(owner == k) & (np.abs(from_tip[k] - s) < 0.8)].mean(0) for s in stops]
            way = p[tip] - line[-1]
            hinge = np.cross(way, back) if not is_thumb else np.cross(way, np.array((-0.55 * x, 0.35, -0.75)))
            hinge /= np.linalg.norm(hinge)
            if not is_thumb and (about(hinge, 0.3) @ way) @ back > way @ back:
                hinge = -hinge
            if is_thumb and (about(hinge, 0.3) @ way) @ (-back) < way @ (-back):
                hinge = -hinge
            q = p.copy()
            for joint, bend, s in zip(line, bends, stops, strict=True):
                # FROM THE TIP ON INWARD: each joint turns all that lies beyond it, smoothly over one centimetre.
                share = np.clip((s + 0.55 - from_tip[k]) / 1.1, 0, 1) * (owner == k)
                turned = (q - joint) @ about(hinge, bend).T + joint
                q = q + (turned - q) * share[:, None]
            moved = np.where((owner == k)[:, None], q, moved)
        if not np.isfinite(moved).all():
            raise RuntimeError("a finger lost its joints")
        out[mine] = moved
    return out


def bones_of(size=0.01):
    data = bpy.data.armatures.new("bones")
    bones = bpy.data.objects.new("bones", data)
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (a, b) in BONES.items():
        bone = data.edit_bones.new(name)
        bone.head, bone.tail = a * size, b * size
        kind, _, side = name.partition("_")
        above = ABOVE[kind]
        if above:
            bone.parent = data.edit_bones[above if above in BONES else f"{above}_{side}"]
    bpy.ops.object.mode_set(mode="OBJECT")
    return bones


def turned_to(pose):
    """For each bone its turn and the place of its beginning, in the pose."""
    out = {}
    for name, (a, b) in BONES.items():
        kind, _, side = name.partition("_")
        above = ABOVE[kind]
        above = above if above is None or above in BONES else f"{above}_{side}"
        turn, at = out[above] if above else (np.eye(3), BONES["pelvis"][0] + np.array(pose["at"], float))
        here = at + turn @ (a - BONES[above][0]) if above else at
        want, leg = pose.get(name), pose.get(f"leg_{side}")
        if leg and kind == "thigh":
            # THE KNEE lies where thigh and calf both reach, on the side it points to.
            (upper, lower), gap = (np.linalg.norm(np.subtract(*BONES[f"{k}_{side}"])) for k in ("thigh", "calf")), np.array(leg[0], float) - here
            far = min(np.linalg.norm(gap), (upper + lower) * 0.9995)
            gap = gap / np.linalg.norm(gap)
            along = (far**2 + upper**2 - lower**2) / (2 * far)
            out_ = np.array(leg[1], float) - gap * (np.array(leg[1], float) @ gap)
            knee = here + gap * along + out_ / np.linalg.norm(out_) * np.sqrt(max(upper**2 - along**2, 0))
            want = knee - here
        elif leg and kind == "calf":
            want = np.array(leg[0], float) - here
        if leg and kind == "foot":
            mine = _rotation((0, 0, leg[2])) @ _rotation((leg[3], 0, 0))
        elif want is None:
            mine = turn
        elif name in MIDDLE:
            mine = turn @ _rotation(want)
        else:
            old, new = turn @ (b - a), np.array(want, float)
            old, new = old / np.linalg.norm(old), new / np.linalg.norm(new)
            hinge = np.cross(old, new)
            mine = (about(hinge, np.arctan2(np.linalg.norm(hinge), old @ new)) if np.linalg.norm(hinge) > 1e-6 else np.eye(3)) @ turn
        if name in pose.get("round_the_forearm", ()):
            a, b = BONES[above]
            mine = about(turn @ (b - a), np.radians(pose["round_the_forearm"][name])) @ mine
        out[name] = (mine, here)
    return out


# cloth --------------------------------------------------------------------------------------------------------------------------------------


def skins_shares(places, tree, shares):
    sums = np.zeros((len(places), shares.shape[1]))
    for k, p in enumerate(places):
        for _, j, d in tree.find_n(Vector(p), 6):
            sums[k] += shares[j] / (d + 0.4)
    return sums / sums.sum(1, keepdims=True)


def out_of_the_arm(p, faces, first, shares, names, turns, body):
    """Where a sleeve sank into the arm or slid off it to one side while it was raised, it lies again as the arm carries it, and no part of it is
    under the skin."""
    led = sum(shares[:, j, None] * ((first - BONES[k][0]) @ turns[k][0].T + turns[k][1]) for j, k in enumerate(names))
    arm = sum(shares[:, j] for j, k in enumerate(names) if k.startswith(("upperarm", "forearm"))) > 0.5
    tree = BVHTree.FromPolygons(body[0].tolist(), body[1].tolist())

    def above(places):
        hits = [tree.find_nearest(Vector(k)) for k in places]
        at, away = np.array([k[0] for k in hits]), np.array([k[1] for k in hits])
        return at, away, ((places - at) * away).sum(1)
    _, _, high = above(p)
    if np.median(high) < 0:
        raise RuntimeError("the skin's faces look inward")
    # WHICH SIDE OF THE BONE a corner lies on must be the side it was sewn for.
    axis = np.full((len(p), 3), np.inf)
    for k in names:
        if k.startswith(("upperarm", "forearm")):
            a, b = BONES[k]
            start, way = turns[k][1], turns[k][0] @ (b - a)
            on = start + np.clip((led - start) @ way / (way @ way), 0, 1)[:, None] * way
            nearer = np.linalg.norm(on - led, axis=1) < np.linalg.norm(axis - led, axis=1)
            axis[nearer] = on[nearer]
    one, two = p - axis, led - axis
    aside = (one * two).sum(1) < 0.35 * np.linalg.norm(one, axis=1) * np.linalg.norm(two, axis=1)
    print("SLEEVES", int((arm & aside).sum()), "corners lay on the wrong side; farthest from the arm's own", round(float(np.linalg.norm(p - led, axis=1)[arm].max()), 1), flush=True)
    sunk = arm & ((high < 0.2) | aside)
    edges = edges_of(faces)
    much = np.where(sunk, 1.0, 0.0)[:, None]
    for _ in range(4):
        much = np.maximum(much, smoothed(much, edges, 1))
    much = np.clip(much * 1.6, 0, 1) * arm[:, None]
    new = p + much * (led - p)
    at, away, high = above(new)
    low = arm & (high < 0.45)
    new[low] = at[low] + away[low] * 0.45
    print("SLEEVES", int(sunk.sum()), "corners of", int(arm.sum()), "lay under the skin", flush=True)
    return new


def like_the_skin(thing, places, tree, shares, names):
    """The garment goes with the nearest places of the skin until the simulation takes over."""
    groups = [thing.vertex_groups.new(name=k) for k in names]
    sums = skins_shares(places, tree, shares)
    for j, group in enumerate(groups):
        for k in np.flatnonzero(sums[:, j] > 0.01):
            group.add([int(k)], float(sums[k, j]), "REPLACE")


def cloth_thing(name, corners, faces, held, bones, skin, *, larger=0.0, mass=0.5, bend=1.5, stiff=25, off=0.35, self_=True, quality=6):
    thing = kit.new_mesh(name, corners / 100, faces)
    like_the_skin(thing, corners, *skin)
    pin = thing.vertex_groups.new(name="held")
    for k in np.flatnonzero(held > 0):
        pin.add([int(k)], float(held[k]), "REPLACE")
    thing.modifiers.new("bones", "ARMATURE").object = bones
    cloth = thing.modifiers.new("cloth", "CLOTH")
    s, c = cloth.settings, cloth.collision_settings
    s.quality, s.mass, s.air_damping = quality, mass, 1.5
    s.tension_stiffness = s.compression_stiffness = stiff
    s.shear_stiffness, s.bending_stiffness = stiff / 3, bend
    s.tension_damping = s.compression_damping = s.shear_damping = 12
    s.bending_damping = 1.2
    s.vertex_group_mass, s.pin_stiffness = "held", 1.0
    s.shrink_min = s.shrink_max = -larger
    c.collision_quality, c.distance_min, c.use_self_collision, c.self_distance_min = 2, off / 100, self_, 0.004
    c.friction = 8
    return thing


def smoothed(corners, edges, times, kept=None, share=0.6):
    count = np.maximum(np.bincount(edges.ravel(), minlength=len(corners)), 1)[:, None]
    p = corners.copy()
    for _ in range(times):
        total = np.zeros_like(p)
        np.add.at(total, edges[:, 0], p[edges[:, 1]])
        np.add.at(total, edges[:, 1], p[edges[:, 0]])
        q = p + share * (total / count - p)
        p = q if kept is None else np.where(kept[:, None], p, q)
    return p


def away_from(corners, faces):
    a, b, c, d = (corners[faces[:, k]] for k in range(4))
    n = np.cross(c - a, d - b)
    out = np.zeros_like(corners)
    for k in range(4):
        np.add.at(out, faces[:, k], n)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def part_of(corners, faces, keep):
    """The faces whose corners are all in `keep`, with corners of their own."""
    faces = faces[keep[faces].all(1)]
    used = np.unique(faces)
    new = np.full(len(corners), -1)
    new[used] = np.arange(len(used))
    return used, new[faces]


def rim_of(faces):
    e = np.concatenate([np.stack((faces[:, k], faces[:, (k + 1) % 4]), 1) for k in range(4)])
    key, inverse, many = np.unique(np.sort(e, 1), axis=0, return_inverse=True, return_counts=True)
    e = e[many[inverse.ravel()] == 1]
    after = dict(e.tolist())
    loops = []
    while after:
        start = k = next(iter(after))
        loop = []
        while k in after:
            loop.append(k)
            k = after.pop(k)
        loops.append((loop, k == start))
    return loops


def grid_faces(rows, columns):
    a = (np.arange(rows - 1)[:, None] * columns + np.arange(columns - 1)[None]).ravel()
    return np.stack((a, a + 1, a + columns + 1, a + columns), 1)


def garments(corners, faces, trunk):
    """What is sewn, on the body as it was made: name, corners, faces, what is held, and how the cloth behaves."""
    x, y, z = corners.T
    out = {}
    # THE COAT'S UPPER PART and sleeves: the form of the body without its muscles, wide enough to fold.
    arm = np.abs(x) > 24
    keep = trunk & (z > 92) & (z < 152.5) & ~((np.abs(x) > 39.2) | (arm & (z < 97))) & (np.hypot(x, y - 0) > 0)
    keep &= ~((np.hypot(x, y + 1) < 8.6) & (z > 148))
    used, f = part_of(corners, faces, keep)
    p = corners[used]
    e = edges_of(f)
    first = p + away_from(p, f) * 1.0
    # THE LOWER EDGE and the ends of the sleeves stay where they are while the rest is smoothed, and all of them are held: belt and steel go over them.
    lower, ends = np.zeros(len(p), bool), np.zeros(len(p), bool)
    for loop, _ in rim_of(f):
        if p[loop][:, 2].max() < 97 and np.abs(p[loop][:, 0]).max() < 24:
            lower[loop] = True
        elif np.abs(p[loop][:, 0].mean()) > 30:
            ends[loop] = True
    p = smoothed(first, e, 26, lower | ends, 0.55)
    n = away_from(p, f)
    p = p + n * np.maximum(1.2 - ((p - corners[used]) * n).sum(1), 0.0)[:, None] + n * 0.35
    waist = lower | ((p[:, 2] < 102) & (np.abs(p[:, 0]) < 24))
    wrist = ends | ((np.abs(p[:, 0]) > 37.3) & (p[:, 2] < 101))
    if not (ends[p[:, 0] > 0].any() and ends[p[:, 0] < 0].any() and lower.any()):
        raise RuntimeError("the coat is not held at both wrists and the waist")
    collar = np.zeros(len(p), bool)
    for loop, _ in rim_of(f):
        if p[loop][:, 2].mean() > 140:
            collar[loop] = True
    out["coat"] = (p, f, np.maximum(waist * 1.0, np.maximum(wrist * 1.0, collar * 1.0)), {"larger": 0.095, "bend": 0.35, "stiff": 30, "off": 0.45, "self_": False, "mass": 0.5})
    # THE COAT'S SKIRT from the belt to the knee, open in front; the left side lies over the right.
    rows, columns = 54, 170
    turn = np.linspace(-np.pi * 1.045, np.pi * 1.045, columns)  # 0 is the back
    trunk_there = corners[trunk & (z > 100) & (z < 106) & (np.abs(x) < 25)]
    around = np.arctan2(trunk_there[:, 0], trunk_there[:, 1] + 2)
    wide = np.array([np.hypot(trunk_there[near, 0], trunk_there[near, 1] + 2).max() if (near := np.abs(np.angle(np.exp(1j * (around - t)))) < 0.16).any() else 15 for t in turn])
    wide = np.convolve(np.pad(wide, 6, mode="edge"), np.ones(13) / 13, "valid") + 2.0 + np.linspace(0.0, 1.1, columns)
    v = np.linspace(0, 1, rows)[:, None]
    r = wide[None] + 13.5 * v**0.9 * (1 + 0.25 * np.abs(np.cos(turn))[None])
    skirt = np.stack((np.sin(turn)[None] * r, np.cos(turn)[None] * r - 2, 104.5 - 54 * v + 0 * r), -1).reshape(-1, 3)
    held = np.repeat(np.linspace(0, 1, rows) < 0.06, columns) * 1.0
    out["skirt"] = (skirt, grid_faces(rows, columns), held, {"bend": 3.0, "stiff": 35, "off": 0.6, "mass": 0.6})
    # THE CAPE: a ring round the neck that falls to the middle of the upper arm, open in front.
    rows, columns = 46, 190
    turn = np.linspace(-np.pi * 1.0, np.pi * 1.0, columns)
    v = np.linspace(0, 1, rows)[:, None]
    long = 37 + 5 * np.cos(turn) - 5 * np.exp(-(((np.abs(turn) - np.pi) / 0.5) ** 2))
    r = 10.6 + v * long[None]
    high = 152.0 - 3.6 * (1 - np.cos(turn))[None] / 2 - 9 * v**1.5
    cape = np.stack((np.sin(turn)[None] * r, np.cos(turn)[None] * r - 1.2, high + 0 * r), -1)
    cape[..., 2] += np.linspace(0, 0.8, columns)[None]
    held = np.repeat(np.linspace(0, 1, rows) < 0.035, columns) * 1.0
    out["cape"] = (cape.reshape(-1, 3), grid_faces(rows, columns), held, {"bend": 1.6, "stiff": 22, "off": 0.6, "mass": 0.45})
    # THE HOOD: arches over the head, from the edge before the brow to the neck behind.
    rows, columns = 56, 90
    lean = np.linspace(46, 182, rows)
    tall = np.interp(lean, (46, 72, 94, 118, 140, 160, 182), (35.5, 37.5, 37.5, 34.0, 27.5, 19.0, 13.2))
    broad = np.interp(lean, (46, 94, 130, 182), (11.6, 14.2, 14.8, 13.0))
    turn = np.linspace(-0.12, np.pi + 0.12, columns)
    arch, over = np.cos(turn), np.sin(turn)
    a = np.radians(lean)[:, None]
    ahead, up = -np.cos(a) * tall[:, None] * np.sign(over) * np.abs(over) ** 0.86, np.sin(a) * tall[:, None] * np.sign(over) * np.abs(over) ** 0.86
    hood = np.stack((broad[:, None] * np.sign(arch) * np.abs(arch) ** 0.72, -1.5 + ahead, 149 + up), -1)
    # IT IS SEWN to the neck of the cape: narrow below, wide round the head.
    hood[..., 0] *= np.interp(hood[..., 2], (147, 150, 160), (0.80, 0.82, 1.0))
    hood[..., 2] = np.maximum(hood[..., 2], 148.2)
    held = np.zeros((rows, columns))
    held[:, :3] = held[:, -3:] = 1
    held[-3:] = 1
    # IT SITS ON THE HEAD: the edge over the brow stays where it is, the crown nearly so.
    crown = np.exp(-(((np.arange(columns) - (columns - 1) / 2) / 22) ** 2))
    held[:-3] = np.maximum(held[:-3], (np.interp(np.arange(rows - 3), (0, 4, 14, 30, 40), (0.75, 0.5, 0.30, 0.22, 0.05))[:, None] * crown[None]))
    out["hood"] = (hood.reshape(-1, 3), grid_faces(rows, columns), held.ravel(), {"bend": 2.6, "stiff": 25, "off": 0.55, "mass": 0.35})
    return out


def shares_of(corners, folder, names):
    """The share of each bone in each corner: Blender heats the skin of the body as it was made from its bones. Once for all poses."""
    known = folder / "shares.npz"
    if known.exists():
        return np.load(known)["shares"]
    with np.load(folder / "body.npz") as given:
        rough, faces = given["rough"], given["rough_faces"]
        straight = given["corners"][: len(corners)]
    body, bones = kit.new_mesh("heated", rough, faces), bones_of(1.0)
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    bones.select_set(True)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")
    mine = np.zeros((len(rough), len(names)))
    at = {g.index: names.index(g.name) for g in body.vertex_groups}
    for v in body.data.vertices:
        for g in v.groups:
            mine[v.index, at[g.group]] = g.weight
    lost = mine.sum(1) < 1e-4
    print("SHARES corners without a bone:", int(lost.sum()), "of", len(rough), flush=True)
    if lost.mean() > 0.02:
        raise RuntimeError("Blender did not find the shares of the bones")
    tree = KDTree(len(rough))
    for k in np.flatnonzero(~lost):
        tree.insert(rough[k], int(k))
    tree.balance()
    shares = np.zeros((len(corners), len(names)))
    for k, p in enumerate(straight):
        for _, j, d in tree.find_n(Vector(p), 4):
            shares[k] += mine[j] / (d + 0.05) ** 2
    shares /= shares.sum(1, keepdims=True)
    np.savez_compressed(known, shares=shares.astype(np.float32))
    for thing in (body, bones):
        bpy.data.objects.remove(thing)
    return shares


def solved(corners, faces, eyes, rough, rough_faces, pose, folder):
    """The body in the pose and every garment as it came to rest on it, in centimetres; and the turns of the bones."""
    scene = bpy.context.scene
    scene.gravity = (0, 0, -9.81)
    begin, moves, ends = 1, 34, 68
    scene.frame_start, scene.frame_end = begin, ends
    skin_ = ~eyes
    body = kit.new_mesh("body", corners[: skin_.sum()] / 100, faces[skin_[faces].all(1)])
    bones = bones_of()
    names = list(BONES)
    shares = shares_of(corners[: skin_.sum()], folder, names)
    for j, name in enumerate(names):
        group = body.vertex_groups.new(name=name)
        for k in np.flatnonzero(shares[:, j] > 0.004):
            group.add([int(k)], float(shares[k, j]), "REPLACE")
    body.modifiers.new("bones", "ARMATURE").object = bones
    turns = turned_to(pose)
    for bone in bones.pose.bones:
        bone.rotation_mode = "QUATERNION"
    for frame, share in ((begin, 0.0), (begin + 2, 0.0), (begin + moves, 1.0)):
        for name, (a, _) in BONES.items():
            bone = bones.pose.bones[name]
            turn, here = turns[name]
            rest = bone.bone.matrix_local
            whole = Matrix(turn.tolist()).to_4x4()
            goal = Matrix.Translation(Vector(here / 100)) @ whole @ Matrix.Translation(Vector(-a / 100)) @ rest
            bone.matrix = goal if share else rest
            bpy.context.view_layer.update()
            bone.keyframe_insert("rotation_quaternion", frame=frame)
            bone.keyframe_insert("location", frame=frame)
    first = corners[: skin_.sum()]
    tree = KDTree(len(first))
    for k, p in enumerate(first):
        tree.insert(p, k)
    tree.balance()
    skin = (tree, shares, names)
    # WHAT THE CLOTH LIES ON is the same body with a quarter of the corners.
    under = kit.new_mesh("under", rough / 100, rough_faces)
    like_the_skin(under, rough, *skin)
    under.modifiers.new("bones", "ARMATURE").object = bones
    under.modifiers.new("hit", "COLLISION")
    under.collision.thickness_outer, under.collision.cloth_friction = 0.004, 10
    made = {}
    sewn = garments(rough, rough_faces, np.ones(len(rough), bool))
    # EACH GARMENT KNOWS only what lies under it; asking all of them about each other goes round in circles.
    below = {"coat": (), "skirt": ("coat",), "cape": ("coat",), "hood": ("coat", "cape")}
    for name in ("coat", "skirt", "cape", "hood"):
        p, f, held, how = sewn[name]
        made[name] = (cloth_thing(name, p, f, held, bones, skin, **how), f)
        group = bpy.data.collections.new("under " + name)
        for thing in (under, *(made[k][0] for k in below[name])):
            group.objects.link(thing)
        made[name][0].modifiers["cloth"].collision_settings.collection = group
        # WHAT LIES FURTHER OUT lies on it: the coat carries the skirt and the cape, the cape the hood.
        if name in ("coat", "cape"):
            made[name][0].modifiers.new("hit", "COLLISION")
            made[name][0].collision.thickness_outer, made[name][0].collision.cloth_friction = 0.003, 8
    for thing, _ in made.values():
        thing.modifiers["cloth"].point_cache.frame_start, thing.modifiers["cloth"].point_cache.frame_end = begin, ends
    begun = time.time()
    for frame in range(begin, ends + 1):
        scene.frame_set(frame)
        if frame % 10 == 0:
            print("FRAME", frame, round(time.time() - begun), "s", flush=True)
    seen = bpy.context.evaluated_depsgraph_get()

    def now(thing):
        mesh = thing.evaluated_get(seen).data
        p = np.empty(len(mesh.vertices) * 3)
        mesh.vertices.foreach_get("co", p)
        world = np.array(thing.matrix_world)
        return (p.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]) * 100
    out = {"body": (now(body), faces[(faces < len(first)).all(1)])} | {name: (now(thing), f) for name, (thing, f) in made.items()}
    p, f = out["coat"]
    out["coat"] = (out_of_the_arm(p, f, sewn["coat"][0], skins_shares(sewn["coat"][0], tree, shares), names, turns, out["body"]), f)
    drop = out["body"][0][:, 2].min()
    out = {k: (p - (0, 0, drop), f) for k, (p, f) in out.items()}
    turns = {k: (t, at - (0, 0, drop)) for k, (t, at) in turns.items()}
    turn, at = turns["head"]
    out["eyes"] = ((corners[eyes] - BONES["head"][0]) @ turn.T + at, faces[(faces >= len(first)).all(1)] - len(first))
    for name, (p, _) in out.items():
        print("CLOTH", name, "low", p.min(0).round(1), "high", p.max(0).round(1), flush=True)
    return out, turns


# steel, leather and what hangs -------------------------------------------------------------------------------------------------------------


class Surface:
    """All that is worn so far, to lay straps on and to keep things off it."""

    def __init__(self, parts):
        corners, faces, n = [], [], 0
        for p, f in parts:
            corners.append(p)
            faces += (np.asarray(f) + n).tolist()
            n += len(p)
        self.tree = BVHTree.FromPolygons(np.concatenate(corners).tolist(), faces)

    def outermost(self, middle, way, far=60.0):
        """How far from `middle` the last surface is in the direction `way`."""
        way = np.asarray(way, float) / np.linalg.norm(way)
        hit = self.tree.ray_cast(Vector(np.asarray(middle) + way * far), Vector(-way), far)
        return far - hit[3] if hit[0] else 0.0

    def distance(self, p):
        return self.tree.find_nearest(Vector(p))[3]


def add(name, corners, faces, material, smooth=True):
    thing = kit.new_mesh(name, corners, faces, smooth)
    thing.data.materials.append(material)
    return thing


def ball(at, r, flat=1.0, way=(0, 0, 1), sides=16):
    """A round head of a rivet or a button, `flat` lower along `way`."""
    t, a = np.meshgrid(np.linspace(0, np.pi, sides // 2 + 1), np.linspace(0, 2 * np.pi, sides, endpoint=False), indexing="ij")
    p = np.stack((np.sin(t) * np.cos(a), np.sin(t) * np.sin(a), np.cos(t) * flat), -1).reshape(-1, 3) * r
    way = np.asarray(way, float) / np.linalg.norm(way)
    side = np.cross(way, (0.31, 0.95, 0.1))
    side /= np.linalg.norm(side)
    k = np.arange(sides // 2 * sides).reshape(-1, sides)
    f = np.stack((k, np.roll(k, -1, 1), np.roll(k, -1, 1) + sides, k + sides), -1).reshape(-1, 4)
    return p @ np.stack((side, np.cross(way, side), way)) + at, f


def plate(name, sheet, steel, *, thick=0.28, rim=0.42, rivets=(), rivet=0.42, rims=(True, True, True, True)):
    """A sheet of steel out of a grid of places (rows, columns, 3): its thickness, a rolled rim on the sides that ask for one, and rivets."""
    rows, columns = sheet.shape[:2]
    f = grid_faces(rows, columns)
    flat = sheet.reshape(-1, 3)
    n = away_from(flat, f)
    edge = np.r_[np.arange(columns), np.arange(1, rows) * columns + columns - 1, (rows - 1) * columns + np.arange(columns - 2, -1, -1), np.arange(rows - 2, 0, -1) * columns]
    m = len(flat)
    after = np.roll(edge, -1)
    corners = np.concatenate((flat, flat - n * thick))
    faces = np.concatenate((f, f[:, ::-1] + m, np.stack((edge, edge + m, after + m, after), 1)))
    add(name, corners, faces, steel)
    sides = (np.arange(columns), np.arange(rows) * columns + columns - 1, (rows - 1) * columns + np.arange(columns), np.arange(rows) * columns)
    for line, wanted in zip(sides, rims, strict=True):
        if wanted:
            points = flat[line] - n[line] * thick / 2
            tube, quads, _ = tube_mesh(points, np.full(len(points), rim), 12)
            add(name + "_rim", tube, quads, steel)
    for row, column in rivets:
        k = int(round(row * (rows - 1))) * columns + int(round(column * (columns - 1)))
        add(name + "_rivet", *ball(flat[k] + n[k] * 0.06, rivet, 0.62, n[k]), steel)


def in_the_middle(surface, turn, at, start, end):
    """The two ends of a limb's own middle line, near `start` and `end` in the body as it was made: a bone does not lie in the middle of the flesh."""
    way = (end - start) / np.linalg.norm(end - start)
    one = np.cross(way, (0.3, 0.8, 0.5))
    one /= np.linalg.norm(one)
    two = np.cross(way, one)
    a = np.linspace(0, 2 * np.pi, 36, endpoint=False)
    ways = np.cos(a)[:, None] * one + np.sin(a)[:, None] * two
    t, off = np.linspace(0, 1, 9), []
    for share in t:
        place = turn @ (start + (end - start) * share) + at
        off.append((ways * np.array([surface.outermost(place, turn @ w, 14.0) for w in ways])[:, None]).mean(0))
    line = np.polynomial.polynomial.polyfit(t, np.array(off), 1)
    return start + line[0], end + line[0] + line[1]


def pressed_under(places, sheet, start, end, middle, open_, turn, at, room):
    """Cloth under a plate of `limb_sheet` lies at least `room` below its outer side; next to the plate it rises again."""
    long = np.linalg.norm(end - start)
    way = (end - start) / long
    front = middle - way * (middle @ way)
    front /= np.linalg.norm(front)
    side = np.cross(way, front)
    local, grid = (places - at) @ turn - start, (sheet - at) @ turn - start
    flat = grid - (grid @ way)[..., None] * way
    r = np.linalg.norm(flat, axis=2)
    t = local @ way / long
    across = local - (local @ way)[:, None] * way
    far = np.linalg.norm(across, axis=1)
    a = np.degrees(np.arctan2(across @ side, across @ front))
    i = np.clip(t, 0, 1) * (r.shape[0] - 1)
    j = (np.clip(a, -open_, open_) + open_) / (2 * open_) * (r.shape[1] - 1)
    low, left = np.minimum(i.astype(int), r.shape[0] - 2), np.minimum(j.astype(int), r.shape[1] - 2)
    u, v = i - low, j - left
    most = (1 - u) * ((1 - v) * r[low, left] + v * r[low, left + 1]) + u * ((1 - v) * r[low + 1, left] + v * r[low + 1, left + 1])
    beside = np.hypot(np.maximum(np.maximum(-t, t - 1), 0) * long, np.maximum(np.abs(a) - open_, 0) / 57.3 * far)
    most = most - room + beside * 0.9
    return places + across @ turn.T * np.minimum(1, most / np.maximum(far, 1e-6) - 1).clip(None, 0)[:, None]


def limb_sheet(surface, turn, at, start, end, middle, open_, off, keel=0.0, rows=26, columns=60, least=0.0, most=20.0, limb=None, over=0.9):
    """Steel round a limb: from `start` to `end` along the bone in the body as it was made, `open_` degrees to each side of the direction `middle`."""
    way = (end - start) / np.linalg.norm(end - start)
    front = middle - way * (middle @ way)
    front /= np.linalg.norm(front)
    side = np.cross(way, front)
    a = np.radians(np.linspace(-open_, open_, columns))
    t = np.linspace(0, 1, rows)
    r, bare = np.empty((rows, columns)), np.zeros((rows, columns))
    for i in range(rows):
        place = turn @ (start + (end - start) * t[i]) + at
        for j in range(columns):
            r[i, j] = max(surface.outermost(place, turn @ (front * np.cos(a[j]) + side * np.sin(a[j])), 14.0), least)
            if limb is not None:  # it is strapped tight: a fold of the sleeve is pressed down and does not lift the steel
                bare[i, j] = limb.outermost(place, turn @ (front * np.cos(a[j]) + side * np.sin(a[j])), 14.0)
                r[i, j] = min(r[i, j], bare[i, j] + over)
    r = np.minimum(r, most)
    # SMITHS DO NOT FOLLOW EVERY FOLD: the smoothest round form that still goes round it.
    for _ in range(14):
        q = np.pad(r, 1, mode="edge")
        r = np.maximum(r * 0.999, 0.2 * (q[1:-1, 1:-1] + q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]))
    r = np.repeat(np.maximum(r.mean(1, keepdims=True), np.quantile(r, 0.85, axis=1, keepdims=True) * 0.97), columns, 1) * 0.65 + r * 0.35
    r = np.minimum(r, np.linspace(most, most * 0.80, rows)[:, None]) if most < 20 else r
    r = np.maximum(r, bare + 0.5) if limb is not None else r
    r = r + off + keel * np.maximum(np.cos(a), 0)[None] ** 14
    local = start + (end - start) * t[:, None, None] + r[..., None] * (front * np.cos(a)[None, :, None] + side * np.sin(a)[None, :, None])
    return local @ turn.T + at


def band(name, surface, middle, axis, start, high, material, *, thick=0.45, off=0.25, open_=None, count=180, smooth=9, side=0.0):
    """A strap laid round what is worn: in the plane through `middle` across `axis`, `high` broad, beginning in the direction `start`.
    It gives the places along its middle line and the ways out there."""
    axis = np.asarray(axis, float) / np.linalg.norm(axis)
    first = np.asarray(start, float) - axis * (np.asarray(start) @ axis)
    first /= np.linalg.norm(first)
    second = np.cross(axis, first)
    a = np.linspace(0, 2 * np.pi, count, endpoint=False) if open_ is None else np.radians(np.linspace(*open_, count))
    ways = np.cos(a)[:, None] * first + np.sin(a)[:, None] * second
    r = np.array([max(surface.outermost(middle + axis * high * s, w) for s in (-0.45, 0, 0.45)) for w in ways])
    # A STRAP IS TIGHT: it goes straight over hollows.
    points = middle + ways * r[:, None]
    for _ in range(60):
        two = (np.roll(points, 1, 0) + np.roll(points, -1, 0)) / 2
        if open_ is not None:
            two[[0, -1]] = points[[0, -1]]
        new = ((two - middle) * ways).sum(1)
        r = np.maximum(r, new)
        points = middle + ways * r[:, None]
    q = np.pad(r, smooth, mode="wrap" if open_ is None else "edge")
    r = np.convolve(q, np.ones(2 * smooth + 1) / (2 * smooth + 1), "valid") + off
    points = middle + ways * r[:, None] + axis * side
    ring = open_ is None
    ahead = (np.roll(points, -1, 0) - np.roll(points, 1, 0)) if ring else np.gradient(points, axis=0)
    out = np.cross(ahead, axis)
    out *= np.sign((out * ways).sum(1))[:, None]
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    half = high / 2
    profile = ((-half, 0), (-half, thick * 0.7), (-half + 0.25, thick), (half - 0.25, thick), (half, thick * 0.7), (half, 0))
    corners = np.stack([points + axis * u + out * v for u, v in profile], 1)
    m = len(profile)
    k = np.arange(count * m).reshape(count, m)
    more = np.roll(k, -1, 0) if ring else k[1:]
    k = k if ring else k[:-1]
    faces = np.stack((k, more, np.roll(more, -1, 1), np.roll(k, -1, 1)), -1).reshape(-1, 4)
    add(name, corners.reshape(-1, 3), faces, material)
    return points, out, axis


def buckle(place, out, axis, half, steel):
    """A small frame with its pin, on a strap."""
    frame = np.stack((np.cross(axis, out), axis, out), 1)
    ring = Field((-half - 1, -half - 1, -0.6), (half + 1, half + 1, 1.2), 0.07)
    ring.add(Block((0, 0, 0.42), (half, half * 1.1, 0.24), 0.2), 0.05)
    ring.cut(Block((0, 0, 0.42), (half * 0.62, half * 0.72, 3), 0.2), 0.08)
    ring.add(Cone((-half * 0.8, 0, 0.5), (half * 0.9, 0, 0.62), 0.17, 0.13), 0.05)
    from_field("small_buckle", ring, steel, frame, place)


def from_field(name, field, material, turn=None, at=(0, 0, 0), rough=0.0):
    corners, faces = kit.quads_of(field)
    if rough:
        corners = corners + field.slope(corners) * (rough * (ridges(corners, 3.0, 5) - 0.6))[:, None]
    return add(name, corners if turn is None else corners @ np.asarray(turn).T + at, faces, material)


class Block:
    """A box with round edges."""

    def __init__(self, middle, half, edge):
        self.c, self.h, self.e = np.array(middle, float), np.array(half, float), edge

    def box(self):
        return self.c - self.h, self.c + self.h

    def __call__(self, p):
        q = np.abs(p - self.c) - self.h + self.e
        return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - self.e


def sword(turn, at, looks, sheathed=True, bare=False):
    """A sword along +Z of its own: the grip from 0 to 21, the blade or its sheath below it."""
    grip = Field((-3, -3, -2), (3, 3, 24), 0.1)
    grip.add(Tube(((0, 0, 0), (0, 0, 8), (0, 0, 18)), (1.45, 1.6, 1.25)), 0.1)
    a = np.linspace(0, 2 * np.pi * 13, 300)
    r = np.interp(a, (0, a[-1] * 0.45, a[-1]), (1.45, 1.62, 1.28))
    grip.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), np.linspace(0.5, 17.6, 300)), 1), 0.42), 0.12)
    from_field("grip", grip, looks["leather_dark"], turn, at)
    iron = Field((-13, -4, -5), (13, 4, 26), 0.12)
    iron.add(Tube(spline(((-11.5, 0, -2.6), (-7, 0, -1.2), (0, 0, -0.9), (7, 0, -1.2), (11.5, 0, -2.6)), 20), np.interp(np.linspace(-1, 1, 20), (-1, -0.75, 0, 0.75, 1), (1.25, 0.85, 1.25, 0.85, 1.25))), 0.4)
    iron.add(Block((0, 0, -1.0), (2.9, 1.7, 1.7), 0.5), 0.5)
    iron.add(Ball((0, 0, 20.8), (2.7, 1.5, 2.7)), 0.3)
    iron.add(Cone((0, 0, 17.8), (0, 0, 19.3), 1.5, 1.7), 0.3)
    iron.cut(Ball((0, -2.3, 20.8), (1.2, 1.1, 1.2)), 0.2)
    iron.cut(Ball((0, 2.3, 20.8), (1.2, 1.1, 1.2)), 0.2)
    from_field("guard", iron, looks["steel"], turn, at, 0.05)
    if bare:
        z = np.concatenate((np.linspace(-2, -74, 60), np.linspace(-75, -90, 26)))
        wide = np.interp(z, (-90, -84, -76, -2), (0.05, 1.5, 2.35, 2.9))
        wide = wide - 0.10 * np.clip(noise(np.stack((z, 0 * z, 0 * z), 1), 5.0, 4), 0, 1)
        rows = [np.stack((s * wide, d * np.minimum(1, wide / 1.4), z), 1) for s, d in ((-1, 0.0), (-0.30, 0.42), (-0.16, 0.24), (0.16, 0.24), (0.30, 0.42), (1, 0.0), (0.30, -0.42), (0.16, -0.24), (-0.16, -0.24), (-0.30, -0.42))]
        p = np.stack(rows, 1)
        k = np.arange(p.shape[0] * 10).reshape(-1, 10)
        f = np.stack((k[:-1], np.roll(k[:-1], -1, 1), np.roll(k[1:], -1, 1), k[1:]), -1).reshape(-1, 4)
        add("blade", p.reshape(-1, 3) @ np.asarray(turn).T + at, f, looks["blade"], False)
    if sheathed:
        sheath = Field((-5, -3, -92), (5, 3, 1), 0.16)
        for z0, z1, w0, w1 in ((-3, -78, 3.4, 2.9), (-78, -88, 2.9, 1.5)):
            for s in np.linspace(0, 1, 26):
                sheath.add(Block((0, 0, z0 + (z1 - z0) * s), (w0 + (w1 - w0) * s, 1.15, 1.9), 0.75), 0.5)
        from_field("sheath", sheath, looks["leather_dark"], turn, at, 0.10)
        tip = Field((-5, -3, -92), (5, 3, -72), 0.12)
        for t in np.linspace(0, 1, 30):
            tip.add(Block((0, 0, -76 - 12.6 * t), (np.interp(t, (0, 0.2, 1), (3.35, 3.2, 1.75)), 1.45, 1.6), 0.85), 0.3)
        from_field("sheath_metal", tip, looks["steel"], turn, at, 0.05)
        for z0, high in ((-4.4, 2.0), (-26, 1.3)):
            metal = Field((-5, -3, z0 - high - 1), (5, 3, z0 + high + 1), 0.12)
            metal.add(Block((0, 0, z0), (np.interp(z0, (-78, 0), (3.2, 3.8)), 1.5, high), 0.8), 0.1)
            from_field("sheath_metal", metal, looks["steel"], turn, at, 0.05)


# surfaces ----------------------------------------------------------------------------------------------------------------------------------


def looks(plain=False):
    if plain:
        grey = kit.plain("grey", (0.32, 0.32, 0.32), 0.75)
        return dict.fromkeys(("skin", "eye", "coat", "leather", "leather_dark", "wool", "hood", "mask", "steel", "blade", "boot"), grey)
    out = {}

    def edge(n, low, high):
        return n.fit(n.tree.nodes.new("ShaderNodeNewGeometry").outputs["Pointiness"], low, high)

    def hide(name, dark, colour, light, grain=0.55, low=0.50, high=0.57):
        n = kit.Nodes(name)
        fine, wide, spots = n.noise(grain, 6, 0.7), n.noise(11, 5, 0.65), n.noise(3.2, 6, 0.75)
        c = n.mix(dark, colour, n.fit(wide, 0.34, 0.66))
        worn = n.math("MULTIPLY", edge(n, low, high), n.fit(spots, 0.38, 0.62, 0.25, 1.0))
        c = n.mix(c, light, n.math("MAXIMUM", worn, n.fit(spots, 0.66, 0.78, 0, 0.45)))
        height = n.math("ADD", n.math("MULTIPLY", n.fit(n.cells(grain * 1.5), 0, 0.25), 0.8), fine)
        n.set(Base_Color=c, Roughness=n.fit(spots, 0.3, 0.7, 0.46, 0.72), Specular_IOR_Level=0.45, Normal=n.bump(height, 0.05, n.bump(spots, 0.10)))
        return n.material

    def woven(name, dark, colour, light, thread=0.24):
        n = kit.Nodes(name)
        wide, spots = n.noise(13, 5, 0.65), n.noise(2.6, 6, 0.75)
        c = n.mix(dark, colour, n.fit(wide, 0.32, 0.68))
        c = n.mix(c, light, n.math("MULTIPLY", edge(n, 0.495, 0.56), n.fit(spots, 0.35, 0.65, 0.2, 1.0)))
        n.set(Base_Color=c, Roughness=0.92, Specular_IOR_Level=0.18, Normal=n.bump(n.math("ADD", n.cells(thread * 1.6), n.noise(thread, 3, 0.6)), 0.07, n.bump(spots, 0.12)))
        return n.material

    def metal(name, dark, bright, shine, rust=0.5):
        n = kit.Nodes(name)
        fine, wide, spots = n.noise(0.5, 6, 0.7), n.noise(7, 5, 0.6), n.noise(2.4, 6, 0.75)
        c = n.mix(dark, bright, n.fit(wide, 0.34, 0.66))
        c = n.mix(c, (0.075, 0.032, 0.016), n.fit(spots, 0.58, 0.74, 0, rust))
        c = n.mix(c, shine, n.math("MULTIPLY", edge(n, 0.505, 0.58), n.fit(fine, 0.35, 0.62, 0.35, 1.0)))
        scratch = n.noise(0.35, 3, 0.5, (1, 1, 0.06), 0.4)
        n.set(Base_Color=c, Metallic=0.92, Roughness=n.fit(n.math("ADD", n.math("MULTIPLY", fine, 0.5), n.math("MULTIPLY", spots, 0.5)), 0.32, 0.68, 0.27, 0.58), Normal=n.bump(n.math("ADD", fine, scratch), 0.022, n.bump(spots, 0.10)))
        return n.material
    out["coat"] = hide("coat_leather", (0.016, 0.0125, 0.0105), (0.040, 0.029, 0.023), (0.155, 0.110, 0.080))
    out["leather"] = hide("belt_leather", (0.020, 0.0125, 0.0085), (0.050, 0.030, 0.019), (0.17, 0.110, 0.074), 0.4)
    out["leather_dark"] = hide("dark_leather", (0.012, 0.010, 0.009), (0.030, 0.022, 0.017), (0.13, 0.095, 0.070), 0.4)
    out["boot"] = hide("boot_leather", (0.014, 0.0105, 0.0085), (0.034, 0.024, 0.018), (0.14, 0.10, 0.075), 0.5)
    out["wool"] = woven("trouser_wool", (0.014, 0.0135, 0.0135), (0.036, 0.034, 0.033), (0.12, 0.115, 0.108))
    out["hood"] = woven("hood_wool", (0.020, 0.0175, 0.0155), (0.052, 0.045, 0.039), (0.17, 0.150, 0.130), 0.3)
    out["mask"] = woven("mask_linen", (0.012, 0.011, 0.0105), (0.030, 0.028, 0.026), (0.09, 0.084, 0.078), 0.2)
    out["steel"] = metal("worn_steel", (0.10, 0.098, 0.097), (0.27, 0.265, 0.26), (0.66, 0.64, 0.61))
    out["blade"] = metal("blade_steel", (0.30, 0.295, 0.29), (0.50, 0.495, 0.485), (0.85, 0.83, 0.80), 0.15)
    n = kit.Nodes("face")
    n.set(Base_Color=n.mix((0.13, 0.072, 0.050), (0.23, 0.135, 0.095), n.fit(n.noise(4, 5, 0.6), 0.35, 0.65)), Roughness=0.55, Subsurface_Weight=0.08, Normal=n.bump(n.noise(0.25, 5, 0.7), 0.02))
    out["skin"] = n.material
    out["eye"] = kit.plain("eye", (0.10, 0.085, 0.07), 0.12)
    return out


def finer(thing, thick=0.0, levels=1):
    if thick:
        solid = thing.modifiers.new("thick", "SOLIDIFY")
        solid.thickness, solid.offset = thick, 0.0
    soft = thing.modifiers.new("fine", "SUBSURF")
    soft.levels = soft.render_levels = levels


def dressed(parts, turns, look, pose):
    """Puts all of it into the scene: what the simulation gave, and what is made of steel and leather."""
    body, body_f = parts["body"]
    first = np.load(FOLDER / "body.npz")["corners"][: len(body)]
    x, y, z = first.T

    def from_skin(name, keep, off, times, material, thick=0.0, lumps=0.0, levels=1):
        """A part of the skin made wider, without its muscles: trousers, boots, gloves, a mask."""
        used, f = part_of(body, body_f, keep)
        p, e = body[used], edges_of(f)
        n = away_from(p, f)
        q = smoothed(p + n * off, e, times, None, 0.5) if times else p + n * off
        n = away_from(q, f)
        q = q + n * np.maximum(off - ((q - p) * n).sum(1), 0)[:, None]
        if lumps:
            q = q + n * (lumps * (ridges(q * (1, 1, 1.9), 7.0, 41, 3) - 0.45))[:, None]
        finer(add(name, q, f, material), thick, levels)
        return q, f
    hand = (np.abs(x) > 35) & (z < 101)
    # WHAT BELONGS TO WHICH LIMB, so that a strap goes round one arm and not round both: 0 trunk, 1 and 2 arms, 3 and 4 legs.
    limb = np.zeros(len(first), int)
    limb[z < 88] = np.where(x[z < 88] > 0, 3, 4)
    arms = (z < 140) & (np.abs(x) > 18 + np.maximum(135 - z, 0) * 0.35) & (z > 70)
    limb[arms] = np.where(x[arms] > 0, 1, 2)
    near = KDTree(len(body))
    for k, p in enumerate(body):
        near.insert(p, k)
    near.balance()

    def only(which, *names):
        out = [(body, body_f[np.isin(limb[body_f], which).all(1)])]
        for q, f in names:
            mine = np.array([limb[near.find(Vector(k))[1]] for k in q])
            out.append((q, f[np.isin(mine[f], which).all(1)]))
        return Surface(out)
    add_skin = (z > 146) & (np.abs(x) < 20)
    used, f = part_of(body, body_f, add_skin)
    finer(add("face", body[used], f, look["skin"]))
    add("eyes", *parts["eyes"], look["eye"])
    from_skin("mask", (z > 143) & (z < 165.8 - 0.16 * np.clip(y + 9, 0, 9)) & (np.abs(x) < 9.5) & (y < 7), 0.55, 9, look["mask"], 0.25, 0.35)
    from_skin("trousers", (z > 34) & (z < 106) & (np.abs(x) < 27) & ~hand, 0.75, 14, look["wool"], 0.3, 0.85)
    from_skin("gloves", hand, 0.16, 0, look["leather_dark"], 0.0, 0.10)
    # THE BOOTS: a shaft round the calf, wide enough to fold, and a foot of thick leather on a sole with a heel.
    boots = {}
    for side, s in (("l", 1), ("r", -1)):
        turn, at = turns[f"foot_{side}"]
        a, b = BONES[f"foot_{side}"]
        toe = np.array((b[0] - a[0], b[1] - a[1], 0))
        toe /= np.linalg.norm(toe)
        flat = np.stack((np.cross(-toe, (0, 0, 1)), -toe, (0, 0, 1)), 1)
        foot = first[(z < 6) & (x * s > 0)] @ flat
        mid, back, front = (foot[:, 0].min() + foot[:, 0].max()) / 2, foot[:, 1].max(), foot[:, 1].min()
        frame, origin = turn @ flat, turn @ (flat @ np.array((mid, 0, 0)) - a) + at

        def there(p, frame=frame, origin=origin):
            return np.asarray(p, float) @ frame.T + origin
        inner = -s  # the great toe's side
        toes_up = POSES[pose][f"leg_{side}"][4]

        def bent(p, ball=front + 9.5, much=toes_up):
            """The toes bend up from the ball of the foot on, over three centimetres."""
            p = p.copy()
            for k in range(6):
                share = np.clip((ball + 1.5 - 0.6 * k - p[:, 1]) / 0.6, 0, 1)
                middle = np.array((0, ball + 1.5 - 0.6 * k, 0.4))
                p += ((p - middle) @ about((1, 0, 0), -np.radians(much) / 6).T + middle - p) * share[:, None]
            return p
        leg = turns[f"calf_{side}"]
        shaft = [leg[0] @ (BONES[f"calf_{side}"][1] - BONES[f"calf_{side}"][0]) * t + leg[1] for t in (0.20, 0.36, 0.52, 0.68, 0.84, 1.0)]
        legs, up = only((3 if s > 0 else 4,)), leg[0] @ np.array((0, 0, 1.0))
        ways = [np.cos(q) * leg[0][:, 0] + np.sin(q) * leg[0][:, 1] for q in np.linspace(0, 2 * np.pi, 16, endpoint=False)]
        centres, thick = [], []
        for k, p in enumerate(shaft):
            hits = [p + w * legs.outermost(p, w, 14.0) for w in ways]
            centres.append(np.mean(hits, 0) if k < 5 else p)
            thick.append(max(np.mean([np.linalg.norm(q - centres[-1]) for q in hits]) + 1.1, 4.9) if k < 5 else 5.0)
        centres.insert(0, centres[0] + up * 3.0)
        thick.insert(0, thick[0] + 0.25)
        box = np.concatenate((np.array(centres), there([(u, v, w) for u in (-6, 6) for v in (front - 2, back + 2) for w in (-2, 10)])))
        boot = Field(box.min(0) - 8, box.max(0) + 8, 0.3)
        boot.add(Tube(spline(centres, 40), np.interp(np.linspace(0, 1, 40), np.linspace(0, 1, 7), thick)), 0.1)
        boot.add(Cone(there((0, back - 5.0, 5.0)), there((0, back - 5.2, 8.5)), 4.4, 4.9), 2.0)
        boot.add(Cone(there((0, back - 6, 6.5)), there((inner * 0.5, front + 9.5, 3.6)), 4.6, 3.5), 2.0)
        boot.add(Cone(there((inner * 1.0, front + 9, 3.0)), there((inner * 1.1, front + 4.2, 2.5)), 3.7, 3.0), 1.2)
        boot.add(Cone(there((-inner * 1.6, front + 10.5, 2.6)), there((-inner * 0.9, front + 6.0, 2.3)), 3.1, 2.7), 1.2)
        q, f = kit.quads_of(boot)
        n, f = boot.slope(q), np.asarray(f)
        leather = ((q - origin) @ frame)[:, 2] > 1.0
        high = (q - shaft[-1]) @ up
        folds = np.interp(high, (-6, -1, 7, 13, 22), (0.15, 0.75, 0.95, 0.35, 0.15))
        q = q + n * (folds * (ridges(np.stack((q @ leg[0][:, 0], q @ leg[0][:, 1], high * 2.6), 1), 7.0, 43, 3) - 0.45) * leather)[:, None]
        q = there(bent((q - origin) @ frame))
        finer(add("boot", q, f, look["boot"]))
        boots[side] = (q, f)
        sole = Field((-7, front - 3, -3), (7, back + 3, 4), 0.14)
        rows = ((front + 3.6, inner * 1.0, 2.2), (front + 6, inner * 0.7, 3.1), (front + 9.5, inner * 0.1, 3.7), ((front + back) / 2 + 1, 0, 2.9), (back - 8, 0, 2.9), (back - 5.0, 0, 3.2))
        for v, u, wide in rows:
            sole.add(Cone((u, v, 0.35), (u, v, 0.4), wide - 0.1, wide - 0.1), 1.2)
        sole.cut(Block((0, 0, 10.75), (30, 40, 10), 0.3), 0.15)
        sole.cut(Block((0, 0, -10.1), (30, 40, 10), 0.3), 0.15)
        sole.add(Block((0, back - 4.6, -0.35), (3.0, 3.1, 0.75), 0.6), 0.15)
        # THE UPPER LEATHER goes straight down to the sole, so that no gap shows between them.
        welt = Field((-7, front - 3, -1), (7, back + 3, 5), 0.14)
        for v, u, wide in rows:
            welt.add(Cone((u, v, 1.7), (u, v, 1.8), wide + 0.15, wide + 0.15), 1.2)
        welt.cut(Block((0, 0, -9.6), (30, 40, 10), 0.3), 0.15)
        welt.cut(Block((0, 0, 13.0), (30, 40, 10), 0.3), 1.2)
        q_, f_ = kit.quads_of(welt)
        add("welt", there(bent(q_)), f_, look["boot"])
        q_, f_ = kit.quads_of(sole)
        add("sole", there(bent(q_)), f_, look["leather_dark"])
        for k in (1, 5):
            band("boot_strap", Surface([(q, f)]), spline(centres, 40)[30 if k == 5 else 4], up, leg[0] @ np.array((0, -1.0, 0)), 1.9, look["leather"], thick=0.35, off=0.15, count=90, smooth=3)

    # THE BELT DRAWS the skirt's upper edge in to the coat.
    turn, at = turns["pelvis"]
    p, f = parts["skirt"]
    inside, up = only((0,), parts["coat"]), turn @ np.array((0, 0, 1.0))
    p = p.reshape(54, 170, 3).copy()
    for row in range(13):
        share = np.interp(row, (0, 5, 12), (1, 0.9, 0))
        for j in range(170):
            local = p[row, j] - at
            middle = at + up * (local @ up) + turn @ np.array((0, -2.0, 0))
            way = p[row, j] - middle
            far = np.linalg.norm(way)
            p[row, j] = middle + way / far * (far + share * (inside.outermost(middle, way, 40) + 0.55 + 0.5 * j / 170 - far))
    parts["skirt"] = (p.reshape(-1, 3), f)
    # THE FOREARMS' STEEL is measured first and the sleeves are pressed down under it, as the straps do.
    coat_p, coat_f = parts["coat"]
    sleeve, bracers = np.array([limb[near.find(Vector(k))[1]] for k in coat_p]), {}
    for side, arm in (("l", 1), ("r", 2)):
        turn, at = turns[f"forearm_{side}"]
        a, b = BONES[f"forearm_{side}"]
        at = at - turn @ a
        out = np.array((0.9 if side == "l" else -0.9, 0.1, 0.42))
        first, last = a + (b - a) * 0.30, a + (b - a) * 0.99

        def beside(p, f, turn=turn, at=at, first=first, way=(last - first) / np.linalg.norm(last - first), long=np.linalg.norm(last - first)):
            """Only what lies beside the plate: with a bent elbow the upper arm would be measured too, and the plate made for both."""
            local = (p - at) @ turn - first
            t = local @ way
            near_ = (t > -2.5) & (t < long + 2.5) & (np.linalg.norm(local - t[:, None] * way, axis=1) < 9)
            return f[near_[f].all(1)]

        bare = (body, beside(body, body_f[(limb[body_f] == arm).all(1)]))
        a, b = in_the_middle(Surface([bare]), turn, at, first, last)
        sheet = limb_sheet(Surface([bare, (coat_p, beside(coat_p, coat_f[(sleeve[coat_f] == arm).all(1)]))]), turn, at, a, b, out, 128, 0.20, 0.35, most=5.4, limb=Surface([bare]))
        mine = sleeve == arm
        coat_p = coat_p.copy()
        mine[mine] = np.linalg.norm(np.cross(coat_p[mine] - (turn @ a + at), turn @ (b - a) / np.linalg.norm(b - a)), axis=1) < 9  # not the upper arm of a bent one
        coat_p[mine] = pressed_under(coat_p[mine], sheet, a, b, out, 128, turn, at, 0.75)
        bracers[side] = sheet, a, b
    parts["coat"] = (coat_p, coat_f)
    hems = []
    for name, material, thick in (("coat", look["coat"], 0.35), ("skirt", look["coat"], 0.42), ("hood", look["hood"], 0.42), ("cape", look["hood"], 0.42)):
        p, f = parts[name]
        finer(add(name, p, f, material), thick)
        for loop, ring in rim_of(f):
            if len(loop) < 12 or (name == "coat"):
                continue
            line = p[loop + loop[:1]] if ring else p[loop]
            line = np.stack([np.convolve(np.pad(line[:, k], 2, mode="edge"), np.ones(5) / 5, "valid") for k in range(3)], 1)
            tube, quads, _ = tube_mesh(line, np.full(len(line), 0.40), 12)
            hems.append(add(name + "_hem", tube, quads, material))
    # FOREARMS AND SHINS: steel in front, held by two straps.
    for side in ("l", "r"):
        turn, at = turns[f"forearm_{side}"]
        a, b = BONES[f"forearm_{side}"]
        at = at - turn @ a
        out = np.array((0.9 if side == "l" else -0.9, 0.1, 0.42))
        arm = 1 if side == "l" else 2
        coat_p, coat_f = parts["coat"]
        under_parts = [(body, body_f[(limb[body_f] == arm).all(1)]), (coat_p, coat_f[(sleeve[coat_f] == arm).all(1)])]
        sheet, a, b = bracers[side]
        plate("bracer", sheet, look["steel"], rivets=[(r, c) for r in (0.16, 0.84) for c in (0.07, 0.30, 0.70, 0.93)], rims=(True, True, True, True))
        for share in (0.17, 0.72):
            line, ways, axis = band("bracer_strap", Surface([(sheet.reshape(-1, 3), grid_faces(*sheet.shape[:2])), *under_parts]), turn @ (a + (b - a) * share) + at, turn @ (b - a), turn @ out, 2.0, look["leather"], thick=0.35, off=0.12, count=120, smooth=3)
            buckle(line[16 if side == "r" else -16], ways[16 if side == "r" else -16], axis, 1.35, look["steel"])
        worn = Surface([boots[side], (body, body_f[(limb[body_f] == (3 if side == "l" else 4)).all(1)])])
        turn, at = turns[f"calf_{side}"]
        a, b = BONES[f"calf_{side}"]
        at = at - turn @ a
        ahead = np.array((0.30 if side == "l" else -0.30, -1, 0))
        sheet = limb_sheet(worn, turn, at, a + (b - a) * 0.17, a + (b - a) * 0.86, ahead, 88, 0.55, 0.75)
        plate("greave", sheet, look["steel"], rivets=[(r, c) for r in (0.08, 0.50, 0.92) for c in (0.06, 0.94)] + [(0.05, 0.35), (0.05, 0.65)])
        for share in (0.30, 0.70):
            band("greave_strap", worn, turn @ (a + (b - a) * share) + at, turn @ (b - a), turn @ -ahead, 2.4, look["leather"], thick=0.35, off=0.2, count=90, smooth=3)
        # THE KNEE under a bowl of its own.
        knee, out = turns[f"calf_{side}"][1], turn @ ahead / np.linalg.norm(ahead)
        thigh = turns[f"thigh_{side}"][0] @ (BONES[f"thigh_{side}"][1] - BONES[f"thigh_{side}"][0])
        down = turn @ (b - a) / np.linalg.norm(b - a) + thigh / np.linalg.norm(thigh)
        out = out - down * (out @ down) / (down @ down) if np.linalg.norm(down) > 0.4 else out
        out, down = out / np.linalg.norm(out), down / np.linalg.norm(down)
        across = np.cross(down, out)
        u, v = np.meshgrid(np.radians(np.linspace(-68, 68, 40)), np.radians(np.linspace(-52, 46, 26)))
        r = worn.outermost(knee, out, 16) + 0.9
        bowl = knee + (r * np.cos(u) * np.cos(v))[..., None] * out + (7.6 * np.sin(u))[..., None] * across + (8.6 * np.sin(v) * np.cos(u) ** 0.5)[..., None] * down
        plate("knee", bowl[:, ::-1] if ((np.cross(bowl[0, 1] - bowl[0, 0], bowl[1, 0] - bowl[0, 0])) @ out) < 0 else bowl, look["steel"], rivets=((0.5, 0.05), (0.5, 0.95)))
    # SHOULDERS: a bowl and two more plates under it that go with the arm.
    outer = Surface([parts["body"], parts["coat"], parts["cape"], parts["hood"]])
    for side, s in (("l", 1), ("r", -1)):
        turn, at = turns[f"upperarm_{side}"]
        chest = turns["chest"][0]
        arm = turn @ (BONES[f"upperarm_{side}"][1] - BONES[f"upperarm_{side}"][0])
        arm /= np.linalg.norm(arm)
        up = chest @ np.array((0.62 * s, 0.02, 0.80))
        up = up - arm * (up @ arm) * 0.55
        up /= np.linalg.norm(up)
        down = arm - up * (arm @ up)
        down /= np.linalg.norm(down)
        ahead = np.cross(up, down)
        middle = at + arm * 1.0
        reach = max(outer.outermost(middle, (up * np.cos(q) + down * np.sin(q)) * np.cos(w) + ahead * np.sin(w), 24) for q in np.radians((-20, 0, 25, 45)) for w in np.radians((-50, -25, 0, 25, 50)))
        reach = float(np.clip(reach + 1.0, 9.5, 12.8))
        for number, (v0, v1, big) in enumerate(((44, 74, -0.95), (20, 50, -0.45), (-46, 27, 0.0))):
            u, v = np.meshgrid(np.radians(np.linspace(-76, 76, 64)), np.radians(np.linspace(v0, v1, 30)))
            r = reach + big
            flare = 0.9 * np.clip((v - np.radians(v1 - 12)) / np.radians(12), 0, 1) ** 2
            sheet = middle + ((r + flare) * np.cos(u) * np.cos(v))[..., None] * up + (r * 0.98 * np.sin(u))[..., None] * ahead + ((r + 2.2) * np.cos(u) ** 0.8 * np.sin(v))[..., None] * down
            n = np.cross(sheet[1, 1] - sheet[0, 1], sheet[0, 2] - sheet[0, 1])
            sheet = sheet[:, ::-1] if n @ up > 0 else sheet
            plate(f"shoulder_{number}", sheet, look["steel"], rivets=[(0.86, c) for c in (0.10, 0.30, 0.50, 0.70, 0.90)] if number else [(0.86, 0.12), (0.86, 0.88)])
    # THE BELT, its buckle and the pouch.
    turn, at = turns["pelvis"]
    belly = only((0, 3, 4), parts["coat"], parts["skirt"])
    middle, up = at + turn @ np.array((0, -2, 8.6)), turn @ np.array((0, 0, 1.0))
    # THE COAT CLOSES in front: a strip with a sewn edge and five toggles of iron.
    chest = turns["chest"][0]
    front = only((0,), parts["coat"])
    strip = np.empty((60, 7, 3))
    for i, high in enumerate(np.linspace(146, 106, 60)):
        share = np.clip((high - 104) / 16, 0, 1)
        trunk = [t @ (np.array((0, 0, high)) - BONES[k][0]) + p for k, (t, p) in (("pelvis", turns["pelvis"]), ("chest", turns["chest"]))]
        here = trunk[0] * (1 - share) + trunk[1] * share
        for j, u in enumerate(np.linspace(-0.05, 0.24, 7)):
            way = chest @ np.array((np.sin(u), -np.cos(u), 0))
            strip[i, j] = here + way * (front.outermost(here, way, 30) + 0.35)
    for _ in range(6):
        strip[1:-1] = (strip[:-2] + 2 * strip[1:-1] + strip[2:]) / 4
    plate("closing", strip[:, ::-1], look["coat"], thick=0.5, rim=0.22)
    for i in range(5, 58, 9):
        n = np.cross(strip[i, 5] - strip[i, 1], strip[i + 1, 3] - strip[i - 1, 3])
        n *= np.sign(n @ (chest @ np.array((0, -1.0, 0)))) / np.linalg.norm(n)
        toggle = np.stack([strip[i, 0] + (strip[i, 6] - strip[i, 0]) * t + n * 0.55 for t in (0.12, 0.5, 0.88)])
        tube, quads, _ = tube_mesh(spline(toggle, 14), 0.42 + 0.14 * np.cos(np.linspace(-np.pi, np.pi, 14)), 14)
        add("toggle", tube, quads, look["steel"])
    line, out, _ = band("belt", belly, middle, up, turn @ np.array((0, -1.0, 0)), 5.0, look["leather"], thick=0.5, off=0.15)
    frame = np.stack((np.cross(up, out[0]), up, out[0]), 1)
    ring = Field((-5, -5, -1.2), (5, 5, 1.6), 0.09)
    ring.add(Block((0, 0, 0.25), (3.7, 3.4, 0.45), 0.4), 0.1)
    ring.cut(Block((0, 0, 0.25), (2.5, 2.3, 3), 0.3), 0.15)
    ring.add(Tube(((-3.1, 0, 0.35), (0, 0, 0.75), (3.4, 0, 0.7)), (0.32, 0.30, 0.22)), 0.1)
    from_field("buckle", ring, look["steel"], frame, line[0] + out[0] * 0.55)
    for k in range(6, 175, 8):
        if 22 < k < 46:
            continue
        add("stud", *ball(line[k] + out[k] * 0.5, 0.36, 0.6, out[k], 12), look["steel"])
    k = 34
    frame = np.stack((np.cross(up, out[k]), up, out[k]), 1)
    pouch = Field((-7, -10, -1), (7, 5, 7), 0.13)
    pouch.add(Block((0, -3.4, 2.4), (4.9, 5.3, 2.3), 1.5), 0.3)
    pouch.add(Ball((0, -5.0, 2.8), (4.8, 3.8, 2.8)), 2.0)
    from_field("pouch", pouch, look["leather"], frame, line[k], 0.25)
    flap = Field((-7, -10, -1), (7, 5, 8), 0.12)
    flap.add(Block((0, -0.6, 3.0), (5.3, 3.3, 2.5), 1.4), 0.3)
    flap.cut(Block((0, -4.0, 1.5), (4.95, 6.0, 3.25), 1.2), 0.2)
    flap.add(Block((0, 0.6, 0.6), (5.3, 2.4, 0.8), 0.6), 0.6)
    from_field("flap", flap, look["leather_dark"], frame, line[k], 0.10)
    from_field("clasp", Field((-2, -5, 4), (2, 0, 7), 0.08).add(Block((0, -2.8, 5.25), (0.9, 1.5, 0.45), 0.3), 0.1), look["steel"], frame, line[k])
    # THE STRAP over the right shoulder and the sword that hangs on it, or lies in the hand.
    if not POSES[pose].get("armed", True):
        return
    turn, at = turns["chest"]
    outer = only((0, 3, 4), parts["coat"], parts["cape"], parts["skirt"])
    over, hip = turn @ (np.array((-11.5, 1, 150)) - BONES["chest"][0]) + at, turn @ (np.array((16, 1, 117)) - BONES["chest"][0]) + at
    axis = np.cross(hip - over, turn @ np.array((0, 1.0, 0)))
    line, out, _ = band("sword_strap", outer, (over + hip) / 2, axis, turn @ np.array((0, -1.0, 0)), 3.6, look["leather"], thick=0.45, off=0.3, count=220, smooth=6)
    frame = np.stack((np.cross(axis / np.linalg.norm(axis), out[8]), axis / np.linalg.norm(axis), out[8]), 1)
    small = Field((-4, -4, -1), (4, 4, 1.5), 0.08)
    small.add(Block((0, 0, 0.35), (2.2, 2.7, 0.35), 0.3), 0.1)
    small.cut(Block((0, 0, 0.3), (1.35, 1.85, 3), 0.3), 0.1)
    small.add(Tube(((-1.9, 0, 0.4), (1.9, 0, 0.6)), (0.24, 0.2)), 0.1)
    from_field("strap_buckle", small, look["steel"], frame, line[8] + out[8] * 0.45)
    back = turn @ np.array((0, 1.0, 0))
    down = (hip - over) / np.linalg.norm(hip - over)
    z_ = -down
    x_ = np.cross(back, z_)
    x_ /= np.linalg.norm(x_)
    carried = np.stack((x_, np.cross(z_, x_), z_), 1)
    top = over - down * 7 + back * 4
    reach = 0.0
    for s in np.linspace(-6, 84, 40):
        for w in (-3, 0, 3):
            p = top + down * s + x_ * w
            reach = max(reach, outer.outermost(p - back * 2, back, 40) - 2)
    top = top + back * (reach + 1.9)
    strikes = "strikes" in pose
    sword(carried, top, look, sheathed=True) if not strikes else sheath_only(carried, top, look)
    if strikes:
        turn, at = turns["hand_r"]
        a = BONES["hand_r"][0]
        way = np.array((0.90 * -1, -0.12, 0.42))  # the back of the right hand
        reach_ = BONES["hand_r"][1] - a
        reach_ /= np.linalg.norm(reach_)
        along = np.cross(way, reach_)
        along /= np.linalg.norm(along)
        along = along if along[1] > 0 else -along  # out at the little finger's side is the pommel
        # THE FIST holds it aslant, so that the blade leads the blow and is seen from above too.
        along = along * 0.88 - reach_ * 0.47
        along /= np.linalg.norm(along)
        hold = a + reach_ * 8.6 - way / np.linalg.norm(way) * 2.6
        x_ = way - along * (way @ along)
        x_ = np.cross(x_, along)
        x_ /= np.linalg.norm(x_)
        own = np.stack((x_, np.cross(along, x_), along), 1) @ _rotation((0, 0, -12))  # so that its flat side is seen from in front, from behind and from the game's camera
        sword(turn @ own, turn @ (hold - along * 8 - a) + at, look, sheathed=False, bare=True)


def grip_of(turns, side):
    """Where a fist holds what is put into it: the turn whose third column goes from the little finger's side out at the thumb's, and the place."""
    turn, at = turns[f"hand_{side}"]
    s = 1 if side == "l" else -1
    a, b = BONES[f"hand_{side}"]
    reach = (b - a) / np.linalg.norm(b - a)
    back = np.array((0.90 * s, -0.12, 0.42))  # the back of the hand
    along = np.cross(back, reach)
    along /= np.linalg.norm(along)
    along = -along if along[1] > 0 else along
    x_ = np.cross(np.cross(along, reach), along) * -1
    x_ /= np.linalg.norm(x_)
    return turn @ np.stack((x_, np.cross(along, x_), along), 1), turn @ (a + reach * 8.6 - back / np.linalg.norm(back) * 2.6 - a) + at


def sheath_only(turn, at, look):
    sword_parts = set(bpy.data.objects)
    sword(turn, at, look, sheathed=True)
    for thing in set(bpy.data.objects) - sword_parts:
        if thing.name.startswith(("grip", "guard")):
            bpy.data.objects.remove(thing)


# the commands ------------------------------------------------------------------------------------------------------------------------------


def dress(folder, name):
    pose = POSES[name]
    with np.load(folder / "body.npz") as given:
        corners, faces, eyes, rough, rough_faces = (given[k] for k in ("corners", "faces", "eyes", "rough", "rough_faces"))
    corners = np.concatenate((closed_hands(corners[~eyes], faces[(~eyes)[faces].all(1)], pose["fists"]), corners[eyes]))
    rough = closed_hands(rough, rough_faces, pose["fists"])
    parts, turns = solved(corners, faces, eyes, rough, rough_faces, pose, folder)
    np.savez_compressed(folder / f"cloth_{name}.npz", **{f"{k}_{w}": v for k, pf in parts.items() for w, v in zip("pf", pf, strict=True)}, **{f"turn_{k}": np.c_[t, a] for k, (t, a) in turns.items()})


def assemble(folder, name, plain=False):
    kit.fresh_scene()
    with np.load(folder / f"cloth_{name}.npz") as given:
        parts = {k[:-2]: (given[k], given[k[:-1] + "f"]) for k in given.files if k.endswith("_p")}
        turns = {k[5:]: (given[k][:, :3], given[k][:, 3]) for k in given.files if k.startswith("turn_")}
    dressed(parts, turns, looks(plain), name)
    lowest = min((np.array(k.bound_box) @ np.array(k.matrix_world)[:3, :3].T + np.array(k.matrix_world)[:3, 3])[:, 2].min() for k in bpy.context.scene.collection.objects)
    for thing in bpy.context.scene.collection.objects:
        thing.location.z -= lowest
    group = bpy.data.collections.new("person")
    bpy.context.scene.collection.children.link(group)
    for thing in list(bpy.context.scene.collection.objects):
        bpy.context.scene.collection.objects.unlink(thing)
        group.objects.link(thing)
    # THE COLLECTION KNOWS where each fist holds a weapon: nine numbers of the turn, row by row, and the place.
    for side in ("l", "r"):
        turn, at = grip_of(turns, side)
        group[f"grip_{side}"] = [float(k) for k in (*turn.ravel(), *(at - (0, 0, lowest)))]
    return group


def save(folder, names):
    """The finished bodies without a picture of them; the turns of the bones lie beside them, for what is put into their hands."""
    for name in names:
        group = assemble(folder, name)
        bpy.ops.wm.save_as_mainfile(filepath=str(folder / f"person_{name}.blend"), compress=True)
        print("SAVED", name, len(group.objects), "parts", flush=True)


def look(folder, names, size=900):
    for name in names:
        for plain in (True, False):
            group = assemble(folder, name, plain)
            if not plain:
                bpy.ops.wm.save_as_mainfile(filepath=str(folder / f"person_{name}.blend"), compress=True)
            kit.use_graphics_card(48)
            floor = kit.new_mesh("floor", np.array(((-900, -900, 0), (900, -900, 0), (900, 900, 0), (-900, 900, 0)), float), [(0, 1, 2, 3)])
            floor.data.materials.append(kit.plain("floor", (0.10, 0.095, 0.09) if not plain else (0.2, 0.2, 0.2), 0.9))
            kit.lamp((-260, -300, 380), (0, 0, 100), 160, 300, (1.0, 0.95, 0.88))
            kit.lamp((330, 120, 240), (0, 0, 110), 120, 150, (0.82, 0.90, 1.0))
            kit.lamp((120, -420, 120), (0, 0, 90), 200, 45)
            kit.background((0.45, 0.46, 0.48), 0.55)
            tag = f"{name}_{'grey' if plain else 'colour'}"
            for view, place, wide, dots in (("front", (-150, -470, 150), 23, (size, size)), ("back", (190, 450, 170), 23, (size, size))):
                kit.camera(place, (0, 0, 122 if name == "strikes" else 92), wide * (1.35 if name == "strikes" else 1))
                kit.picture(folder / f"{tag}_{view}.png", dots)
            kit.game_camera(800, (0, 0, 90))
            kit.picture(folder / f"{tag}_game.png", (2560, 1440), (0.40, 0.30, 0.60, 0.66))
            print("LOOK", tag, len(group.objects), "parts", flush=True)


def main():
    global FOLDER
    what, folder, *rest = sys.argv[sys.argv.index("--") + 1:]
    kit.fresh_scene()
    if what == "body":
        FOLDER = pathlib.Path(rest[0])
        FOLDER.mkdir(parents=True, exist_ok=True)
        take_body(folder, FOLDER)
        return
    FOLDER = pathlib.Path(folder)
    if what == "dress":
        dress(FOLDER, rest[0])
    elif what == "save":
        save(FOLDER, rest)
    else:
        look(FOLDER, rest)


if __name__ == "__main__":
    main()
