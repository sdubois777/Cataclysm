"""The sums that put a MetaHuman body onto the game's own skeleton, as numbers only: no Blender and no engine in here.

`player_bodies.py` reads the files and writes the meshes; this file is what it calculates with, so that it can be tested
without Blender. Lengths are centimetres. Directions are Blender's: the engine's X and Z, and its Y the other way round
(`place` and `turn` do that), so the front of a figure is at -Y.

WHAT HAPPENS TO A BODY. Every bone the mannequin has gets the mannequin's own place and direction. The skin goes along by
its weights: each bone turns and moves its part of the skin, and stretches it along the bone's own length (its X) so that
the next joint is met. Head, palms, soles and fingers are not stretched by more than 3%, because a face must stay the face
it was and weapon grips are made for the mannequin's hand. A bone the mannequin does not have (the face's, the correctives,
the half-way ones) gives its weights to the nearest bone above it that the mannequin has.

THE TRUNK IS THE EXCEPTION, and it was measured before it was decided (2026-12-30, the athletic man): the mannequin's hip
bone lies 2.5 cm higher over the hip joints than the MetaHuman's does in the same body, and its spine's bones are spaced
otherwise. Followed bone by bone, the chest was stretched by a third and the shoulders squeezed to three quarters. So the
skin of hips, spine and neck is turned as its bone is turned but MOVED by what it lies between: the two hip joints below,
the two collar bones' roots above them, the head's joint at the top. Those are places of the body; the spine's joints are
only places of the rig, and they stand exactly on the mannequin's all the same.
"""

from __future__ import annotations


import numpy as np

#: Bones whose skin keeps its length within this share: the head, the palms, the soles and every finger.
STIFF, STIFF_SHARE = ("head", "hand_", "foot_", "ball_", "thumb_", "index_", "middle_", "ring_", "pinky_"), 0.03
#: The hips are not stretched at all: their skin lies on both sides of the joint. Everything else within these shares.
TRUNK = ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02")
UNSTRETCHED, LEAST, MOST = ("root", *TRUNK), 0.75, 1.33
SWUNG = 0.3            # as a difference of cosines: about 17 degrees round the edge-on
#: A triangle smaller than this, in square cm, that relaxing could not turn back is laid flat (`slivers_flat`). A tenth of a square cm is
#: a triangle three by seven millimetres.
SLIVER_CM2 = 0.1
FINGERS, FINGER_CM = ("thumb_", "index_", "middle_", "ring_", "pinky_"), 0.5
MARKS = (("thigh_l", "thigh_r"), ("clavicle_l", "clavicle_r"), ("head", "head"))    # what the trunk's skin lies between, from below
#: The bone each bone's length is measured to. Twist bones take the length of the limb they lie in.
NEXT = {"spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "spine_04", "spine_04": "spine_05", "spine_05": "neck_01",
        "neck_01": "neck_02", "neck_02": "head",
        **{f"{a}_{side}": f"{b}_{side}" for side in "lr" for a, b in (
            ("clavicle", "upperarm"), ("upperarm", "lowerarm"), ("lowerarm", "hand"), ("thigh", "calf"), ("calf", "foot"), ("foot", "ball"),
            *((f"{finger}_metacarpal", f"{finger}_01") for finger in ("index", "middle", "ring", "pinky")),
            *((f"{finger}_0{n}", f"{finger}_0{n + 1}") for finger in ("thumb", "index", "middle", "ring", "pinky") for n in (1, 2)))}}
SIDE = np.diag([1.0, -1.0, 1.0])


def place(at) -> np.ndarray:
    """A place of the engine in Blender's directions."""
    return np.array([at[0], -at[1], at[2]], dtype=float)


def turn(quaternion) -> np.ndarray:
    """The engine's turn (x, y, z, w) as three directions in Blender's: the columns are the bone's X, Y and Z."""
    x, y, z, w = (float(value) for value in quaternion)
    size = (x * x + y * y + z * z + w * w) ** 0.5
    x, y, z, w = x / size, y / size, z / size, w / size
    engine = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                       [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                       [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    return SIDE @ engine @ SIDE


def frame(at, quaternion) -> np.ndarray:
    """Where a bone is and how it is turned, as one 4x4 table, from the engine's numbers."""
    made = np.eye(4)
    made[:3, :3], made[:3, 3] = turn(quaternion), place(at)
    return made


def frames_of(rest: dict) -> tuple[dict, dict]:
    """The mannequin's rest pose as `bodies.json` has it: {bone: 4x4}, {bone: the bone it hangs on or None}."""
    frames = {bone: frame(here["at"], here["turned"]) for bone, here in rest.items()}
    return frames, {bone: (here["parent"] if here["parent"] in rest else None) for bone, here in rest.items()}


def stiff(bone: str) -> bool:
    return bone.startswith(STIFF)


def stretches(ours: dict, theirs: dict, parents: dict) -> dict:
    """How much each bone's skin is stretched along the bone, so that the next joint is met: {bone: share}."""
    found = {}
    for bone in theirs:
        to = NEXT.get(bone)
        if bone in UNSTRETCHED or bone not in ours:
            found[bone] = 1.0
        elif to in ours and to in theirs:
            long = np.linalg.norm(ours[to][:3, 3] - ours[bone][:3, 3])
            share = np.linalg.norm(theirs[to][:3, 3] - theirs[bone][:3, 3]) / long if long > 1e-3 else 1.0
            low, high = (1 - STIFF_SHARE, 1 + STIFF_SHARE) if stiff(bone) else (LEAST, MOST)
            found[bone] = float(min(high, max(low, share)))
    for bone in theirs:                 # twist bones and ends: the limb's own share, or none
        if bone not in found:
            above = parents.get(bone)
            found[bone] = found.get(above, 1.0) if "twist" in bone and above in found else 1.0
    return found


def fingers_eased(ours: dict, theirs: dict, parents: dict) -> tuple[dict, dict]:
    """The mannequin's tables with each finger joint set towards where this hand's own finger ends, by FINGER_CM at most: (tables, {bone: cm}).

    Nothing hangs on a finger joint, and a finger that may not be stretched cannot meet a joint that lies elsewhere without its skin folding over.
    `theirs` must name a bone after the one it hangs on.
    """
    eased, off = {bone: table.copy() for bone, table in theirs.items()}, {}
    for bone in theirs:
        above = parents.get(bone)
        if bone.startswith(FINGERS) and bone in ours and above in ours and above in eased:
            own = eased[above] @ np.linalg.inv(ours[above]) @ ours[bone][:, 3]
            way = own[:3] - theirs[bone][:3, 3]
            far = float(np.linalg.norm(way))
            way = way * min(1.0, FINGER_CM / far) if far > 1e-9 else way
            eased[bone][:3, 3] += way
            off[bone] = float(np.linalg.norm(way))
    return eased, off


def shoulders_in(theirs: dict, parents: dict, cm: float) -> dict:
    """The tables with each collar bone `cm` shorter: its root stays, and the arm from the shoulder joint down comes that much nearer along the bone.

    For a mesh whose OWN rest pose is narrower. ONLY A SHORTER BONE SHOWS IN MOVEMENT: the game's skeleton takes every bone's place from the
    clip and scales it by the mesh's own bone length ("AnimationScaled", read out of `SK_Mannequin.uasset` on 2026-12-30), so the direction
    is the clip's. A collar bone whose root is moved sideways as well keeps its length within a hundredth, and in movement the arm would
    stand where the mannequin's stands, with the skin pushed out again.
    """
    moved = {bone: table.copy() for bone, table in theirs.items()}
    for bone in theirs:
        above = parents.get(bone)
        while above is not None and not above.startswith("clavicle_"):
            above = parents.get(above)
        if above is not None:
            along = theirs[above.replace("clavicle", "upperarm")][:3, 3] - theirs[above][:3, 3]
            moved[bone][:3, 3] -= cm * along / np.linalg.norm(along)
    return moved


def collar_bone_shorter(ours: dict, theirs: dict) -> float:
    """By how many cm the collar bones of `ours` are shorter than those of `theirs`: the greater of left and right, and 0 when they are longer.

    A collar bone runs from its own joint to the upper arm's. A body that keeps this length of its own keeps its own shoulder width in
    every movement (see `shoulders_in`); where the collar bone STANDS, and so how high the shoulder lies, stays the clip's.
    """
    def long(tables: dict, side: str) -> float:
        return float(np.linalg.norm(tables[f"upperarm_{side}"][:3, 3] - tables[f"clavicle_{side}"][:3, 3]))
    return max(0.0, *(long(theirs, side) - long(ours, side) for side in "lr"))


def relaxed(points: np.ndarray, corners: np.ndarray, over, rounds: int = 12, rings: tuple = (2, 4, 7, 11)) -> tuple[np.ndarray, int, int]:
    """The points, with those round each triangle that `over(points)` names drawn half way to the middle of their neighbours, until it names none.

    Answers (points, rounds used, triangles still named). Only the skin close to such a triangle moves, and only as often as is needed;
    of all rounds the one that left the fewest is kept, so relaxing never makes it worse. The skin `rings[0]` edges round such a triangle
    moves first; where that leaves some (a heavy armpit, whose fold is wider than two edges), it goes on from the best with the next width.
    """
    one, other = np.concatenate([corners[:, [0, 1, 2]].ravel(), corners[:, [1, 2, 0]].ravel()]), np.concatenate([corners[:, [1, 2, 0]].ravel(), corners[:, [0, 1, 2]].ravel()])
    count = np.zeros(len(points))
    np.add.at(count, one, 1.0)
    best, used = (int(over(points).sum()), 0, points), 0
    for wide in rings:
        points = best[2]
        for _ in range(rounds):
            bad = over(points)
            if not bad.any():
                break
            used += 1
            chosen = np.zeros(len(points), bool)
            chosen[corners[bad].ravel()] = True
            for _ in range(wide):
                chosen[other[chosen[one]]] = True
            middle = np.zeros_like(points)
            np.add.at(middle, one, points[other])
            points = points.copy()
            points[chosen] += 0.5 * (middle[chosen] / count[chosen][:, None] - points[chosen])
            left = int(over(points).sum())
            if left < best[0]:
                best = (left, used, points)
        if best[0] == 0:
            break
    return best[2], best[1], best[0]


def slivers_flat(points: np.ndarray, corners: np.ndarray, over, most_cm2: float = SLIVER_CM2, rounds: int = 4) -> tuple[np.ndarray, int, int]:
    """The points, with each triangle that `over(points)` still names and that is smaller than `most_cm2` laid flat: the corner across from
    its longest edge is set onto that edge. Answers (points, slivers laid flat, triangles still named).

    WHAT RELAXING LEAVES in a deep fold is a splinter of a square millimetre or two, pinched between its neighbours; moving the skin round
    it does not turn it back. Laid flat it faces nowhere, and the skin beside it moves by less than its width. A triangle of any size to
    see is never touched: that one is still named.
    """
    laid = 0
    for _ in range(rounds):
        named = [one for one in np.flatnonzero(over(points))
                 if np.linalg.norm(np.cross(points[corners[one][1]] - points[corners[one][0]], points[corners[one][2]] - points[corners[one][0]])) / 2 <= most_cm2]
        if not named:
            break
        points = points.copy()
        for one in named:
            at = points[corners[one]]
            across = int(np.argmax([np.linalg.norm(at[(corner + 1) % 3] - at[(corner + 2) % 3]) for corner in range(3)]))
            start, way = at[(across + 1) % 3], at[(across + 2) % 3] - at[(across + 1) % 3]
            points[corners[one][across]] = start + float(np.clip((at[across] - start) @ way / max(way @ way, 1e-12), 0.0, 1.0)) * way
            laid += 1
    return points, laid, int(over(points).sum())


def head_parts(points: np.ndarray, corners: np.ndarray, slot: np.ndarray, left_is_plus: bool) -> tuple[dict, dict]:
    """What each part of an exported head IS, by measure: {its number: "head", "eyeLeft", "eyeRight", "teeth" or "eyelashes"}, and what was
    measured. NOT BY NAME: from its level 3 on, Epic's file names the parts one place wrong (its eyeball is called saliva, its lashes
    eyeshell), and our far levels wore an eye shell for an eye. x is across the head, y its depth, z up, in cm.

    The skin is the largest part. An eyeball lies wholly on one side of the middle and is 2 to 3.4 cm across and high: ValueError unless
    there is exactly one on each side. The lashes reach across both eyes at their height and are at least 1.6 cm deep (every other part
    round the eye lies on the ball and is at most 1.3). The teeth are the largest part that reaches across the middle well below the eyes.
    A level may have no lashes: Epic's levels 5 and 7 have none."""
    seen = {}
    for number in np.unique(slot):
        own = points[np.unique(corners[slot == number])]
        sides = [own[own[:, 0] < 0.0], own[own[:, 0] >= 0.0]]
        seen[int(number)] = {"triangles": int((slot == number).sum()), "box": own.max(axis=0) - own.min(axis=0), "centre": own.mean(axis=0),
                             "across": own[:, 0].min() < -0.5 and own[:, 0].max() > 0.5,
                             "deep": min((float(np.ptp(side[:, 1])) for side in sides if len(side)), default=0.0)}
    skin = max(seen, key=lambda number: float(np.prod(seen[number]["box"])))
    balls = [number for number, here in seen.items() if number != skin and not here["across"] and all(2.0 <= here["box"][axis] <= 3.4 for axis in (0, 2))]
    plus = [number for number in balls if seen[number]["centre"][0] > 0.0]
    minus = [number for number in balls if seen[number]["centre"][0] < 0.0]
    if len(plus) != 1 or len(minus) != 1:
        raise ValueError(f"a head must have one eyeball on each side of the middle: {len(minus)} and {len(plus)} found among "
                         f"{ {number: [here['triangles'], np.round(here['box'], 1).tolist()] for number, here in seen.items()} }")
    left, right = (plus[0], minus[0]) if left_is_plus else (minus[0], plus[0])
    eyes_high = (seen[left]["centre"][2] + seen[right]["centre"][2]) / 2.0
    rest = [number for number in seen if number not in (skin, left, right) and seen[number]["across"]]
    lashes = [number for number in rest if abs(seen[number]["centre"][2] - eyes_high) < 1.5 and seen[number]["deep"] >= 1.6]
    low = [number for number in rest if seen[number]["centre"][2] < eyes_high - 4.0]
    parts = {skin: "head", left: "eyeLeft", right: "eyeRight"}
    if lashes:
        parts[max(lashes, key=lambda number: seen[number]["deep"])] = "eyelashes"
    if low:
        parts[max(low, key=lambda number: seen[number]["triangles"])] = "teeth"
    return parts, {number: {"triangles": here["triangles"], "box": np.round(here["box"], 2).tolist(), "deep": round(here["deep"], 2)} for number, here in seen.items()}


def trunk_ways(ours: dict, theirs: dict) -> dict:
    """{a bone of the trunk: how far its skin is moved}: by its height between the hip joints, the collar bones and the head."""
    if any(bone not in ours or bone not in theirs for pair in MARKS for bone in pair):
        return {}
    high = [(ours[a][2, 3] + ours[b][2, 3]) / 2 for a, b in MARKS]
    way = np.array([(theirs[a][:3, 3] + theirs[b][:3, 3]) / 2 - (ours[a][:3, 3] + ours[b][:3, 3]) / 2 for a, b in MARKS])
    if not high[0] < high[1] < high[2]:
        return {}
    return {bone: np.array([np.interp(ours[bone][2, 3], high, way[:, axis]) for axis in range(3)]) for bone in TRUNK if bone in ours and bone in theirs}


def moves(ours: dict, theirs: dict, stretch: dict) -> dict:
    """For every bone both have: the 4x4 table that carries a point of our skin to where the mannequin's bone wants it."""
    made, ways = {}, trunk_ways(ours, theirs)
    for bone, theirs_here in theirs.items():
        if bone in ways:
            table = np.eye(4)
            table[:3, :3] = theirs_here[:3, :3] @ ours[bone][:3, :3].T
            table[:3, 3] = ours[bone][:3, 3] + ways[bone] - table[:3, :3] @ ours[bone][:3, 3]
            made[bone] = table
        elif bone in ours:
            long = np.diag([stretch.get(bone, 1.0), 1.0, 1.0, 1.0])
            made[bone] = theirs_here @ long @ np.linalg.inv(ours[bone])
    return made


def folded(names: list, parents: dict, kept) -> dict:
    """{a bone's name: the kept bone that takes its weights}: itself, or the nearest bone above it that is kept."""
    found = {}
    for name in names:
        bone, seen = name, 0
        while bone is not None and bone not in kept and seen < 1000:
            bone, seen = parents.get(bone), seen + 1
        if bone is None:
            raise ValueError(f"no bone above {name} is one of the mannequin's")
        found[name] = bone
    return found


def weights_onto(bones: np.ndarray, shares: np.ndarray, names: list, onto: dict, order: list, most: int) -> tuple[np.ndarray, np.ndarray]:
    """Weights given as (points, slots) of bone numbers and shares, moved onto the kept bones, the `most` largest kept, their sum 1.

    `names` are the bones the numbers mean, `onto` is `folded`'s answer, `order` the kept bones in the order of the answer's numbers.
    """
    number = {name: index for index, name in enumerate(order)}
    target = np.array([number[onto[name]] for name in names])
    dense = np.zeros((len(bones), len(order)))
    np.add.at(dense, (np.repeat(np.arange(len(bones)), bones.shape[1]), target[bones].ravel()), shares.ravel())
    best = np.argsort(-dense, axis=1)[:, :most]
    kept = np.take_along_axis(dense, best, axis=1)
    total = kept.sum(axis=1, keepdims=True)
    if (total <= 0).any():
        raise ValueError(f"{int((total <= 0).sum())} points have no weight at all")
    return best, kept / total


def skinned(points: np.ndarray, normals: np.ndarray | None, bones: np.ndarray, shares: np.ndarray, tables: np.ndarray):
    """Points (and directions that stand on the skin) carried by their bones' tables: `tables` is (bones, 4, 4)."""
    there = np.einsum("pkij,pj->pki", tables[bones][:, :, :3, :3], points) + tables[bones][:, :, :3, 3]
    moved = (there * shares[:, :, None]).sum(axis=1)
    if normals is None:
        return moved, None
    upright = np.linalg.inv(tables[:, :3, :3]).transpose(0, 2, 1)       # what a stretch does to a direction standing on the skin
    turned = (np.einsum("pkij,pj->pki", upright[bones], normals) * shares[:, :, None]).sum(axis=1)
    return moved, turned / np.maximum(np.linalg.norm(turned, axis=1, keepdims=True), 1e-12)


def facing(points: np.ndarray, normals: np.ndarray, corners: np.ndarray) -> np.ndarray:
    """For each triangle the cosine between its face and the directions that stand on the skin at its corners: under 0 it faces away from them.
    A triangle without a surface (`slivers_flat` makes them) faces nowhere: 0, whatever the last digits of its corners say."""
    a, b, c = (points[corners[:, number]] for number in range(3))
    face, stands = np.cross(b - a, c - a), normals[corners].sum(axis=1)
    size = np.linalg.norm(face, axis=1)
    return np.where(size < 1e-8, 0.0, np.einsum("ij,ij->i", face, stands) / np.maximum(size * np.linalg.norm(stands, axis=1), 1e-12))


def point_normals(points: np.ndarray, corners: np.ndarray) -> np.ndarray:
    """The direction that stands on the skin at each point, from the triangles round it, the larger counting more. For skin that was relaxed:
    the directions it brought along belong to where it lay before."""
    a, b, c = (points[corners[:, number]] for number in range(3))
    total = np.zeros_like(points)
    np.add.at(total, corners.ravel(), np.repeat(np.cross(b - a, c - a), 3, axis=0))
    return total / np.maximum(np.linalg.norm(total, axis=1, keepdims=True), 1e-12)


def turned_over(points: np.ndarray, normals: np.ndarray, corners: np.ndarray, was: np.ndarray, normals_was: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """(which triangles the move has turned over, which it only tipped over their edge): true or false for each triangle.

    Turned over: it faces away from its corners' directions now, did not before, and swung by more than SWUNG to get there. A cap of a
    finger's tip at the farthest level stands nearly edge-on to its own corners' directions before anything moves; a few degrees tip it
    over, and nothing of it is seen. Those are counted apart and never hidden.
    """
    now, before = facing(points, normals, corners), facing(was, normals_was, corners)
    away = (now < 0) & (before >= 0)
    return away & (before - now > SWUNG), away & (before - now <= SWUNG)


def girth(points: np.ndarray, corners: np.ndarray, at, along, within: float | None = None) -> float:
    """How far it is round the skin where a flat cut through `at`, square to `along`, meets it; `within` cm of `at` only."""
    at, along = np.asarray(at, dtype=float), np.asarray(along, dtype=float)
    along = along / np.linalg.norm(along)
    high = (points - at) @ along
    sides = high[corners]
    cut = corners[(sides.min(axis=1) < 0) & (sides.max(axis=1) >= 0)]
    total = 0.0
    for triangle in cut:
        ends = []
        for first, second in ((0, 1), (1, 2), (2, 0)):
            a, b = high[triangle[first]], high[triangle[second]]
            if (a < 0) != (b < 0):
                ends.append(points[triangle[first]] + (points[triangle[second]] - points[triangle[first]]) * (a / (a - b)))
        if len(ends) == 2 and (within is None or np.linalg.norm((ends[0] + ends[1]) / 2 - at) <= within):
            total += float(np.linalg.norm(ends[0] - ends[1]))
    return total


def apart(first: np.ndarray, second: np.ndarray) -> tuple[float, float]:
    """Two bones' tables: how far apart they are in cm, and by how many degrees they are turned against each other."""
    a = first[:3, :3] / np.linalg.norm(first[:3, :3], axis=0)
    b = second[:3, :3] / np.linalg.norm(second[:3, :3], axis=0)
    cosine = (np.trace(a.T @ b) - 1.0) / 2.0
    return float(np.linalg.norm(first[:3, 3] - second[:3, 3])), float(np.degrees(np.arccos(min(1.0, max(-1.0, cosine)))))


def joined(parts: list) -> dict:
    """Several meshes as one: their points one after the other, and every triangle still on its own points. A hairstyle's cards of one
    level come as one mesh for each of its groups; what only some of them have (a second place in the picture) the whole does not have."""
    starts = np.cumsum([0, *(len(part["points"]) for part in parts)])
    whole = {**parts[0], "corners": np.concatenate([part["corners"] + start for part, start in zip(parts, starts[:-1], strict=True)])}
    for key in ("points", "normals", "uv", "slot"):
        whole[key] = np.concatenate([part[key] for part in parts])
    whole["uv2"] = None if any(part.get("uv2") is None for part in parts) else np.concatenate([part["uv2"] for part in parts])
    whole["was"] = whole["points"].copy()
    return whole


def carried(points: np.ndarray, near: np.ndarray, how_far: np.ndarray, before: np.ndarray, after: np.ndarray) -> np.ndarray:
    """Hair that was made on one head, carried to another head of the same points.

    For each point of the hair: `near` are the head's points nearest to it and `how_far` their distances. It moves the way
    those points moved, the nearer ones counting more.
    """
    counts = 1.0 / np.maximum(how_far, 1e-4) ** 2
    counts /= counts.sum(axis=1, keepdims=True)
    return points + ((after - before)[near] * counts[:, :, None]).sum(axis=1)
