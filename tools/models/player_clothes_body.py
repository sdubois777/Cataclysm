"""The player's own bodies as the clothes need them: skin, faces, weights, joints, and the places a tailor measures.

Runs inside Blender (`read`) and outside it (`Body` from the small file `read` wrote). The bodies are Epic's MetaHuman files: the
small file lies in the work folder outside git, and none of their points ever goes into the repository. Lengths are centimetres,
the front is -Y, the body's left is +X, the soles stand at Z 0. All five bodies of a sex have the same points in the same order.
"""

from __future__ import annotations

import pathlib

import numpy as np

BODIES = pathlib.Path("C:/pc1_shots/bodies/game")
SEXES = ("Man", "Woman")
MIDDLE = "Middle"
ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
#: THE MAN NEW GEAR IS FITTED ON, since 2026-12-31, 17:00: `body_Man_<which>.npz`, five files, with the shoulder tops all sixteen men have now. The
#: older `body_Man_*.npz` in the looks' work folders have the first man's own, up to 4 cm from them; the women's are as they were.
NEW_MAN = pathlib.Path("C:/cl1_shots/new_man")
ARM = ("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")


def read(sex: str, which: str, folder: pathlib.Path) -> None:
    """Writes `<folder>/body_<Sex>_<which>.npz` from the body's FBX file, with the head: the neck and the tops of the shoulders are
    the head's skin, and a shirt hangs on them. Only the head's skin counts, not its eyes, teeth and lashes."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    name = f"{sex}_{which}"
    bpy.ops.import_scene.fbx(filepath=str(BODIES / f"{sex}A" / f"{sex}A_L0.fbx"))
    top = next(t for t in bpy.data.objects if t.type == "MESH")
    keys = top.data.shape_keys.key_blocks
    key = keys[which] if which != MIDDLE else keys[0]
    top_corners = np.array([top.matrix_world @ v.co for v in key.data]) * 100.0
    print("## head", [m.name for m in top.data.materials], [k.name for k in keys])
    skins = [i for i, m in enumerate(top.data.materials) if "Skin" in m.name or "skin" in m.name]
    top_faces = np.array([p.vertices[:] for p in top.data.polygons if p.material_index in skins], int)
    kept, top_faces = np.unique(top_faces, return_inverse=True)
    top_faces, top_corners = top_faces.reshape(-1, 3), top_corners[kept]
    top_groups = [g.name for g in top.vertex_groups]
    top_held = [{top_groups[g.group]: g.weight for g in top.data.vertices[i].groups} for i in kept]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(BODIES / name / f"{name}_L0.fbx"))
    skin = next(t for t in bpy.data.objects if t.type == "MESH")
    frame = next(t for t in bpy.data.objects if t.type == "ARMATURE")
    corners = np.array([skin.matrix_world @ v.co for v in skin.data.vertices]) * 100.0
    faces = np.array([p.vertices[:] for p in skin.data.polygons], int)
    bones = [b.name for b in frame.data.bones]
    row = {b: i for i, b in enumerate(bones)}
    weights = np.zeros((len(corners), len(bones)), np.float32)
    groups = [row.get(g.name, -1) for g in skin.vertex_groups]
    for v in skin.data.vertices:
        for g in v.groups:
            if groups[g.group] >= 0:
                weights[v.index, groups[g.group]] += g.weight
    more = np.zeros((len(top_corners), len(bones)), np.float32)
    for i, held in enumerate(top_held):
        for bone, w in held.items():
            more[i, row.get(bone, row["head"])] += w
    faces, corners, weights = np.vstack([faces, top_faces + len(corners)]), np.vstack([corners, top_corners]), np.vstack([weights, more])
    weights /= np.maximum(weights.sum(1, keepdims=True), 1e-6)
    joints = np.array([frame.matrix_world @ b.head_local for b in frame.data.bones]) * 100.0
    parents = np.array([row[b.parent.name] if b.parent else -1 for b in frame.data.bones])
    folder.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(folder / f"body_{name}.npz", of_body=len(skin.data.vertices), corners=corners, faces=faces, weights=weights, bones=np.array(bones), joints=joints, parents=parents)


class Body:
    def __init__(self, folder, sex: str, which: str, corners=None):
        told = np.load(pathlib.Path(folder) / f"body_{sex}_{which}.npz")
        self.sex, self.which = sex, which
        self.corners = told["corners"] if corners is None else corners
        self.faces, self.weights, self.joints, self.parents = told["faces"], told["weights"], told["joints"], told["parents"]
        self.bones = [str(b) for b in told["bones"]]
        self.at = {b: self.joints[i] for i, b in enumerate(self.bones)}
        self.arm = self.held(ARM)
        self.normals = normals_of(self.corners, self.faces)

        self.of_body = int(told["of_body"])

    def held(self, words, side: str = "") -> np.ndarray:
        """How much of each point the bones whose names begin with one of `words` hold."""
        own = [i for i, b in enumerate(self.bones) if b.startswith(words) and b.endswith(side)]
        return self.weights[:, own].sum(1)

    def cut(self, z: float, mask=None) -> np.ndarray:
        """Where the skin's edges cross the height `z`: points (x, y). `mask` says which points of skin count."""
        a, b = self.edges(mask)
        za, zb = self.corners[a, 2], self.corners[b, 2]
        own = (za - z) * (zb - z) < 0
        a, b, t = a[own], b[own], ((z - za) / np.where(zb == za, 1, zb - za))[own, None]
        return (self.corners[a] * (1 - t) + self.corners[b] * t)[:, :2]

    def edges(self, mask=None):
        key = "all" if mask is None else hash(mask.tobytes())
        store = self.__dict__.setdefault("_edges", {})
        if key not in store:
            f = self.faces if mask is None else self.faces[mask[self.faces].all(1)]
            e = np.unique(np.sort(np.vstack([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1), axis=0)
            store[key] = (e[:, 0], e[:, 1])
        return store[key]

    @property
    def trunk(self):
        return self.arm < 0.5


def body_now(folder, sex: str, which: str) -> Body:
    """The body as the game has it today: the man out of `NEW_MAN`, the woman out of the look's own work folder."""
    return Body(NEW_MAN if sex == "Man" else folder, sex, which)


def normals_of(corners, faces):
    n = np.zeros_like(corners)
    across = np.cross(corners[faces[:, 1]] - corners[faces[:, 0]], corners[faces[:, 2]] - corners[faces[:, 0]])
    for k in range(faces.shape[1]):
        np.add.at(n, faces[:, k], across)
    if faces.shape[1] == 4:
        across = np.cross(corners[faces[:, 2]] - corners[faces[:, 0]], corners[faces[:, 3]] - corners[faces[:, 0]])
        for k in range(4):
            np.add.at(n, faces[:, k], across)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def hull(points: np.ndarray) -> np.ndarray:
    """The outline a tape would take round these points, counter-clockwise."""
    p = sorted(map(tuple, points))
    def half(seq):
        out = []
        for q in seq:
            while len(out) > 1 and (out[-1][0] - out[-2][0]) * (q[1] - out[-2][1]) - (out[-1][1] - out[-2][1]) * (q[0] - out[-2][0]) <= 0:
                out.pop()
            out.append(q)
        return out[:-1]
    return np.array(half(p) + half(p[::-1]))


def round_of(outline: np.ndarray) -> float:
    return float(np.linalg.norm(outline - np.roll(outline, -1, 0), axis=1).sum())
