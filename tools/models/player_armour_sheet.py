"""The player's plate set on the free body, as pictures: the large shapes in grey.

    python blender_slot.py --background --factory-startup --python tools/models/player_armour_sheet.py -- <folder outside the repository> [male|female]
    python tools/models/player_armour_sheet.py <that folder> <the sheet to write>

The body wears what follows the skin (a padded coat, mail at the shoulders and elbows, hose, boots, gloves), made of the
body's own faces laid a little over it; the plates of `player_armour` are stiff pieces laid on the body's places. The
skin that is hidden is taken out of the body that is drawn. The first line writes grey_front, grey_back, grey_side,
grey_near and grey_game (the game's camera at 8 m) as PNG; the second joins them, outside Blender.
"""

from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import player_armour  # noqa: E402
import player_armour_low  # noqa: E402
import player_body  # noqa: E402

#: kind: (grey, roughness, metal)
GREYS = {"plate": (0.30, 0.42, 1.0), "rim": (0.46, 0.35, 1.0), "rivet": (0.5, 0.35, 1.0), "buckle": (0.42, 0.4, 1.0), "gilt": (0.62, 0.35, 1.0),
         "strap": (0.16, 0.7, 0.0), "coat": (0.52, 0.9, 0.0), "mail": (0.33, 0.55, 0.8), "hose": (0.36, 0.9, 0.0),
         "cloth": (0.52, 0.9, 0.0), "leather": (0.2, 0.65, 0.0), "skin": (0.62, 0.6, 0.0), "shadow": (0.002, 1.0, 0.0)}      # shadow: a black lining behind a slit
#: what follows the skin: how far over it, in cm
OVER = {"coat": 1.2, "hose": 0.9, "leather": 1.0}
SLEEVE = 0.45         # the coat's sleeve lies this far over the arm: thinner than the mail over it, which lies 6 to 9 mm over the skin
#: a glove's leather lies this far over the hand and the forearm, cm; a finger's is the finger's own skin drawn in a hair's breadth, so
#: that every finger plate, which lies 0.4 mm to 4 mm over the skin, lies over it everywhere and no leather stands through a plate's edge
GLOVE = (0.15, -0.05)
THUMB_NEAR = 2.0     # the body's skin within this of a thumb's two free bones is the thumb's, cm


def corner_normals(corners, faces):
    out = np.zeros_like(corners)
    for face in faces:
        a, b, c = corners[face[0]], corners[face[1]], corners[face[-1]]
        out[list(face)] += np.cross(b - a, c - a)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def worn(corners, faces, m):
    """Which of the body's faces each thing that follows the skin is made of: {kind: face numbers}; and the faces left bare.

    Every face is one thing or bare, by its middle, so nothing is left open between two things. Mail lies over the coat.
    """
    middle = np.array([corners[list(face)].mean(axis=0) for face in faces])
    side = np.where(middle[:, 0:1] >= 0, middle, middle * np.array((-1.0, 1.0, 1.0)))      # every face as if on the left
    t = (side - m["shoulder"]) @ m["arm_along"]
    z, long = side[:, 2], m["arm_long"]
    beside = side[:, 0] > np.interp(z, m["trunk_z"], m["trunk_right"]) + 0.05
    low = z < m["crotch"] + 3.0
    arm = np.where(z < m["armpit"], beside & (~low | (side[:, 0] > m["thigh"][0] + m["thigh_thick"] + 4.0)),
                   (t > 0.0) & (side[:, 0] > m["shoulder"][0] - 1.0) & (z < m["shoulder_top"] + 1.0))
    glove = t > 0.75 * long - 0.5
    collar = min(m["neck"] + 1.5, m["head_chin"] - 3.5) if "head_chin" in m else m["neck"] + 1.5      # the coat's neck ends under the chest piece's collar
    if "fore_along" in m:                    # an arm with joints: the glove begins as far above the wrist, along the forearm's own line
        glove = (side - m["wrist"]) @ m["fore_along"] > -(0.25 * long + 0.5)
    kind = np.where(arm, np.where(glove, "leather", "coat"),
                    np.where(z < 0.42 * m["crotch"], "leather", np.where(z < m["crotch"] + 4.0, "hose",
                                                                         np.where(z < collar, "coat", "skin"))))
    # no part of the body is mail any more: the sleeves and the mantle are nets of their own (`player_armour`), and the
    # coat they cover is cut away with what the plates cover (`build`)
    chosen = {name: [int(n) for n in np.where(kind == name)[0]] for name in ("leather", "hose", "coat")}
    chosen["sleeve"] = [int(n) for n in np.where((kind == "coat") & arm)[0]]      # the coat's own sleeves: the same cloth, thinner
    chosen["coat"] = [int(n) for n in np.where((kind == "coat") & ~arm)[0]]
    return chosen, [int(n) for n in np.where(kind == "skin")[0]]


def part(corners, faces, numbers):
    """The faces with these numbers as a mesh of their own."""
    used = sorted({i for n in numbers for i in faces[n]})
    new = {old: k for k, old in enumerate(used)}
    return corners[used], [tuple(new[i] for i in faces[n]) for n in numbers]


UP = np.array((0.0, 0.0, 1.0))


def outline(cut, m, z, turns=48, left_leg=False):
    """How far the body reaches from its middle in each direction at a height: a round that nothing of it pokes through.
    Answers (the middle, the reach for each of `turns` directions); with `left_leg`, of the left leg alone."""
    points = cut(UP, z)
    limit = np.interp(z, m["trunk_z"], m["trunk_right"]) + 0.05 if z > m["crotch"] + 3.0 else m["thigh"][0] + m["thigh_thick"] + 4.0
    points = points[(points[:, 0] > 0.0) & (points[:, 0] < limit)] if left_leg else points[np.abs(points[:, 0]) < limit]
    middle = np.array((points[:, 0].mean() if left_leg else 0.0, 0.5 * (points[:, 1].min() + points[:, 1].max()), z))
    reach = [float(((points - middle) @ np.array((math.sin(a), -math.cos(a), 0.0))).max())
             for a in np.linspace(0, 2 * math.pi, turns, endpoint=False)]
    return middle, np.array(reach)


def ring(cut, m, levels, turns=48, left_leg=False):
    """A net of rounds about the body: `levels` are (height, room over the body, a rise for each direction or None)."""
    rings = np.zeros((turns, len(levels), 3))
    for j, (z, room, rise) in enumerate(levels):
        middle, reach = outline(cut, m, z, turns, left_leg)
        for i in range(turns):
            a = 2 * math.pi * i / turns
            rings[i, j] = middle + np.array((math.sin(a), -math.cos(a), 0.0)) * (reach[i] + room) + UP * (rise(a) if rise else 0.0)
    corners, faces = player_armour.grid(rings, wrap=True)
    return corners, player_armour.facing(corners, faces, np.array((rings[:, :, 0].mean(), rings[:, :, 1].mean(), rings[:, :, 2].mean())))


def plain_clothes(cut, corners, m):
    """What the four pieces stand on, of ours and plain: the coat's skirt to mid-thigh with an uneven hem, a broad belt
    with its buckle, the boots' feet and cuffs. Answers [(name, kind, corners, faces)]."""
    crotch, waist = m["crotch"], m["waist"]

    def hem(a):
        return 1.4 * math.sin(3 * a + 0.7) + 0.9 * math.sin(7 * a + 2.1) + 0.6 * math.sin(13 * a)

    made = [("coat skirt", "coat", *ring(cut, m, ((waist - 13.0, 1.3, None), (crotch + 7.0, 1.9, None), (crotch - 1.0, 2.5, None),
                                                  (crotch - 9.0, 3.1, None), (crotch - 18.0, 3.8, hem))))]

    def slant(a):
        return -2.4 * math.sin(a)

    at = waist - 17.0
    middle, reach = outline(cut, m, at)
    turns = round(2 * math.pi * (float(np.mean(reach)) + 3.0) / 24.0)        # the belt picture is 24 cm long and comes again
    made.append(("belt", "strap", *ring(cut, m, ((at - 2.4, 2.75, slant), (at, 3.05, slant), (at + 2.4, 2.75, slant))), "belt",
                 np.stack(np.broadcast_arrays((np.arange(48) / 48.0 * turns)[:, None], np.array((0.0, 0.5, 1.0))[None, :]), -1).reshape(-1, 2)))
    a = -0.5
    out = np.array((math.sin(a), -math.cos(a), 0.0))
    seat = middle + out * (float(np.interp(a % (2 * math.pi), np.linspace(0, 2 * math.pi, 48, endpoint=False), reach)) + 3.3) + UP * slant(a)
    # the buckle is cast in the shape of the ring the beast bites: a twisted ring, and the prong across it
    twisted, twisted_faces, twisted_places = player_armour.ring_of_rope(seat, out, 2.9, 0.5, around=20)
    made.append(("belt buckle", "gilt", twisted, twisted_faces, "cord", twisted_places.reshape(-1, 2)))
    beside = np.cross(UP, out)
    prong = player_armour.tube(np.array([seat - beside * 3.3 + out * 0.5, seat + out * 0.75, seat + beside * 3.3 + out * 0.5]), 0.24, 5, first=out)
    made.append(("belt buckle prong", "gilt", *player_armour._tube(prong, False)))
    top = 0.42 * crotch
    cuff = ring(cut, m, ((top - 3.5, 1.5, None), (top - 1.0, 2.0, None), (top + 0.6, 2.2, None)), turns=20, left_leg=True)
    made.append(("boot cuff left", "leather", *cuff))
    foot = corners[(corners[:, 2] < m["ankle"][2] + 1.0) & (corners[:, 0] > 0.0)]
    heel, toe = foot[:, 1].max(), foot[:, 1].min()
    arches = np.zeros((9, 10, 3))
    for j, y in enumerate(np.linspace(toe - 0.6, heel + 0.6, 10)):
        near = foot[np.abs(foot[:, 1] - min(max(y, toe + 1.5), heel - 1.5)) < 1.6]
        low, high = near[:, 0].min() - 0.8, near[:, 0].max() + 0.8
        tall = min(near[:, 2].max(), m["ankle"][2] + 2.0) + 0.9
        close = 0.55 if j in (0, 9) else 1.0
        for i, s in enumerate(np.linspace(0.0, math.pi, 9)):
            arches[i, j] = (0.5 * (low + high) - 0.5 * (high - low) * close * math.cos(s), y, tall * close * math.sin(s) ** 0.7)
    shoe, shoe_faces = player_armour.grid(arches)
    shoe_faces += [tuple(i * 10 for i in range(9)), tuple(i * 10 + 9 for i in range(9))]       # closed at the toe and at the heel
    made.append(("boot foot left", "leather", shoe, player_armour.facing(shoe, shoe_faces, np.array((foot[:, 0].mean(), 0.5 * (heel + toe), 3.0)))))
    for name, kind, piece, faces in list(made[-2:]):
        made.append((name.replace("left", "right"), kind, piece * np.array((-1.0, 1.0, 1.0)), [tuple(reversed(face)) for face in faces]))
    return [(*one, None, None) if len(one) == 4 else one for one in made]      # (name, kind, corners, faces, its picture, its places in it)


HIDDEN = 2.5          # cloth that lies this near under a plate, or was pressed under one, is not seen: it is cut away


def on_the_fingers(corners, m):
    """Which of the body's corners lie on a hand beyond its knuckles or on a measured thumb's two free bones, the left
    or the right."""
    wrist, along = np.asarray(m["wrist"], dtype=float), player_armour.unit(m.get("hand_along", m["arm_along"]))
    long = float((np.asarray(m["finger_tip"], dtype=float) - wrist) @ along)
    off = corners * np.array((1.0, 1.0, 1.0)) - wrist
    off[:, 0] = np.abs(corners[:, 0]) - wrist[0]
    far = off @ along
    fingers = (far > 0.44 * long) & (np.linalg.norm(off - far[:, None] * along, axis=1) < 9.0)
    if "thumb_axis" in m:
        root, tip = np.asarray(m["thumb_axis"][0][0], dtype=float), np.asarray(m["thumb_axis"][1][1], dtype=float)
        off = off + wrist - root
        share = np.clip(off @ (tip - root) / ((tip - root) @ (tip - root)), 0.0, 1.0)
        fingers |= np.linalg.norm(off - share[:, None] * (tip - root), axis=1) < THUMB_NEAR
    return fingers


def pressed(corners, normals, numbers, faces, room, tree, said):
    """Cloth under a plate lies under it: where the cloth would stand out through a plate it is pressed down to just below
    it, into the body if the plate lies deeper than the skin (the skin under cloth is not drawn, so nothing shows; that is
    still counted, because there the PLATE is too deep). Answers (the corners laid, which of them a plate hides)."""
    used = sorted({i for n in numbers for i in faces[n]})
    room = np.broadcast_to(np.asarray(room, dtype=float), (len(corners),))            # one room for all, or one for each corner
    laid = corners + normals * room[:, None]
    hidden = np.zeros(len(corners), bool)
    for i in used:
        if room[i] <= 0.0:            # drawn in under the skin: under every plate already. A finger is thinner than the look below is
            continue                  # long, and its inner side was pressed through the finger to the plate on its back: torn shards
        hit = tree.ray_cast(laid[i].tolist(), (-normals[i]).tolist(), room[i] + 3.6)       # no further: a thin arm has a plate on its far side too
        if hit[0] is not None:
            deep = hit[3] + 0.25
            said["pressed"] += 1
            if deep > room[i] - 0.1:
                said["skin through a plate"] += 1
                said["deepest, cm"] = max(said["deepest, cm"], round(float(deep - room[i]), 2))
            laid[i] = corners[i] + normals[i] * (room[i] - deep)
            hidden[i] = True
        else:
            over = tree.ray_cast(laid[i].tolist(), normals[i].tolist(), 12.0)
            if over[0] is not None:
                said["under a plate"] += 1
                said["gaps"].append(over[3])
                hidden[i] = over[3] < HIDDEN
    return laid, hidden


def give_uv(thing, uv, round_=None):
    """A mesh's places in its picture: one (u, v) for each corner, in the corners' order. `round_` (`Set.put`) is how far
    the picture goes once round a piece that closes on itself, for each corner: the faces that close it read on from there."""
    layer = thing.data.uv_layers.new(name="plate")
    order = np.zeros(len(thing.data.loops), dtype=np.int32)
    thing.data.loops.foreach_get("vertex_index", order)
    places = np.asarray(uv, dtype=np.float32)[order]
    for face in thing.data.polygons:                                      # a face that closes a ring would run back across the whole picture
        part = slice(face.loop_start, face.loop_start + face.loop_total)
        if round_ is not None:
            once = np.asarray(round_, dtype=np.float32)[order[part]]
            if np.ptp(places[part, 0]) > 0.5 * once.max():
                places[part, 0] += once * (places[part, 0] < places[part, 0].min() + 0.5 * once.max())
            continue
        for axis in (0, 1):
            if np.ptp(places[part, axis]) > 0.5:
                places[part, axis] += places[part, axis] < places[part, axis].min() + 0.5
    layer.data.foreach_set("uv", places.ravel())


#: where the figure's width is told: (its name, the height, whether the arms count, whether it is one leg's)
WIDTHS = (("shoulders, with the arms", lambda m: m["shoulder"][2], True, False), ("chest", lambda m: m["armpit"] - 4.0, False, False),
          ("waist", lambda m: m["waist"], False, False), ("hips", lambda m: m["hip"], False, False),
          ("one thigh", lambda m: m["crotch"] - 8.0, False, True), ("one knee", lambda m: m["bones"]["calf_l"][2], False, True),
          ("one calf", lambda m: 0.62 * m["bones"]["calf_l"][2], False, True))


def widths(m, corners, armour, linen, folder) -> dict:
    """How wide the figure is without and with the outfit, cm, at the heights of `WIDTHS`; kept in <folder>/widths.json."""
    arm = ("sleeve", "gauntlet", "pauldron", "cuff", "shoulder")
    trunk = np.vstack([piece["corners"] for piece in armour.pieces if not any(word in piece["name"] for word in arm)] + list(linen.values()))
    worn_points = np.vstack([piece["corners"] for piece in armour.pieces] + list(linen.values()))
    halves = {"chest": "chest_half", "waist": "waist_half", "hips": "hip_half"}
    said = {}
    for name, height, arms, leg in WIDTHS:
        z = float(height(m))
        found = []
        for points in (corners, worn_points if arms or leg else trunk):
            near = points[np.abs(points[:, 2] - z) < 1.3]
            if leg:
                near = near[(near[:, 0] > 0.0) & (near[:, 0] < m["thigh"][0] + m["thigh_thick"] + 7.0)]
            found.append(float(near[:, 0].max() - near[:, 0].min()) if len(near) else float("nan"))
        if name in halves:                          # the trunk alone, as the body's places tell it: at these heights the arms hang beside it
            found[0] = 2.0 * float(m[halves[name]])
        said[name] = {"height": round(z, 1), "body": round(found[0], 1), "dressed": round(max(found), 1)}
    print("WIDTHS", m.get("build"), json.dumps(said))
    if folder is not None:
        (folder / "widths.json").write_text(json.dumps(said, indent=1))
    return said


def build(sex: str, folder=None):
    """The dressed figure in the scene. A `folder` whose `places.json` names a body's file (`player_set_bodies.py places`)
    is that body with the set forged for it; without one it is the body the set was first made on."""
    import blender_kit as kit
    from mathutils.bvhtree import BVHTree

    import player_set_bodies

    m = player_set_bodies.read_places(folder) if folder is not None and (folder / "places.json").exists() else {}
    if "sliders" in m or "body" in m:
        corners, faces, _ = player_set_bodies.skin_of_build(m)
        sex = m["build"] if "sliders" in m else pathlib.Path(str(m["body"])).stem
    else:
        corners, faces = player_body.read(sex)
        m = player_body.landmarks(corners, faces)
    cut = player_body.cutter(corners, faces)
    normals = corner_normals(corners, faces)
    if ((corners - corners.mean(axis=0)) * normals).sum() < 0:
        normals = -normals
    materials = {kind: kit.plain(kind, (grey, grey, grey), rough, metal) for kind, (grey, rough, metal) in GREYS.items()}
    for kind in ("plate", "coat", "cloth", "hose"):          # a plate is one sheet, seen from both sides
        materials[kind].use_backface_culling = False
    armour = player_armour.whole(m)
    plates = [piece for piece in armour.pieces if piece["kind"] in ("plate", "mail")]      # what covers the body: under it cloth is cut away
    starts = np.cumsum([0] + [len(piece["corners"]) for piece in plates])
    tree = BVHTree.FromPolygons(np.vstack([piece["corners"] for piece in plates]).tolist(),
                                [tuple(i + int(start) for i in face) for piece, start in zip(plates, starts, strict=False) for face in piece["faces"]])
    chosen, bare = worn(corners, faces, m)
    whole = "thigh_reach" in m          # THE WHOLE OUTFIT: what it wears is a net of its own; only the gloves' leather is the hand's own skin
    if whole:
        chosen = {"leather": [n for n in chosen["leather"] if corners[list(faces[n]), 2].min() > 0.5 * m["crotch"]]}
        bare = sorted(set(range(len(faces))) - set(chosen["leather"]))
    foot = m["ankle"][2] - 1.0
    chosen["leather"] = [n for n in chosen["leather"] if corners[list(faces[n]), 2].max() > foot]      # the boot's foot is a shape of its own
    said = {"pressed": 0, "skin through a plate": 0, "deepest, cm": 0.0, "under a plate": 0, "cut away": 0, "gaps": []}
    count = {"skin": len(bare)}
    kit.new_mesh("skin", *part(corners, faces, bare)).data.materials.append(materials["skin"])
    for kind, numbers in chosen.items():
        if kind in ("coat", "sleeve", "leather"):
            fingers = on_the_fingers(corners, m) if kind == "leather" else np.zeros(len(corners), bool)
            # a glove is thin leather: as thick as a boot it stood out between the finger plates as torn shards
            room = np.where(corners[:, 2] < 0.5 * m["crotch"], OVER["leather"], np.where(fingers, GLOVE[1], GLOVE[0])) if kind == "leather" else OVER.get(kind, SLEEVE)
            laid, hidden = pressed(corners, normals, numbers, faces, room, tree, said)
            # what a plate hides wholly is cut away; a finger keeps its glove whole under its plates, or one looks into it between them
            seen = [n for n in numbers if not hidden[list(faces[n])].all() or fingers[list(faces[n])].all()]
            said["cut away"] += len(numbers) - len(seen)
            numbers = chosen[kind] = seen
        else:
            laid = corners + normals * OVER[kind]
        thing = kit.new_mesh(kind, *part(laid, faces, numbers))
        thing.data.materials.append(materials["coat" if kind == "sleeve" else kind])
        count[kind] = len(numbers)
    clothes = [] if whole else plain_clothes(cut, corners, m)
    linen = {}
    if whole:                           # the linen that stays on under gear: the trousers (dyed for the leg plates) and the wraps
        kept = np.load(pathlib.Path(m["linen"]) / f"game_{m['build']}.npz")
        for name, kind in (("trousers", "hose"), ("wraps", "hose")):
            linen[name], count["pressed under the leg plates"] = player_armour_low.under_plates(m, kept[name], armour.pieces) if name == "trousers" else (kept[name], 0)
            kit.new_mesh(f"linen {name}", linen[name], kept[f"{name}_faces"].tolist(), smooth=True).data.materials.append(materials[kind])
        widths(m, corners, armour, linen, folder)
    for name, kind, piece, piece_faces, picture, places in clothes:
        thing = kit.new_mesh(name, piece, piece_faces, smooth=True)
        thing.data.materials.append(materials[kind])
        if picture:
            give_uv(thing, places)
            thing["picture"] = picture
    for piece in armour.pieces:
        thing = kit.new_mesh(piece["name"], piece["corners"], piece["faces"], smooth=piece["kind"] in ("plate", "rim", "rivet", "gilt", "mail"))
        thing.data.materials.append(materials[piece["kind"]])
        if piece["picture"]:
            give_uv(thing, piece["uv"], piece["round"])
            thing["picture"] = piece["picture"]
    gaps = np.array(said.pop("gaps") or [0.0])
    soft = sum(len(face) - 2 for numbers in (bare, *chosen.values()) for n in numbers for face in [faces[n]]) \
        + sum(len(face) - 2 for one in clothes for face in one[3])
    print(f"ARMOUR {sex}: {len(armour.pieces)} stiff pieces of {armour.triangles()} triangles; body and plain clothes {soft} triangles; "
          f"dressed {armour.triangles() + soft}; the body's faces: {count}")
    print(f"FIT {sex}, standing in the rest pose: {said}; gap under the plates: median {np.median(gaps):.1f} cm, "
          f"95 of 100 below {np.percentile(gaps, 95):.1f} cm, largest {gaps.max():.1f} cm, over 3 cm at {int((gaps > 3.0).sum())} of {len(gaps)} points")
    print("  " + "; ".join(f"{name} {np.round(value, 1)}" for name, value in m.items() if not isinstance(value, (dict, str, bool)) and np.size(value) <= 3))
    return m


def main() -> None:
    import blender_kit as kit

    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder, sex = pathlib.Path(arguments[0]), (arguments[1:] or ["male"])[0]
    kit.fresh_scene()
    kit.use_graphics_card(samples=40)
    m = build(sex, folder)
    floor = kit.new_mesh("floor", [(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [(0, 1, 2, 3)], False)
    floor.data.materials.append(kit.plain("floor", (0.09, 0.09, 0.09), 0.9))
    kit.lamp((-260, -420, 420), (0, 0, 110), 240, 900)
    kit.lamp((380, 300, 300), (0, 0, 110), 260, 420)
    kit.lamp((120, -300, 60), (0, 0, 90), 200, 160)
    kit.background((0.5, 0.5, 0.5), 0.35)
    middle = 0.5 * m["tall"]
    if "whole" in arguments[2:]:        # the whole outfit, shape only: four whole figures, each filling its picture
        middle += 2.0
        for name, place in (("front", (0, -700, middle)), ("half", (495, -495, middle)), ("side", (700, 0, middle)), ("back", (0, 700, middle))):
            kit.camera(place, (0, 0, middle), 12.0)
            kit.picture(folder / f"whole_{name}.png", (640, 1000))
        return
    for name, place in (("front", (0, -560, middle)), ("back", (0, 560, middle)), ("side", (560, 0, middle)), ("quarter", (400, -400, middle + 30))):
        if "head" in arguments[2:]:
            break
        kit.camera(place, (0, 0, middle), 24.0)
        kit.picture(folder / f"grey_{name}.png", (760, 1000))
    else:
        kit.camera((-150, -230, m["tall"] + 25), (0, 0, m["tall"] - 38), 30.0)
        kit.picture(folder / "grey_near.png", (1000, 1000))
        kit.game_camera(800.0)
        kit.picture(folder / "grey_game.png", (1920, 1080), part=(0.40, 0.30, 0.60, 0.80))
    if "body" not in m and "sliders" not in m:
        return
    import bpy

    head = m["tall"] - 22.0                   # head, neck and shoulders, from the head's own height
    for name, place in (("head_front", (0, -300, head)), ("head_back", (0, 300, head)), ("head_side", (300, 0, head)), ("head_quarter", (212, -212, head + 25))):
        kit.camera(place, (0, 0, head), 16.0)
        kit.picture(folder / f"grey_{name}.png", (800, 900))
    for thing in bpy.data.objects:            # the same side view without helm and collar: laid over the other, the head is seen through them
        thing.hide_render = thing.name.startswith(("helm", "collar"))
    kit.camera((300, 0, head), (0, 0, head), 16.0)
    kit.picture(folder / "grey_head_bare.png", (800, 900))


def sheet(folder: pathlib.Path, target: pathlib.Path) -> pathlib.Path:
    """Joins the five pictures into one sheet; run with the ordinary Python, which has PIL."""
    from PIL import Image

    views = [Image.open(folder / f"grey_{name}.png").convert("RGB") for name in ("front", "back", "side", "near", "game")]
    game = views[4].resize((views[4].width * 1000 // views[4].height, 1000))
    page = Image.new("RGB", (sum(view.width for view in views[:4]) + game.width, 1000), (20, 20, 20))
    x = 0
    for view in (*views[:4], game):
        page.paste(view, (x, 0))
        x += view.width
    target.parent.mkdir(parents=True, exist_ok=True)
    page.save(target, quality=90)
    return target


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        print(sheet(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])))
