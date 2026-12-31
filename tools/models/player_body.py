"""The body the player's armour is made on, and the places on it that the pieces are measured from.

The body is the Blender Studio's human base mesh ("All provided assets are public domain under the CC0 license"), read
from the bundle outside the repository; it never goes into git. `landmarks` reads its places off ANY body that stands
upright with its arms away from the trunk, so the same pieces can be laid on another build or on another body. All in
centimetres, the middle at X = 0, the front at -Y, the feet at Z = 0; the body's left arm is at +X.
"""

from __future__ import annotations

import numpy as np

BUNDLE = "C:/anatomy/human_base_meshes/files/human-base-meshes-bundle-v1.4.1/human_base_meshes_bundle.blend"
BODIES = {"male": "GEO-body_male_realistic", "female": "GEO-body_female_realistic"}


def read(sex: str = "male", bundle: str = BUNDLE):
    """The body's corners and faces, before Blender's finer levels: (corners in cm, faces as lists of corner numbers)."""
    import bpy

    with bpy.data.libraries.load(bundle, link=False) as (source, target):
        target.objects = [name for name in source.objects if name == BODIES[sex]]
    body = target.objects[0]
    corners = np.array([body.matrix_world @ v.co for v in body.data.vertices], dtype=float) * 100.0
    faces = [list(p.vertices) for p in body.data.polygons]
    bpy.data.objects.remove(body)
    return stood(corners), faces


def stood(corners):
    """A body's corners as every script here expects them: the middle at X = 0, the feet at Z = 0, the front at -Y."""
    corners = np.array(corners, dtype=float)
    corners[:, 0] -= 0.5 * (corners[:, 0].min() + corners[:, 0].max())
    corners[:, 2] -= corners[:, 2].min()
    middle = corners[np.abs(corners[:, 2] - 0.55 * corners[:, 2].max()) < 5.0]
    corners[:, 1] -= 0.5 * (middle[:, 1].min() + middle[:, 1].max())
    toes, shins = corners[corners[:, 2] < 3.0], corners[(corners[:, 2] > 12.0) & (corners[:, 2] < 25.0)]
    if toes[:, 1].mean() > shins[:, 1].mean():      # the feet point to +Y: turn the front to -Y
        corners[:, :2] *= -1.0
    return corners


def read_file(path, key: str = ""):
    """One of the player's bodies from its FBX file (`player_bodies.py` on the branch feat/player-body writes them;
    they are Epic's MetaHuman files and never go into git): (corners in cm, faces, each face's material's name, where
    each joint of its skeleton lies). Nothing of the file is left in the scene. The six stand on the same joints, so
    nothing is moved to a middle of the body's own as `stood` does: the corners keep the skeleton's places, turned only
    so that the front is at -Y and the left arm at +X. `key` names a morph target of the file (`Weight_Low` ...): the corners
    are then that end's, where the file holds it."""
    import bpy

    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    new = [thing for thing in bpy.data.objects if thing not in before]
    corners, faces, kinds, joints, count = [], [], [], {}, 0
    for thing in new:
        if thing.type == "ARMATURE":
            joints.update({bone.name: np.array(thing.matrix_world @ bone.head_local, dtype=float) * 100.0 for bone in thing.data.bones})
        if thing.type != "MESH":
            continue
        keys = thing.data.shape_keys.key_blocks if thing.data.shape_keys else {}
        own = [point.co for point in keys[key].data] if key in keys else [v.co for v in thing.data.vertices]
        corners.append(np.array([thing.matrix_world @ co for co in own], dtype=float) * 100.0)
        names = [slot.material.name if slot.material else "" for slot in thing.material_slots] or [""]
        for p in thing.data.polygons:
            faces.append([i + count for i in p.vertices])
            kinds.append(names[p.material_index])
        count += len(thing.data.vertices)
    for thing in new:
        bpy.data.objects.remove(thing)
    corners = np.vstack(corners)
    tall = float(np.ptp(corners[:, 2]))
    unit_ = 0.01 if tall > 1000.0 else 100.0 if tall < 10.0 else 1.0      # a scene that counts in centimetres reads the file a hundred times larger
    corners, joints = corners * unit_, {name: at * unit_ for name, at in joints.items()}
    toes, shins = corners[corners[:, 2] < 3.0], corners[(corners[:, 2] > 12.0) & (corners[:, 2] < 25.0)]
    if toes[:, 1].mean() > shins[:, 1].mean():      # the feet point to +Y: turn the front to -Y
        corners[:, :2] *= -1.0
        joints = {name: at * np.array((-1.0, -1.0, 1.0)) for name, at in joints.items()}
    return corners, faces, kinds, joints


def cutter(corners, faces):
    """Answers the points where the body's edges cross a plane `across . p = at`: a true section, however coarse the mesh."""
    edges = np.array(sorted({(min(a, b), max(a, b)) for f in faces for a, b in zip(f, f[1:] + f[:1], strict=True)}))
    a, b = corners[edges[:, 0]], corners[edges[:, 1]]

    def cut(across, at):
        da, db = a @ across - at, b @ across - at
        hit = (da * db < 0)
        share = (da[hit] / (da[hit] - db[hit]))[:, None]
        return a[hit] + (b[hit] - a[hit]) * share

    return cut


def spanner(corners, faces):
    """Answers the stretches of X the body covers at a height: every face the plane cuts covers one, so a gap is a true gap."""
    low = np.array([corners[f, 2].min() for f in faces])
    high = np.array([corners[f, 2].max() for f in faces])

    def spans(z):
        pieces = []
        for n in np.where((low < z) & (high > z))[0]:
            points = corners[faces[n]]
            xs = [a[0] + (b[0] - a[0]) * (z - a[2]) / (b[2] - a[2])
                  for a, b in zip(points, np.roll(points, -1, axis=0), strict=True) if (a[2] - z) * (b[2] - z) < 0]
            if len(xs) >= 2:
                pieces.append((min(xs), max(xs)))
        joined = []
        for a, b in sorted(pieces):
            if joined and a <= joined[-1][1] + 0.05:
                joined[-1][1] = max(joined[-1][1], b)
            else:
                joined.append([a, b])
        return joined

    return spans


def caster(corners, faces, above: float = -1e9):
    """Answers how far lines from points inside the body go before they leave it: `cast(origins, ways, limits)` gives for
    each line the FIRST place it meets the body's surface, or with `farthest` the last one within its limit (nan where it
    meets none). Only the faces that reach above the height `above` are asked."""
    tris = np.array([(f[0], f[k], f[k + 1]) for f in faces for k in range(1, len(f) - 1)])
    tris = tris[corners[tris, 2].max(axis=1) > above]
    v0, e1, e2 = corners[tris[:, 0]], corners[tris[:, 1]] - corners[tris[:, 0]], corners[tris[:, 2]] - corners[tris[:, 0]]

    def cast(origins, ways, limits, farthest=False):
        origins, ways = np.asarray(origins, dtype=float), np.asarray(ways, dtype=float)
        limits = np.broadcast_to(np.asarray(limits, dtype=float), (len(origins),))
        found = np.full(len(origins), np.nan)
        for start in range(0, len(origins), 16):
            o, d, far = origins[start:start + 16], ways[start:start + 16], limits[start:start + 16]
            h = np.cross(d[:, None, :], e2[None])
            det = (e1[None] * h).sum(-1)
            inv = 1.0 / np.where(np.abs(det) < 1e-12, np.inf, det)
            s = o[:, None, :] - v0[None]
            u = (s * h).sum(-1) * inv
            q = np.cross(s, e1[None])
            v, t = (q * d[:, None, :]).sum(-1) * inv, (q * e2[None]).sum(-1) * inv
            met = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 1e-6) & (t < far[:, None])
            best = np.where(met, t, -np.inf).max(axis=1) if farthest else np.where(met, t, np.inf).min(axis=1)
            found[start:start + 16] = np.where(np.isfinite(best), best, np.nan)
        return found

    return cast


#: THE MAIL'S PLACES. The sleeve: the upper arm's reach from its own line (shoulder joint to elbow) at these shares of that
#: line, in this many directions round it (the first away from the trunk, then towards the front). The mantle: the body's
#: reach from a point on the neck's line at the armpit's height, in this many directions round (the first at the BACK,
#: then round by the body's right, `mantle_ways`) at these degrees down from straight up.
SLEEVE_SHARES, SLEEVE_TURNS = np.linspace(0.16, 1.0, 22), 24
MANTLE_TURNS, MANTLE_FALLS = 48, np.arange(14.0, 104.1, 5.0)
ARM_FAR = 13.0        # what lies further than this from the upper arm's line is not the arm


def arm_frame(joint, elbow):
    """The upper arm's own directions: (along it, away from the trunk, the third: to the front on the left arm)."""
    along = np.asarray(elbow, dtype=float) - np.asarray(joint, dtype=float)
    along = along / np.linalg.norm(along)
    away = np.array((1.0, 0.0, 0.0)) - along * along[0]
    away = away / np.linalg.norm(away)
    return along, away, np.cross(along, away)


def mantle_ways():
    """The mantle's directions as [turns, falls, 3]: turn 0 looks to the back, a quarter on to the body's right."""
    turn = np.pi + 2 * np.pi * np.arange(MANTLE_TURNS) / MANTLE_TURNS
    fall = np.radians(MANTLE_FALLS)
    flat = np.stack((np.sin(turn), -np.cos(turn), np.zeros(MANTLE_TURNS)), -1)
    return flat[:, None, :] * np.sin(fall)[None, :, None] + np.array((0.0, 0.0, 1.0)) * np.cos(fall)[None, :, None]


def mantle_pivot(m):
    return np.array((0.0, 0.5 * (m["neck_low_front"] + m["neck_low_back"]), m["armpit"]))



WAIST_OVER = 4.0      # on a body with a skeleton the waist line lies this far over the joint spine_03, cm: the same height on every build
CROTCH_UNDER = 10.5   # and its crotch this far under the hip joints: heavy thighs touch, so the body's own gap begins lower
CUFF_LONG = 13.0      # the forearm's line lies this far above the wrist's joint, the shin's line this far under the knee's
SHIN_UNDER = 12.0
FINGERS = ("index", "middle", "ring", "pinky")
#: a finger is read round its back AND ITS TWO SIDES (104 degrees to each, every 26): a plate covers its back to 78 degrees, and on
#: the hand's two outer fingers it comes round the outer side as well. The hand's back alone.
FINGER_TURNS, HAND_TURNS = np.radians(np.linspace(-104.0, 104.0, 9)), np.radians(np.linspace(-80.0, 80.0, 15))
ROOM = 1.2            # further than this beside a limb nothing is looked for, cm
THUMB_BACK = 0.35     # a thumb's back looks across the hand, away from the fingers, and by this share the way the hand's back does
KEPT_JOINTS = ("pelvis", "spine_03", "spine_05", "neck_01", "head", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l")


def unit(a):
    return a / np.linalg.norm(a)


def line_round(cast, at, normal, first, count: int, far: float) -> dict:
    """One fitting line: the body's outline in the plane through `at` across `normal`, as its reach from `at` in `count`
    directions (the first is `first`, then turning about the normal), and its girth over the body, cm."""
    at, normal, first = np.asarray(at, dtype=float), unit(np.asarray(normal, dtype=float)), np.asarray(first, dtype=float)
    first = unit(first - normal * (first @ normal))
    second = np.cross(normal, first)
    turns = 2 * np.pi * np.arange(count) / count
    ways = first[None, :] * np.cos(turns)[:, None] + second[None, :] * np.sin(turns)[:, None]
    reach = cast(np.tile(at, (count, 1)), ways, far)
    points = (ways * reach[:, None])[np.isfinite(reach)]
    girth = float(np.linalg.norm(np.roll(points, -1, axis=0) - points, axis=1).sum()) if len(points) > 2 else float("nan")
    return {"place": at, "normal": normal, "first": first, "outline": reach, "girth": round(girth, 2)}


def plain(value):
    """Places as JSON can hold them: arrays as lists, a number that is not one as null."""
    if isinstance(value, dict):
        return {name: plain(inner) for name, inner in value.items()}
    if isinstance(value, np.ndarray):
        return [plain(inner) for inner in value.tolist()] if value.ndim else plain(value.item())
    if isinstance(value, (list, tuple)):
        return [plain(inner) for inner in value]
    if isinstance(value, (float, np.floating)):
        return None if not np.isfinite(value) else float(value)
    return value


def places_of(value, top=True):
    """What `plain` wrote, as the scripts use it: lists as arrays (null is nan), a dict of places stays one."""
    if isinstance(value, dict):
        return {name: places_of(inner, False) for name, inner in value.items()}
    if isinstance(value, list):
        return np.array(value, dtype=float)
    return value


def reach_round(cast, origins, back, beside, turns, far: float):
    """How far the skin lies from points inside a limb, in directions round it: [points, turns]; and how much room there
    is outside it before the next thing (another finger, the thumb), `ROOM` at most. `back` and `beside` are one pair for
    all points or one for each; turn 0 looks along `back`. Where a line finds no skin, or finds another limb beside
    this one, the reach is that of the nearest turn that found this limb's."""
    origins = np.asarray(origins, dtype=float)
    back, beside = np.broadcast_to(back, origins.shape), np.broadcast_to(beside, origins.shape)
    ways = back[:, None, :] * np.cos(turns)[None, :, None] + beside[:, None, :] * np.sin(turns)[None, :, None]
    reach = cast(np.repeat(origins, len(turns), axis=0), ways.reshape(-1, 3), far).reshape(len(origins), len(turns))
    middle = len(turns) // 2
    for row in reach:
        known = np.isfinite(row) & (row <= 1.7 * (row[middle] if np.isfinite(row[middle]) else np.nanmin(row)))
        row[:] = np.interp(np.arange(len(row)), np.where(known)[0], row[known]) if known.any() else far
    beyond = cast((np.repeat(origins, len(turns), axis=0) + ways.reshape(-1, 3) * (reach.reshape(-1, 1) + 0.03)), ways.reshape(-1, 3), ROOM)
    return reach, np.where(np.isfinite(beyond), beyond, ROOM).reshape(reach.shape)


def centred(cast, places, back, beside, thick: float = 3.2):
    """Places on a finger's bone moved to THE MIDDLE OF THE FINGER AS ITS SKIN HAS IT, and by how much: a joint may lie
    well off it (a heavy hand's lie under the skin of one side), and what is measured from there is a finger of two
    unlike halves. Across the finger and from its back to its inner side, each place goes to the middle between the
    skin on its two sides; where a line runs on into the hand or finds nothing (more than `thick` cm from skin to
    skin), the place moves as the nearest one does that found its finger."""
    places = np.array(places, dtype=float)
    first = places.copy()
    for _ in range(3):
        for way in (beside, back):
            ways = np.broadcast_to(way, places.shape)
            out, other = cast(places, ways, thick), cast(places, -ways, thick)
            good = np.isfinite(out) & np.isfinite(other) & (out + other < thick)
            if good.any():
                places += way * np.interp(np.arange(len(places)), np.where(good)[0], 0.5 * (out - other)[good])[:, None]
    return places, places - first


def hand_places(cast, corners, joints) -> dict:
    """The left hand of a body with a skeleton, for what is worn on it: the back of the hand from the wrist to the
    knuckles (`hand_axis`: the wrist, the hand's direction, its back's; `hand_stations` along it; `hand_reach`
    [stations, turns]), and each finger's three bones (`finger_axis` [finger, bone, its two ends], `finger_back`,
    `finger_reach` [finger, bone, 4 places along it, turns], read from the finger's middle, which lies `finger_centre`
    [finger, bone, 4 places, 3] beside those places on the bone), and the thumb's two free bones in the same way."""
    wrist = np.asarray(joints["hand_l"], dtype=float)
    knuckles = np.array([joints[f"{finger}_01_l"] for finger in FINGERS], dtype=float)
    along = unit(knuckles.mean(axis=0) - wrist)
    flat = unit(np.cross(knuckles[0] - wrist, knuckles[3] - wrist))
    back = flat * (-1.0 if (np.asarray(joints["thumb_03_l"]) - wrist) @ flat > 0 else 1.0)       # the thumb hangs on the palm's side
    back = unit(back - along * (back @ along))
    beside = np.cross(along, back)
    stations = np.linspace(-1.2, float(((knuckles - wrist) @ along).mean()) + 0.3, 6)
    found = {"hand_axis": np.array((wrist, along, back)), "hand_stations": stations}
    found["hand_reach"], found["hand_room"] = reach_round(cast, wrist + along * stations[:, None], back, beside, HAND_TURNS, 8.0)
    ends = np.array([joints[f"{finger}_03_l"] for finger in (*FINGERS, "thumb")], dtype=float)
    axis, backs, reach = np.zeros((4, 3, 2, 3)), np.zeros((4, 3, 3)), np.zeros((4, 3, 4, len(FINGER_TURNS)))
    room, centre = np.zeros_like(reach), np.zeros((4, 3, 4, 3))
    for number, finger in enumerate(FINGERS):
        one, two, three = (np.asarray(joints[f"{finger}_0{k}_l"], dtype=float) for k in (1, 2, 3))
        near = corners[(np.linalg.norm(corners - three, axis=1) < 3.4) & (np.linalg.norm(corners[:, None, :] - ends[None], axis=2).argmin(axis=1) == number)]
        tip = near[np.linalg.norm(near - two, axis=1).argmax()]
        tip = tip - unit(tip - three) * 0.35                                                    # inside the finger's end
        for bone, (a, b) in enumerate(((one, two), (two, three), (three, tip))):
            way = unit(b - a)
            long = float(np.linalg.norm(b - a))
            axis[number, bone], backs[number, bone] = (a, b), unit(np.cross(beside, way))
            places = a + way * np.array((0.1, 0.5 * long, long - 0.15, long + 0.1))[:, None]
            places, centre[number, bone] = centred(cast, places, backs[number, bone], np.cross(way, backs[number, bone]))
            reach[number, bone], room[number, bone] = reach_round(cast, places, backs[number, bone], np.cross(way, backs[number, bone]), FINGER_TURNS, 2.6)
    found.update(finger_axis=axis, finger_back=backs, finger_reach=reach, finger_room=room, finger_centre=centre)
    # THE THUMB's two free bones, measured as a finger's are (`thumb_axis` [bone, its two ends], `thumb_back`,
    # `thumb_reach` [bone, 4 places, turns], `thumb_room`, `thumb_centre`). Its back is its nail's side: it looks away
    # from the fingers, across the hand, and a little the way the hand's back does
    two, three = (np.asarray(joints[f"thumb_0{k}_l"], dtype=float) for k in (2, 3))
    near = corners[(np.linalg.norm(corners - three, axis=1) < 4.0) & (np.linalg.norm(corners[:, None, :] - ends[None], axis=2).argmin(axis=1) == 4)]
    tip = near[np.linalg.norm(near - two, axis=1).argmax()]
    tip = tip - unit(tip - three) * 0.35
    away = unit(knuckles[0] - knuckles[3]) + back * THUMB_BACK
    axis, backs, reach = np.zeros((2, 2, 3)), np.zeros((2, 3)), np.zeros((2, 4, len(FINGER_TURNS)))
    room, centre = np.zeros_like(reach), np.zeros((2, 4, 3))
    for bone, (a, b) in enumerate(((two, three), (three, tip))):
        way = unit(b - a)
        long = float(np.linalg.norm(b - a))
        axis[bone], backs[bone] = (a, b), unit(away - way * (away @ way))
        places = a + way * np.array((0.1, 0.5 * long, long - 0.15, long + 0.1))[:, None]
        places, centre[bone] = centred(cast, places, backs[bone], np.cross(way, backs[bone]), 3.8)
        reach[bone], room[bone] = reach_round(cast, places, backs[bone], np.cross(way, backs[bone]), FINGER_TURNS, 3.0)
    found.update(thumb_axis=axis, thumb_back=backs, thumb_reach=reach, thumb_room=room, thumb_centre=centre)
    return found


def landmarks(corners, faces, joints=None) -> dict:
    """A body's places. With `joints` (a body on the game's skeleton: name -> place) the arm's places are the skeleton's
    own joints and each part of the arm has its own direction, since such a body stands with its elbows bent; the waist
    lies at one height over the joint spine_03 on every build; and the five fitting lines that every worn piece ends on
    are stated (`lines`: neck, shoulder seat, waist, forearm, shin; each a place, an outline and a girth over the body)."""
    v, cut, spans_at = corners, cutter(corners, faces), spanner(corners, faces)
    up, side = np.array((0.0, 0.0, 1.0)), np.array((1.0, 0.0, 0.0))
    tall = v[:, 2].max()
    marks = {"tall": tall}
    trunk, armpit, arm_points = {}, None, []
    for z in np.arange(0.30 * tall, 0.90 * tall, 0.5):
        spans = spans_at(z)
        inner = next((s for s in spans if s[0] <= 0.0 <= s[1]), None)
        if inner is None:       # between the legs
            marks["crotch"] = z
            continue
        trunk[z] = inner
        if spans[-1] is not inner and z > marks.get("crotch", tall):
            armpit = z
            row = cut(up, z)
            arm_points.append(row[row[:, 0] > inner[1] + 0.05])
    marks["armpit"] = armpit
    half = {z: 0.5 * (b - a) for z, (a, b) in trunk.items()}
    below = [z for z in half if marks["crotch"] + 8 < z < armpit - 6]
    marks["waist"] = min(below, key=lambda z: half[z])
    marks["waist_half"] = half[marks["waist"]]
    hips = [z for z in half if marks["crotch"] + 3 < z < marks["waist"]]
    marks["hip"] = max(hips, key=lambda z: half[z])
    marks["hip_half"] = half[marks["hip"]]
    marks["chest_half"] = half[min(half, key=lambda z: abs(z - (armpit - 3)))]
    marks["trunk_z"] = np.array(sorted(trunk))
    marks["trunk_right"] = np.array([trunk[z][1] for z in sorted(trunk)])
    # THE LEFT ARM: all that hangs outside the trunk below the armpit.
    edge = half[min(half, key=lambda z: abs(z - (armpit - 2)))]
    shoulder_top = cut(side, edge + 1.0)[:, 2].max()
    if joints is not None:
        marks["bones"] = {name: np.asarray(joints[name], dtype=float) for name in KEPT_JOINTS}
        marks["waist"] = min(half, key=lambda z: abs(z - (joints["spine_03"][2] + WAIST_OVER)))
        marks["waist_half"] = half[marks["waist"]]
        marks["crotch"] = float(joints["thigh_l"][2] - CROTCH_UNDER)
        hips = [z for z in half if marks["crotch"] + 3 < z < marks["waist"] - 8]
        marks["hip"] = max(hips, key=lambda z: half[z])
        marks["hip_half"] = half[marks["hip"]]
        joint, elbow, wrist = (np.asarray(joints[name], dtype=float) for name in ("upperarm_l", "lowerarm_l", "hand_l"))
        upper, fore = unit(elbow - joint), unit(wrist - elbow)

        def ring(at, way):
            """The arm's section through a point of its line: (its middle, its mean radius)."""
            points = cut(way, way @ at)
            points = points[np.linalg.norm(np.cross(points - at, way), axis=1) < 11.0]
            middle = points.mean(axis=0)
            return middle, float(np.linalg.norm(points - middle, axis=1).mean())

        long_upper, long_fore = float(np.linalg.norm(elbow - joint)), float(np.linalg.norm(wrist - elbow))
        hand = v[((v - wrist) @ fore > 0.5) & (np.linalg.norm(v - wrist, axis=1) < 24.0) & (v[:, 0] > 0)]
        _, _, turn = np.linalg.svd(hand - hand.mean(axis=0), full_matrices=False)
        along = turn[0] * (1.0 if turn[0] @ fore > 0 else -1.0)             # the hand's own direction
        tip = wrist + along * float(((hand - wrist) @ along).max())
        marks.update({"arm_along": unit(tip - joint), "upper_along": upper, "fore_along": fore, "hand_along": along, "finger_tip": tip,
                      "shoulder": joint, "shoulder_top": shoulder_top, "elbow": elbow, "wrist": wrist,
                      "arm_long": long_upper + long_fore + float((tip - wrist) @ along),
                      "arm_thick": ring(joint + upper * 0.55 * long_upper, upper)[1], "upper_arm_thick": ring(joint + upper * 0.6 * long_upper, upper)[1],
                      "fore_arm_thick": ring(elbow + fore * 0.35 * long_fore, fore)[1], "wrist_thick": ring(wrist - fore * 1.5, fore)[1]})
        hand = hand[(hand - wrist) @ along > 2.0]
    else:
        arm = np.vstack(arm_points)
        centre = arm.mean(axis=0)
        _, _, turn = np.linalg.svd(arm - centre, full_matrices=False)
        along = turn[0] * (1.0 if turn[0][0] > 0 else -1.0)
        reach = (arm - centre) @ along
        tip = centre + along * reach.max()
        marks["arm_along"], marks["finger_tip"] = along, tip

        def ring(at):
            """The arm's section at a distance along its line from the arm's middle: (its middle, its mean radius)."""
            points = cut(along, centre @ along + at)
            points = points[(points[:, 0] > edge * 0.6) & (np.linalg.norm(np.cross(points - centre, along), axis=1) < 14.0)]
            middle = points.mean(axis=0)
            return middle, float(np.linalg.norm(points - middle, axis=1).mean())

        thick = ring(reach.min() + 5.0)[1]
        marks["arm_thick"] = thick
        start = ring(reach.min() + 5.0)[0]
        steps = np.arange(0.0, 30.0, 0.25)
        line = start[None, :] - along[None, :] * steps[:, None]
        joint = line[np.argmin(np.abs(line[:, 2] - (shoulder_top - thick)))]
        marks["shoulder"], marks["shoulder_top"] = joint, shoulder_top
        length = float((tip - joint) @ along)
        marks["arm_long"] = length
        base = float((joint - centre) @ along)
        marks["elbow"] = ring(base + 0.42 * length)[0]
        marks["wrist"], marks["wrist_thick"] = ring(base + 0.75 * length)
        marks["upper_arm_thick"] = ring(base + 0.22 * length)[1]
        marks["fore_arm_thick"] = ring(base + 0.55 * length)[1]
        hand = v[((v - marks["wrist"]) @ along > 2.0) & (v[:, 0] > edge)]
    _, _, flat = np.linalg.svd(hand - hand.mean(axis=0), full_matrices=False)
    outward = unit_z = np.array((0.0, 0.0, 1.0)) - along * along[2]
    marks["hand_back"] = flat[2] * (1.0 if flat[2] @ (outward + np.array((0.0, 0.3, 0.0))) > 0 else -1.0)
    del unit_z
    # THE FOUR FINGERS' BACKS, so that plates can lie ON them: for each quarter of the hand's width, how far the finger
    # stands out towards the back of the hand at twelve places from the knuckles to the tip (nan past its tip)
    back = marks["hand_back"] - along * (marks["hand_back"] @ along)
    back = back / np.linalg.norm(back)
    off = hand - marks["wrist"]
    off = off[np.linalg.norm(np.cross(off, along), axis=1) < 9.0]             # the hand alone: nothing else that hangs beside the trunk
    far_along, across, high = off @ along, off @ np.cross(along, back), off @ back
    long = float((tip - marks["wrist"]) @ along)
    span = across[far_along > 0.7 * long]
    places = np.linspace(0.47 * long, long, 12)
    backs = np.full((4, 12), np.nan)
    for finger in range(4):
        lane = (across >= span.min() + np.ptp(span) * finger / 4) & (across <= span.min() + np.ptp(span) * (finger + 1) / 4)
        for n, place in enumerate(places):
            here = high[lane & (np.abs(far_along - place) < 0.5 * (places[1] - places[0]) + 0.3)]
            if len(here) >= 2:
                backs[finger, n] = here.max()
    marks["finger_backs"], marks["finger_at"], marks["finger_span"] = backs, places, np.array((span.min(), span.max()))
    # THE NECK AND THE HEAD
    widths = {}
    for z in np.arange(shoulder_top + 1.0, tall - 9.0, 0.5):
        row = cut(up, z)
        row = row[np.abs(row[:, 0]) < 12.0]
        if len(row) > 6:
            widths[z] = (row[:, 0].max() - row[:, 0].min(), row[:, 1].min(), row[:, 1].max())
    marks["neck"] = min(widths, key=lambda z: widths[z][0])
    marks["neck_half"] = 0.5 * widths[marks["neck"]][0]
    marks["neck_front"], marks["neck_back"] = widths[marks["neck"]][1:]
    head = v[v[:, 2] > marks["neck"] + 3.0]
    marks["head_low"], marks["head_high"] = head.min(axis=0), head.max(axis=0)
    # THE TRUNK'S FRONT AND BACK at the heights the plates need
    for name, z in (("chest", armpit - 4.0), ("under_chest", 0.5 * (armpit + marks["waist"])), ("waist", marks["waist"]),
                    ("hip", marks["hip"]), ("collar", shoulder_top - 3.0), ("pec", armpit + 0.35 * (shoulder_top - armpit))):
        row = cut(up, z)
        row = row[np.abs(row[:, 0]) < 0.68 * marks["chest_half"]]
        marks[f"{name}_front"], marks[f"{name}_back"] = row[:, 1].min(), row[:, 1].max()
    row = cut(up, shoulder_top + 2.5)
    row = row[np.abs(row[:, 0]) < 9.0]
    marks["neck_low_half"], marks["neck_low_front"], marks["neck_low_back"] = 0.5 * (row[:, 0].max() - row[:, 0].min()), row[:, 1].min(), row[:, 1].max()
    for name, z in (("knee", 0.52 * marks["crotch"]), ("thigh", marks["crotch"] - 6.0), ("ankle", 0.09 * marks["crotch"] + 3.0)):
        row = cut(up, z)
        row = row[row[:, 0] > 0]
        marks[name] = np.array((row[:, 0].mean(), row[:, 1].mean(), z))
        marks[f"{name}_thick"] = 0.5 * (row[:, 0].max() - row[:, 0].min())
    # THE MAIL: what a sleeve round the upper arm and a mantle over the shoulders lie on
    cast = caster(corners, faces, above=marks["elbow"][2] - 12.0)
    arm_along, away, fore = arm_frame(marks["shoulder"], marks["elbow"])
    long = float(np.linalg.norm(marks["elbow"] - marks["shoulder"]))
    turns = 2 * np.pi * np.arange(SLEEVE_TURNS) / SLEEVE_TURNS
    ways = away[None, :] * np.cos(turns)[:, None] + fore[None, :] * np.sin(turns)[:, None]
    origins = marks["shoulder"][None, None, :] + arm_along[None, None, :] * (SLEEVE_SHARES * long)[:, None, None] + np.zeros((1, SLEEVE_TURNS, 1))
    reach = cast(origins.reshape(-1, 3), np.tile(ways, (len(SLEEVE_SHARES), 1)), ARM_FAR).reshape(len(SLEEVE_SHARES), SLEEVE_TURNS)
    marks["sleeve_reach"] = reach                     # nan where the line runs on into the trunk: above the armpit, on the inner side
    pivot, falls = mantle_pivot(marks), np.radians(MANTLE_FALLS)
    limits = np.minimum(45.0, (shoulder_top + 4.0 - pivot[2]) / np.maximum(np.cos(falls), 0.05))      # nothing above the neck's base: not the chin
    marks["mantle_reach"] = cast(np.tile(pivot, (MANTLE_TURNS * len(falls), 1)), mantle_ways().reshape(-1, 3), np.tile(limits, MANTLE_TURNS),
                                 farthest=True).reshape(MANTLE_TURNS, len(falls))
    # THE FITTING LINES every worn piece ends on: place, outline, girth over the body
    front, whole = np.array((0.0, -1.0, 0.0)), caster(corners, faces)
    free = int(np.argmax(np.isfinite(reach).all(axis=1)))                  # where the arm has come free of the trunk all the way round
    marks["lines"] = {
        "neck": line_round(cast, (0.0, pivot[1], shoulder_top + 2.5 if joints is None else joints["neck_01"][2] + 2.0), up, front, 48, 25.0),
        "shoulder seat": line_round(cast, marks["shoulder"] + arm_along * SLEEVE_SHARES[free] * long, arm_along, away, 24, ARM_FAR),
        "waist": line_round(whole, (0.0, 0.5 * (marks["waist_front"] + marks["waist_back"]), marks["waist"]), up, front, 48, 45.0)}
    if joints is not None:
        fore = marks["fore_along"]
        marks["lines"]["forearm"] = line_round(whole, marks["wrist"] - fore * CUFF_LONG, fore, away, 24, 10.0)
        knee, foot = marks["bones"]["calf_l"], marks["bones"]["foot_l"]
        marks["lines"]["shin"] = line_round(whole, knee + unit(foot - knee) * SHIN_UNDER, foot - knee, front, 24, 12.0)
        marks.update(hand_places(whole, corners, joints))
        marks["wrist_far"] = float(np.nanmax(line_round(whole, marks["wrist"] - fore * 0.4, fore, away, 24, 8.0)["outline"]))      # the wrist's widest, where a cuff ends
    return marks


if __name__ == "__main__":
    import sys

    for sex in sys.argv[sys.argv.index("--") + 1 :] or ["male"]:
        corners, faces = read(sex)
        print(f"BODY {sex}: {len(corners)} corners, {len(faces)} faces, x {corners[:, 0].min():.1f}..{corners[:, 0].max():.1f}, "
              f"y {corners[:, 1].min():.1f}..{corners[:, 1].max():.1f}")
        for name, value in landmarks(corners, faces).items():
            if np.size(value) <= 12:
                print(f"  {name}: {np.round(value, 1)}")
