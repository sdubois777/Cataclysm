"""Two dried arms of the dead that reach out of the floor: one with its fingers spread, one with its hand closed round something as thick as a leg.

The bones are real ones (`human_bones.npz`), laid from joint to joint. A skin is drawn over them that has dried: it hangs from bone to bone, sinks between them and
shows every sinew. That fine shape is thinned to a light one and photographed onto it (`photograph`, in Blender). Lengths are centimetres, z is up, the floor is at 0.
"""

from __future__ import annotations

import functools

import numpy as np
from dead_bones import FINGERS, frame, laid, read, unit
from field import Ball, Cone, Field, Tube, noise, ridges

STEP = 0.24
#: At most so many triangles an arm: sixty can stand at once.
MOST = 900
#: They are drawn a little larger than life, as all bones of Death's things, so that a hand is read as one from 8 m.
LARGER = 1.15
#: Half as wide as the gap in the closed fist, before `LARGER`: 11 cm across in the file.
HELD = 5.5 / LARGER
#: Where each arm ends below, before `LARGER`, and how high the floor or the earth on it reaches.
END, EARTH = {"spread": -25 / LARGER, "closed": -45 / LARGER}, {"spread": 0.0, "closed": -36.0}
#: How long the bones of each finger are, from the knuckle on, and how far the knuckles lie from the wrist along the hand and across it.
LONG = {"index": (3.9, 2.4, 1.9), "middle": (4.3, 2.8, 1.9), "ring": (4.1, 2.8, 1.9), "little": (3.1, 2.1, 1.6)}
KNUCKLE = {"index": (8.6, -2.6), "middle": (8.6, 0.0), "ring": (8.0, 2.1), "little": (7.1, 3.9)}


def spun(v, axis, degrees):
    a, axis = np.radians(degrees), unit(axis)
    return v * np.cos(a) + np.cross(axis, v) * np.sin(a) + axis * (axis @ v) * (1 - np.cos(a))


def spread():
    """The right arm, straight up, its palm to the front (+x), every finger bent by another amount. It comes through the floor at nought, 75 cm of it stand above."""
    elbow = np.array((-1.6, 0.9, 20.9))
    wrist = elbow + 26 * unit((0.16, -0.10, 1.0))
    along, palm = unit((0.02, 0.16, 1.0)), np.array((1.0, 0.1, 0))
    palm = unit(palm - along * (palm @ along))
    over = np.cross(palm, along)
    joints = {"shoulder": elbow - 30 * unit(elbow), "elbow": elbow, "wrist": wrist}
    bent = {"index": (-22, (-2, 28, 20)), "middle": (-6, (-14, 20, 26)), "ring": (9, (8, 40, 28)), "little": (28, (0, 30, 24))}
    for finger, (aside, folds) in bent.items():
        far, wide = KNUCKLE[finger]
        at = wrist + along * far + over * wide
        way, hinge = spun(along, palm, aside), spun(over, palm, aside)
        joints[finger] = [at]
        for long, fold in zip(LONG[finger], folds, strict=True):
            # A FOLD GOES toward the palm.
            way = spun(way, np.cross(way, palm), fold) if fold >= 0 else spun(way, np.cross(palm, way), -fold)
            at = at + way * long
            joints[finger].append(at)
        assert abs(hinge @ palm) < 1e-6
    base = wrist + along * 1.2 - over * 2.4 + palm * 1.1
    one = base + 4.4 * unit(along * 0.50 - over * 0.85 + palm * 0.30)
    two = one + 3.2 * unit(along * 0.72 - over * 0.62 + palm * 0.42)
    joints["thumb"] = [base, one, two, two + 2.6 * unit(along * 0.95 - over * 0.20 + palm * 0.35)]
    return "r", joints, over


def closed():
    """The left arm, its hand closed round a leg that goes up through nought. The forearm goes from there back and down, to about (-35, 0, -45)."""
    def round_it(degrees, high, off):
        a = np.radians(degrees)
        return np.array((np.cos(a) * (HELD + off), np.sin(a) * (HELD + off), high))

    # THE HAND CLIMBS a little round the leg, so that the wrist need not bend further than a wrist can.
    climbs = 0.40
    wrist = round_it(128, -3.0, 2.9)
    elbow = wrist - 26 * unit((0.56, 0.36, 0.74))
    joints = {"shoulder": elbow + 30 * unit(np.array((-35.0, 0, -45.0)) / LARGER - elbow), "elbow": elbow, "wrist": wrist}

    def next_one(at, angle, long, high, off):
        # AS FAR ROUND as the bone is long, though its ends lie at other heights.
        turns = angle - np.linspace(0, 110, 2201)
        ends = np.array([round_it(turn, high, off) for turn in turns])
        best = np.abs(np.linalg.norm(ends - at, axis=1) - long).argmin()
        return turns[best], ends[best]

    for n, finger in enumerate(FINGERS):
        far, wide = KNUCKLE[finger]
        high = wrist[2] - wide * 0.96 + far * climbs + 0.3 * (n % 2)
        angle, at = next_one(wrist, 128, np.hypot(far, wide), high, 1.95)
        joints[finger] = [at]
        for k, long in enumerate(LONG[finger]):
            high += (0.28, 0.20, -0.10, -0.25)[n] * long * 0.5
            angle, at = next_one(at, angle, long, high, (1.45, 1.10, 0.85)[k])
            joints[finger].append(at)
    # THE THUMB goes round the other side and closes over the first finger's end.
    joints["thumb"] = [round_it(138, wrist[2] + 2.0, 2.4)]
    angle, at = 138, joints["thumb"][0]
    for long, high, off in ((4.4, 3.4, 1.8), (3.2, 4.2, 1.35), (2.6, 4.0, 0.95)):
        turns = angle + np.linspace(0, 110, 2201)
        ends = np.array([round_it(turn, high, off) for turn in turns])
        best = np.abs(np.linalg.norm(ends - at, axis=1) - long).argmin()
        angle, at = turns[best], ends[best]
        joints["thumb"].append(at)
    way = unit(joints["middle"][0] - wrist)
    over = np.array((0.0, 0.0, -1.0))
    return "l", joints, unit(over - way * (over @ way))


POSES = {"spread": spread, "closed": closed}


def bones(side, joints, over):
    """The real bones of an arm at these joints: name, corners and faces."""
    read_, out = read(), {}
    at = lambda name: read_[f"{name}.{side}"][2]  # noqa: E731
    shoulder, elbow, wrist = at("arm_humerus"), at("arm_ulna"), at("hand_center")
    knobs = read_[f"arm_humerus.{side}"][0]
    knobs = knobs[(knobs - shoulder) @ unit(elbow - shoulder) > 0.88 * np.linalg.norm(elbow - shoulder)]
    flat = knobs - knobs.mean(0)
    flat = flat - np.outer(flat @ unit(elbow - shoulder), unit(elbow - shoulder))
    hinge_was, hinge = np.linalg.svd(flat, full_matrices=False)[2][0], np.cross(joints["elbow"] - joints["shoulder"], joints["wrist"] - joints["elbow"])
    hinge_was = hinge_was * np.sign(hinge_was @ np.cross(elbow - shoulder, wrist - elbow))
    out["arm_humerus"] = laid(read_[f"arm_humerus.{side}"][0], (shoulder, elbow, hinge_was), (joints["shoulder"], joints["elbow"], hinge))
    over_was = at("proximal.little") - at("proximal.index")
    for name in ("arm_ulna", "arm_radius"):
        out[name] = laid(read_[f"{name}.{side}"][0], (elbow, wrist, hinge_was, over_was), (joints["elbow"], joints["wrist"], hinge, over))
    was, now = frame(at("proximal.middle") - wrist, over_was), frame(joints["middle"][0] - joints["wrist"], over)
    to_hand = lambda p: (np.asarray(p, float) - wrist) @ was @ now.T + joints["wrist"]  # noqa: E731
    out["hand_center"] = to_hand(read_[f"hand_center.{side}"][0])
    for finger in ("thumb", *FINGERS):
        names = [f"{k}.{finger}" for k in (("metacarpal", "proximal", "distal") if finger == "thumb" else ("metacarpal", "proximal", "middle", "distal"))]
        goals = joints["thumb"] if finger == "thumb" else [to_hand(at(names[0])), *joints[finger]]
        for k, name in enumerate(names):
            corners, _, a = read_[f"{name}.{side}"]
            if k + 1 < len(names):
                b = at(names[k + 1])
            else:
                b = corners[np.argmax((corners - a) @ (a - at(names[k - 1])))]
            out[name] = laid(corners, (a, b, over_was), (goals[k], goals[k + 1], over), 1.05)
    return {name: (corners, read_[f"{name}.{side}"][1]) for name, corners in out.items()}


class Solid:
    """A closed mesh as a shape for a `Field`: Blender's openvdb works out how far each place is from it."""

    def __init__(self, corners, faces, more=0.0, step=STEP, reach=3.2):
        import openvdb

        self.reach, self.more, self.step = reach, more, step
        self.low = np.floor((corners.min(0) - reach) / step) * step
        size = np.ceil((corners.max(0) + reach - self.low) / step).astype(int) + 1
        three = np.array([f[:3] for f in faces if f[3] < 0], np.uint32).reshape(-1, 3)
        four = np.array([f for f in faces if f[3] >= 0], np.uint32).reshape(-1, 4)
        grid = openvdb.FloatGrid.createLevelSetFromPolygons(((corners - self.low) / step).astype(np.float32), triangles=three, quads=four, halfWidth=reach / step)
        d = np.zeros(size, np.float32)
        grid.copyToArray(d)
        self.field = Field.__new__(Field)
        self.field.low, self.field.step, self.field.size, self.field.far, self.field.d = self.low, step, size, reach, d * step
        self.high = self.low + (size - 1) * step

    def box(self):
        return self.low + self.reach - self.more, self.high - self.reach + self.more

    def __call__(self, p):
        # OUTSIDE its own box a place is as far as the box, and more.
        out = np.maximum(np.maximum(self.low - p, p - self.high), 0)
        return self.field.at(p) + np.linalg.norm(out, axis=-1) - self.more


class Under:
    """What lies deeper than `z`."""

    def __init__(self, z):
        self.z = z

    def box(self):
        return np.array((-60.0, -60.0, self.z - 60)), np.array((60.0, 60.0, self.z))

    def __call__(self, p):
        return p[..., 2] - self.z


def sinew(a, b, thick, sag=0.0, toward=(0, 0, 0), count=7):
    """A cord from `a` to `b`, thickest where its dried muscle is."""
    t = np.linspace(0, 1, count)[:, None]
    line = np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t + np.asarray(toward, float) * sag * np.sin(np.pi * t)
    return Tube(line, np.interp(t[:, 0], np.linspace(0, 1, len(thick)), thick))


@functools.cache
def skinned(pose, step=STEP):
    """The arm with its dried skin as a field, and what the picture asks: a distance to the bones, to the nails."""
    side, joints, over = POSES[pose]()
    parts = bones(side, joints, over)
    shoulder, elbow, wrist, middle = joints["shoulder"], joints["elbow"], joints["wrist"], joints["middle"][0]
    every = np.vstack([c[c[:, 2] > END[pose] - 1] for c, _ in parts.values()])
    low = every.min(0) - 3.4
    low[2] = min(low[2], END[pose] - 1.5)
    f = Field(low, every.max(0) + 3.4, step)
    solid = {name: Solid(c, k, 0.20, step) for name, (c, k) in parts.items()}
    # THE UPPER ARM and the forearm: skin hangs between their bones like cloth between two posts.
    fore, upper = unit(wrist - elbow), unit(elbow - shoulder)
    hinge = unit(np.cross(upper, fore))
    front = unit(np.cross(hinge, fore))
    f.add(solid["arm_humerus"], 0.3)
    # WHAT IS LEFT OF ITS MUSCLES: one cord in front and one behind, thick half-way and thin at the elbow, and a ridge of skin down each side that widens to the
    # two knobs of the bone. Between them the skin sinks to the bone. Each place: how far above the elbow, how far to the front, how far to the side.
    across = np.cross(hinge, upper)
    for places, thick in ((((50, 1.0, 0.2), (24, 1.45, 0.4), (13, 1.4, 0.4), (5, 1.25, 0.1), (-3, 1.2, -0.2)), (1.0, 1.30, 1.05, 0.50, 0.40)),
                         (((50, -1.2, 0), (24, -1.8, -0.3), (13, -1.7, -0.2), (5, -1.5, 0), (0.5, -1.7, 0)), (1.0, 1.15, 0.95, 0.60, 0.65)),
                         (((50, 0, 1.0), (22, 0, 1.0), (10, 0.1, 1.2), (3, 0, 2.2), (0, 0, 2.5)), (0.7, 0.55, 0.50, 0.70, 0.75)),
                         (((50, 0, -1.0), (22, 0, -1.0), (10, 0.2, -1.3), (3, 0.2, -2.1), (0, 0.2, -2.4)), (0.7, 0.55, 0.50, 0.75, 0.80))):
        f.add(Tube([elbow - upper * up + across * ahead + hinge * aside for up, ahead, aside in places], thick), 1.7)
    f.add(solid["arm_ulna"], 1.6)
    f.add(solid["arm_radius"], 1.9)
    palm = unit(np.cross(middle - wrist, over)) * (1 if side == "r" else -1)
    # THEY BEGIN ABOVE THE ELBOW, thin, at the bone's two knobs: begun at the elbow itself they stood out like the edge of a sleeve.
    for start, end, thick in ((hinge * 2.2 + front * 0.3 - upper * 3.0, over * -1.5 + palm * 0.9, (0.45, 1.25, 1.0, 0.42, 0.34)), (hinge * -2.1 + front * 0.2 - upper * 4.0, over * 1.6 + palm * 0.9, (0.45, 1.15, 0.9, 0.40, 0.34)),
                              (hinge * 1.4 - front * 0.8 - upper * 1.0, palm * -0.9, (0.45, 0.95, 0.75, 0.36, 0.32)), (hinge * -0.7 + front * 0.9 - upper * 1.0, palm * 1.25, (0.45, 1.0, 0.8, 0.36, 0.32))):
        f.add(sinew(elbow + start, wrist - fore * 0.4 + end, thick), 1.3)
    # THE HAND as far as the knuckles is one web of skin with five sinews on its back.
    f.add(solid["hand_center"], 1.2)
    for finger in FINGERS:
        f.add(solid[f"metacarpal.{finger}"], 1.5)
    f.add(solid["metacarpal.thumb"], 1.6)
    knuckles = {finger: joints[finger][0] for finger in FINGERS}
    web = np.array([knuckles[k] for k in FINGERS])
    for a, b in zip(web, web[1:], strict=False):
        f.add(Cone(a - unit(a - wrist) * 0.7, b - unit(b - wrist) * 0.7, 0.42, 0.42), 0.8)
    f.add(Cone(knuckles["index"] - unit(knuckles["index"] - wrist) * 2.4, joints["thumb"][1] * 0.85 + wrist * 0.15, 0.40, 0.55), 1.4)
    for finger, at in knuckles.items():
        f.add(sinew(wrist - palm * 1.0 + over * (0.25 * KNUCKLE[finger][1]), at - palm * 0.75, (0.26, 0.24, 0.30)), 0.5)
    # EACH FINGER is joined for itself, so that skin does not grow from one to the next.
    nails = []
    for finger in ("thumb", *FINGERS):
        own = joints[finger]
        for name in [k for k in parts if k.endswith(finger) and not k.startswith("metacarpal")]:
            f.add(solid[name], 0.35)
        first = 1 if finger == "thumb" else 0
        for k in range(first, len(own) - 1):
            # SHRUNKEN between its joints, thick at them.
            f.add(Tube((own[k], (own[k] + own[k + 1]) / 2, own[k + 1]), (0.66, 0.40, 0.56 if k + 2 < len(own) else 0.36)), 0.35)
        tip, way = own[-1], unit(own[-1] - own[-2])
        back = -palm
        if finger == "thumb":
            back = unit(np.cross(way, palm)) * (1 if side == "l" else -1)
        elif pose == "closed":
            back = unit(tip * (1, 1, 0))
        back = unit(back - way * (back @ way))
        nail = Tube((tip - way * 0.75 + back * 0.30, tip + way * 0.35 + back * 0.30, tip + way * 1.05 - back * 0.05), (0.27, 0.25, 0.10))
        f.add(nail, 0.10)
        nails.append(nail)
    # TORN OPEN on the back of the hand and at the elbow: a hollow with the bone at its bottom.
    for at, size in ((wrist * 0.45 + knuckles["ring"] * 0.55 - palm * 1.3, 0.75), (elbow + fore * 8 - front * 1.9 + hinge * 0.7, 1.0)):
        f.cut(Ball(at, (size, size * 1.1, size * 1.7)), 0.25)
        for name in ("arm_ulna", "metacarpal.ring", "metacarpal.middle"):
            f.add(Solid(*parts[name], 0.02, step), 0.1)
    f.cut(Under(END[pose]), 0.8)
    return f, solid, nails, joints


@functools.cache
def fine(pose):
    """The fine shape as a mesh, and for each corner how open it lies, where bone shows, where a nail is and how much earth clings to it."""
    import blender_kit as kit
    from demon_parts import without_crumbs

    f, solid, nails, joints = skinned(pose)
    corners, faces = without_crumbs(*kit.quads_of(f), 0.05)
    away = f.slope(corners)
    bare = np.min([one(corners) + one.more for one in solid.values()], 0)
    nail = np.clip(1.3 - np.min([one(corners) for one in nails], 0) / 0.10, 0, 1)
    # WRINKLES lie across a limb at its joints and along it between them, as on dried hide.
    way = np.zeros_like(corners)
    near = np.full(len(corners), 1e3)
    for name in ("elbow", "wrist", *FINGERS, "thumb"):
        for at in (joints[name] if isinstance(joints[name], list) else [joints[name]]):
            near = np.minimum(near, np.linalg.norm(corners - at, axis=1))
    fold = np.exp(-((near / 1.6) ** 2))
    lengthwise = ridges(corners * (2.2, 2.2, 0.55), 2.0, 71, 3) - 0.55
    crosswise = ridges(corners * (0.8, 0.8, 2.6), 1.5, 72, 2) - 0.55
    off = (0.085 * lengthwise * (1 - fold) + 0.10 * crosswise * fold + 0.025 * noise(corners, 0.5, 73)) * (1 - 0.9 * nail)
    assert way.shape == corners.shape
    corners = corners + away * off[:, None]
    open_ = f.shade(corners + 0.15 * away, away, (0.4, 0.9, 2.0))
    earth = np.clip(1.15 - (corners[:, 2] - EARTH[pose] + 3.2 * noise(corners, 3.5, 74)) / 9.0, 0, 1)
    earth = np.maximum(earth, 0.8 * np.clip(noise(corners, 2.4, 75) * 2 - 0.9 + (0.75 - open_), 0, 1))
    return corners * LARGER, faces, {"open": open_, "bare": np.clip(1.2 - bare / 0.10, 0, 1) * (1 - nail), "nail": nail, "earth": earth, "fold": np.clip(lengthwise * (1 - fold) + crosswise * fold + 0.5, 0, 1)}


@functools.cache
def light():
    """Both arms thinned and unfolded beside each other in one picture: for each pose corners, faces, places and how each corner looks outward."""
    import blender_kit as kit

    bpy, parts = kit.bpy, []
    for pose in POSES:
        corners, faces, _ = fine(pose)
        thing = kit.new_mesh("light", corners, faces)
        for one in [k for k in bpy.context.view_layer.objects if k]:
            one.select_set(one == thing)
        bpy.context.view_layer.objects.active = thing
        # THE HAND KEEPS MORE CORNERS than the arm: it is what one recognises.
        group = thing.vertex_groups.new(name="thin")
        hand = np.linalg.norm(corners - LARGER * POSES[pose]()[1]["middle"][0], axis=1) < 11 * LARGER
        group.add(np.flatnonzero(hand).tolist(), 0.35, "REPLACE")
        group.add(np.flatnonzero(~hand).tolist(), 1.0, "REPLACE")
        change = thing.modifiers.new("fewer", "DECIMATE")
        change.ratio, change.use_collapse_triangulate = (MOST - 6) / (2 * len(faces)), True
        change.vertex_group, change.vertex_group_factor = "thin", 0.6
        bpy.ops.object.modifier_apply(modifier=change.name)
        thing.data.calc_loop_triangles()
        parts.append((np.array([v.co[:] for v in thing.data.vertices]), np.array([three.vertices[:] for three in thing.data.loop_triangles])))
        bpy.data.objects.remove(thing)
    first, ends = (np.cumsum([0] + [len(one[k]) for one in parts]) for k in (0, 1))
    whole = kit.new_mesh("light", np.vstack([one[0] for one in parts]), np.vstack([one[1] + at for one, at in zip(parts, first[:-1], strict=True)]))
    assert len(whole.data.polygons) == ends[-1], "a face was thrown away, so the order is lost"
    for one in [k for k in bpy.context.view_layer.objects if k]:
        one.select_set(one == whole)
    bpy.context.view_layer.objects.active = whole
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(76), island_margin=0.006, margin_method="FRACTION", scale_to_bounds=False, correct_aspect=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=0.006, margin_method="FRACTION", rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh = whole.data
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.uv.foreach_get("vector", uv)
    uv = uv.reshape(-1, 3, 2).astype(float)
    corners, away = np.array([v.co[:] for v in mesh.vertices]), np.array([v.normal[:] for v in mesh.vertices])
    faces = np.array([p.vertices[:] for p in mesh.polygons])
    bpy.data.objects.remove(whole)
    assert (np.diff(ends) <= MOST).all(), f"an arm has more than {MOST} triangles: {np.diff(ends)}"
    return {pose: (corners[a:b], faces[c:d] - a, uv[c:d], away[a:b]) for pose, a, b, c, d in zip(POSES, first[:-1], first[1:], ends[:-1], ends[1:], strict=True)}
