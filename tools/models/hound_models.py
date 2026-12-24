"""The four Hellhounds in Blender: one light body out of each one's shapes, and a look at it.

    python blender_slot.py --background --factory-startup -t 4 --python hound_models.py -- <folder> <hound> [grey] [colour] [black] [stand] [<view> ...]

The hounds' pictures (`hound_pictures.py` writes them) lie in <folder>/hound, the imps' in <folder>.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import stuck_parts  # noqa: E402
import hound_rig as rig  # noqa: E402
import hound_shapes as shapes  # noqa: E402
from hound_pack import HOUNDS  # noqa: E402
import imp_models  # noqa: E402
import imp_pictures as pictures  # noqa: E402
import numpy as np  # noqa: E402
import sentinel_models as sentinel  # noqa: E402
import skill_models as shared  # noqa: E402
from demon_ideas import colours, torn  # noqa: E402
from field import noise, ridges, sides_for  # noqa: E402

bpy = kit.bpy
#: How many triangles a body may have, and how many rows a horn, claw, tooth and eye; their sides follow from how thick they are. The flesh gets what those leave.
WHOLE = 14900
ROWS = {"horn": 12, "claw": 5, "tooth": 3, "eye": 8}


def gather(rows, points, quads, places, known, share):
    first = sum(map(len, rows[0]))
    rows[0].append(points)
    rows[1].extend(tuple(first + k for k in q) for q in quads)
    rows[2].extend(places)
    rows[3].append(known)
    rows[4].append(share)


def sides_of(piece):
    return max(sides_for(piece.thick.max()), 12 * (piece.kind == "eye"))


def body(name):
    """One hound in numbers: its corners, faces, picture places, what the corners know, and the share of each bone; and its joints."""
    m = HOUNDS[name]()
    corners, faces = kit.quads_of(m.flesh)
    away = m.flesh.slope(corners)
    corners = corners - 0.9 * away * torn(m, corners)[:, None]
    corners = corners + away * (0.22 * (ridges(corners * (1, 0.6, 0.8), 6, 531, 2) - 0.62) + 0.22 * noise(corners, 12, 532))[:, None]
    # MOST TRIANGLES stay on the head, the paws and round the fire.
    fire = np.min([np.linalg.norm(corners - place, axis=1) / 9 for place, *_ in m.hot], 0)
    head = np.linalg.norm(corners - m.skull(0, 12, 2), axis=1) / 42
    paws = np.min([np.linalg.norm(corners - m.joints[f"{n}_{s}"] - (0, -4, 0), axis=1) / 15 for n in ("claws", "toes") for s in "lr"], 0)
    flesh = WHOLE - sum(2 * sides_of(piece) * ROWS[piece.kind] for piece in m.grown) - sum(len(q) - 2 for one in m.bones for q in shapes.bare_bone(m, one)[1])
    corners, faces, away, uv = sentinel.lighter("flesh", corners, faces, flesh, np.clip(np.min((head, paws, 0.35 + 0.5 * fire, 0.3 + 0.7 * np.clip((corners[:, 2] - 55) / 25, 0, 1), 0.4 + np.clip((66 - corners[:, 1]) / 8, 0, 1)), 0), 0, 1))
    known = colours(m, corners, away)
    bone = np.max([np.clip((1.15 - np.linalg.norm(corners - place, axis=1) / far + 0.18 * noise(corners, 3, 915)) * 5, 0, 1) for place, far in m.bare], 0) if m.bare else np.zeros(len(corners))
    known[:, 2] *= 1 - bone
    known[:, 3] = np.where(bone > 0.05, 0.2 + (known[:, 3] - 0.2) * (1 - bone), known[:, 3])  # nothing covers it
    burns = known[:, 1][faces].mean(1) > 0.10
    middle = corners[faces].mean(1)
    for eye in m.eyes:
        burns &= np.linalg.norm(middle - eye, axis=1) > 7
    crust = np.zeros(len(faces), bool)
    for place, far in m.crust:
        crust |= (np.linalg.norm(middle - place, axis=1) < far) & ~burns
    crust |= (bone[faces].mean(1) > 0.5) & ~burns  # below the crust's picture lies the burnt bone
    places = np.empty((len(faces), 3, 2))
    for own, box in ((burns, pictures.COALS), (crust, pictures.CALM), (~burns & ~crust, pictures.BROKEN)):
        if own.any():
            places[own] = kit.laid(corners, faces[own], uv[own], box, pictures.FINE, pictures.SIZE)
    share = shapes.weights(m, corners, faces)
    rows = [corners + away * (0.8 * (known[:, 3:] - 0.5))], [tuple(map(int, f)) for f in faces], [tuple(map(tuple, p)) for p in places], [known], [share]
    count = {"flesh": len(faces)}
    for piece in m.grown:
        sides, many = sides_of(piece), ROWS[piece.kind]
        points, quads, where = imp_models.light_grown(piece, sides, many, -np.pi / 2)
        out = points - np.repeat(points.reshape(many, sides, 3).mean(1), sides, 0)
        what = colours(m, points, out / (np.linalg.norm(out, axis=1, keepdims=True) + 1e-9))
        what[:, 0], what[:, 1], what[:, 2], what[:, 3] = np.maximum(what[:, 0], 0.4), imp_models.EYES_HEAT * (piece.kind == "eye"), 0, piece.kind != "eye"
        mine = np.zeros((len(points), len(shapes.BONES)))
        mine[:, shapes.BONES.index(piece.bone)] = 1
        gather(rows, points, quads, where, what, mine)
        count[piece.kind] = count.get(piece.kind, 0) + sum(len(q) - 2 for q in quads)
    for one in m.bones:
        points, quads, where, lit, inside = shapes.bare_bone(m, one)
        middle = points.mean(0)
        what = colours(m, points, (points - middle) / (np.linalg.norm(points - middle, axis=1, keepdims=True) + 1e-9))
        what[:, 0], what[:, 1], what[:, 2], what[:, 3] = np.where(inside, 0.12, np.maximum(what[:, 0], 0.45)), lit, 0, 1
        mine = np.zeros((len(points), len(shapes.BONES)))
        if one.bone:
            mine[:, shapes.BONES.index(one.bone)] = 1
        else:
            mine[:, [shapes.BONES.index(k) for k in shapes.ALONG]] = shapes.along_the_back(m, points)
        gather(rows, points, quads, where, what, mine)
        count["bone"] = count.get("bone", 0) + sum(len(q) - 2 for q in quads)
    print("SM1 hound", name, "triangles", count, "together", sum(count.values()), flush=True)
    corners = np.vstack(rows[0])
    share = stuck_parts.held(corners, rows[1], np.vstack(rows[4]), [k for k, bone in enumerate(shapes.BONES) if bone.split("_")[0] in ("head", "jaw", "claws", "toes")], [shapes.BONES.index(k) for k in ("pelvis", "loin", "waist", "chest")])
    return (corners, rows[1], rows[2], np.vstack(rows[3]), share), m.joints


def put(name, made, joints, material, pose=None, place=(0, 0, 0), turn=0.0):
    corners, faces, places, known, share = made
    if pose is not None:
        corners = rig.moved(joints, corners, share, rig.solve(joints, pose))
    thing = imp_models.put(name, (corners, faces, places, known, None), material, place=place, turn=turn)
    return thing


#: From where it is looked at: camera, at what, how wide, picture size.
VIEWS = {"side": ((-560, -30, 110), (0, -20, 72), 25, (1200, 900)), "near": ((-300, -420, 190), (0, -30, 68), 24, (1200, 900)), "back": ((-300, 380, 210), (0, 0, 72), 24, (1200, 900)), "left": ((330, -400, 190), (0, -30, 68), 24, (1200, 900)),
         "head": ((-150, -330, 150), (-5, -115, 72), 17, (1200, 900)), "fore": ((-300, -190, 70), (0, -40, 38), 18, (1200, 900)), "hind": ((-330, 130, 80), (0, 62, 48), 18, (1200, 900)), "above": ((-60, -330, 520), (0, -25, 60), 22, (1200, 900))}


def look(folder, name, what):
    made, joints = body(name)
    pose = None if "stand" in what else rig.WALKS
    for skin in [k for k in ("grey", "colour", "black") if k in what] or ["grey"]:
        shared.stage(True)
        stuff = kit.plain("black", (0, 0, 0), 1.0) if skin == "black" else imp_models.material(folder / "hound")
        put(name, made, joints, sentinel.greyed(stuff) if skin == "grey" else stuff, pose)
        for view, (eye, at, wide, size) in VIEWS.items():
            if view in what:
                kit.camera(eye, at, wide)
                kit.picture(folder / f"hound_{name}_{skin}_{view}.png", size)


def beside(folder, name):
    """In the game, from 8 m and from 5 m, beside the Voidling, the middle imp and a man; on the light and on the dark floor."""
    import imp_moves

    made, joints = body(name)
    for floor, light in (("light", True), ("dark", False)):
        for far, frame in ((800, (0.27, 0.30, 0.73, 0.80)), (500, (0.22, 0.20, 0.80, 0.92))):
            shared.stage(light)
            put(name, made, joints, imp_models.material(folder / "hound"), rig.WALKS, (0, 20, 0), 35)
            put(name, made, joints, imp_models.material(folder / "hound"), rig.WALKS, (-10, 190, 0), -65)
            imp = imp_moves.Actor(folder, 1)
            imp.stands(imp_moves.moment("Wait", 0.4), (150, -20, 0), 30)
            holder, high = sentinel.voidling((-150, 0, 0), 25)
            if high < 10:
                holder.scale = (100,) * 3
            kit.person(place=(235, 10, 0))
            kit.game_camera(far, (40, 30, 60))
            kit.picture(folder / f"hound_{name}_game_{floor}_{far}.png", (2560, 1440), frame)


#: The dungeon's light as the game has it (dungeon-looks made the room; this is a copy, its lights and camera stay as they are).
ROOM = "C:/sm1_shots/room.blend"
#: A pack of eight round a man, in centimetres: which hound, where, how far it is turned, in which stand.
EIGHT = (("starved", -330, -90, 84, "WALKS"), ("heavy", -230, 70, 46, "WAITS"), ("long", -50, 210, 12, "STALKS"), ("ram", 130, 60, -24, "WALKS"), ("starved", 300, 170, -48, "WAITS"), ("long", 340, -120, -80, "WALKS"), ("ram", -440, 110, 66, "WAITS"), ("heavy", 480, 60, -66, "STALKS"))


def in_the_room(folder, what):
    """The four together as a pack of eight in the game's own light, from 8 m and from 5 m, and once in plain grey side by side."""
    import imp_moves

    made = {name: body(name) for name in HOUNDS}
    for skin in [k for k in ("grey", "colour", "sentinel") if k in what]:
        bpy.ops.wm.open_mainfile(filepath=ROOM)
        there, scene = set(bpy.data.objects), bpy.context.scene
        for k in there:
            if "ball" in k.name.lower():
                k.hide_render = True
        scene.render.threads_mode, scene.render.threads = "FIXED", 4
        stuff = imp_models.material(folder / "hound")
        if skin == "grey":
            stuff = sentinel.greyed(stuff)
            for k, name in enumerate(HOUNDS):
                put(name, *made[name], stuff, rig.WALKS, (-330 + 220 * k, -20, 0), 32)
        elif skin == "sentinel":  # the ram is a horned beast on four legs too: it must not be taken for a small Sentinel
            own = pathlib.Path("C:/sm1_shots/hand_sentinel_1")
            bones = sentinel.rig.solve(sentinel.rig.STANDS["bolt"])
            for part, one in zip(sentinel.body(), (imp_models.material(own, calm=sentinel.CALM), sentinel.forged(own)), strict=True):
                sentinel.put("sentinel", part, one, bones, (-90, -40, 0), 35)
            for x, y, turn in ((150, 20, 35), (330, -40, -70), (-330, 20, 80)):
                put("ram", *made["ram"], stuff, rig.WALKS, (x, y, 0), turn)
        else:
            for name, x, y, turn, stand in EIGHT:
                put(name, *made[name], stuff, getattr(rig, stand), (x, y, 0), turn)
            imp = imp_moves.Actor(folder, 1)
            imp.stands(imp_moves.moment("Wait", 0.4), (165, -95, 0), 30)
            holder, high = sentinel.voidling((-105, -75, 0), 25)
            if high < 10:
                holder.scale = (100,) * 3
            kit.person(place=(35, -75, 0))
        small = bpy.data.objects.new("metres", None)
        scene.collection.objects.link(small)
        for k in set(bpy.data.objects) - there - {small}:
            if k.parent is None:
                k.parent = small
        small.scale = (0.01,) * 3
        eye = scene.camera
        away = eye.location.copy()
        for far in (8, 5):
            eye.location = away * far / 8  # the camera looks at the place where the player stands
            scene.render.filepath = str(folder / f"hounds_{skin}_{far}.png")
            bpy.ops.render.render(write_still=True)


def main():
    folder, name, *rest = sys.argv[sys.argv.index("--") + 1 :]
    if name == "pack":
        return in_the_room(pathlib.Path(folder), rest)
    look(pathlib.Path(folder), name, rest)
    if "game" in rest:
        beside(pathlib.Path(folder), name)


if __name__ == "__main__":
    main()
