"""The worn leather outfit FOR THE GAME: its light nets, their layouts, and the pictures baked from the fine model.

    B --geometry --background --factory-startup --python tools/models/player_leather_game.py -- light <bodies' folder> <work folder> <Sex>_<which> [tag=_s5] [slots=CHEST]
    B ... -- light <bodies' folder> <work folder> <Sex>_<another body> from=Middle [tag=_s5] [slots=CHEST]      the same nets on another body of that sex
    B --background --factory-startup --python tools/models/player_leather_game.py -- bake <bodies' folder> <work folder> <Sex>_<which> [tag=_s5] [slots=HEAD,CHEST]
    python tools/models/player_leather_game.py pictures <work folder> <Sex>_<which> <folder for the pictures> [tag=_s5]
    python tools/models/player_leather_game.py fit <bodies' folder> <work folder> tag=_s5 to=_fit [sexes=Man]        the light nets on every figure of the game
    B --background --factory-startup --python tools/models/player_leather_game.py -- look <bodies' folder> <work folder> <Sex>_<which> <pictures' folder> [tag=_s5]
    B --geometry ... -- meshes <bodies' folder> <work folder> <out folder> [tag=_s5] [sexes=Man]     SKM_Leather_<Slot>_<Sex>.fbx, read back
    B ... -- items <bodies' folder> <work folder> <Sex>_<which> <out folder> [tag=_s5]                 items/T_Item_<Base>.png
    python tools/models/player_leather_game.py page <work folder> <out folder> [tag=_s5]               Leather.json, the hand-over page

`light` makes one net a piece out of what `player_leather_laid.py` laid: the garment and every part that has a shape of its own, each
made lighter; what is only a millimetre or two over another part (a seam's strip, a turned edge, a band, a row of stitches, a lace, a
hole) is left to the pictures. All seven pieces of a person together have at most `MOST` triangles (the iron set's bound). The hood
gets an inside of its own, whose place in the layout is one dark corner: dark with depth, no material.

`bake` copies the fine model onto each net: `Normal`, the hollows, and the CLEAN piece's colour, roughness and metal as
`real_surfaces.py` keeps them on labelled nodes, and the three wear numbers (rubbed, dirty, broken). `pictures` writes them as the
game reads them: `Color`, `Normal` (green down), `Masks` (red hollows, green roughness, blue metal) and `Wear` at half the size. The
game lays the wear on by one number, `Condition`; nothing of it is in `Color`.

`fit` comes after the bake and before `meshes`, which then gets `tag=_fit`. It brings the man's pieces from the body they were laid on to
today's (`player_gear_export.come_along`), lays all of them over the skin wherever both sliders stand (`covering`), and lays the few
triangles that look the wrong way across their other diagonal (`player_turned_faces.py`). The bake fits the nets as before.

`look` draws the light nets in their pictures on the stage, and the fine model at Condition 1 beside them."""
from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

SLOTS = ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")
MOST = 38308                    # triangles of a whole person's seven pieces: the iron set's bound
SHARE = {"HEAD": 4400, "SHOULDERS": 1920, "CHEST": 12400, "HANDS": 3000, "BELT": 2300, "PANTS": 9500, "BOOTS": 4600}
SIDE = {"HEAD": 1024, "SHOULDERS": 1024, "CHEST": 2048, "HANDS": 512, "BELT": 1024, "PANTS": 1024, "BOOTS": 1024}
ONLY_BAKED = ("thread", "hole", "lace")
SMALL = 400                     # a part of up to this many triangles keeps them: a buckle made lighter is no buckle
#: The chest's long strap (a band of four points a row, 772 triangles) and its collar's leather (1,216) keep them as well: made lighter with the jacket the
#: strap had 84 left and was a crumpled ribbon whose faces looked every way, black in the engine where they look the wrong one.
KEPT = {"CHEST": 1300}
INSIDE = 0.15                   # the hood's inside lies this far under its outside
CORNER = 0.97                   # the layout keeps the square above this free: the dark inside's place
OUT, FAR = 0.8, 2.0             # the bake looks from this far over the light net, and this far at the most
PASSES = (("normal", "NORMAL", 8), ("hollows", "AO", 64), ("colour", "clean colour", 8), ("rough", "clean rough", 4), ("metal", "clean metal", 2),
          ("wear", "wear", 24))
BEHIND = (0.004, 0.0035, 0.003)
ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
PLACE = "Gear_Soft"
LEADS = 300                     # a part of this many light triangles is laid over the skin by itself (`parts_of`)
#: The skin by the bones it follows most, for measuring what a piece lies over (`under_it`).
LIMBS = {"neck": ("neck",), "chest": ("spine_03", "spine_04", "spine_05", "clavicle"), "trunk": ("spine_01", "spine_02"), "hips": ("pelvis",),
         "upper arms": ("upperarm",), "forearms": ("lowerarm",), "hands": ("hand", "index", "middle", "ring", "pinky", "thumb"),
         "thighs": ("thigh",), "shins": ("calf",), "feet": ("foot", "ball")}
#: A ROW A PIECE for `CataclysmPlayerFigure::FWornMesh`: the item base that shows it, the places of the body's skin it HIDES (only what
#: it covers whole in every pose) and COVERS (drawn in the piece's `Cover` where a gap can show it), and what a head piece leaves of
#: the head. They are judged from the pieces' extents and from `under_it`; none is tried in the engine.
ROWS = {"HEAD": {"name": "Leather_Head", "base": "Head_Hood", "hides": [], "covers": [], "head": "NoHairNoBrows",
                 "note": "The hood hides hair and brows; face and beard stay."},
        "SHOULDERS": {"name": "Leather_Shoulders", "base": "Shoulders_Mantle", "hides": [], "covers": []},
        "CHEST": {"name": "Leather_Chest", "base": "Chest_Jerkin", "hides": ["Trunk"], "covers": ["Chest", "UpperArms"],
                  "note": "As the iron cuirass. The sleeves end at the elbow and lie over 0.87 of the upper arms' skin: covered, not hidden."},
        "HANDS": {"name": "Leather_Hands", "base": "Gloves_Grips", "hides": ["Wrists"], "covers": ["Forearms"],
                  "note": "Open fingers: the hands stay skin. The bracer lies over the whole forearm; covered, so that a bent elbow shows no hole."},
        "BELT": {"name": "Leather_Belt", "base": "Belt_Purse", "hides": [], "covers": []},
        "PANTS": {"name": "Leather_Pants", "base": "Pants_Leggings", "hides": ["Hips", "Thighs", "Knees"], "covers": ["Shins"],
                  "note": "As the iron and the linen trousers, and to the ankle: the shins are covered, the feet are not."},
        "BOOTS": {"name": "Leather_Boots", "base": "Boots_Striders", "hides": ["Feet"], "covers": ["Shins"],
                  "note": "The shaft ends under the knee, over 0.69 of the shins' skin: covered. With bare knees above another set's short piece the "
                          "whole shin is then dark; hiding it instead would show a hole above the shaft."}}
#: What a slot draws covered skin in: (colour, roughness), the dark of the piece's own leather or cloth, so that skin that comes
#: through in a pose reads as the garment.
COVERS = {"CHEST": ((0.047, 0.027, 0.017), 0.8), "HANDS": ((0.034, 0.023, 0.017), 0.85), "PANTS": ((0.034, 0.027, 0.021), 0.92), "BOOTS": ((0.034, 0.023, 0.017), 0.85)}
#: cm the covered skin is drawn deeper than it is (`generate_player_clothes.sunk`).
DEEPER = 0.8


def sources(parts, slot):
    """What a piece's light net is made of: [(kind, points, faces as rows of three or four)]."""
    found = []
    if slot == "CHEST":
        found.append(("jacket", parts["jacket"], parts["jacket_faces"]))
    if slot == "PANTS":
        found.append(("trousers", parts["trousers"], parts["trousers_faces"]))
    thin = set(int(i) for i in parts["thin"])
    for i in range(int(parts["count"])):
        if str(parts[f"slot_{i}"]) == slot and str(parts[f"kind_{i}"]) not in ONLY_BAKED and i not in thin:
            found.append((str(parts[f"kind_{i}"]), parts[f"points_{i}"], parts[f"faces_{i}"]))
    return found


def triangles_of(faces) -> int:
    faces = np.asarray(faces)
    return int(sum(2 if len(f) == 4 and f[3] >= 0 else 1 for f in faces))


def lighter(points, faces, ratio):
    """A net in triangles, with `ratio` of them left. (points, triangles)"""
    import blender_kit as kit
    import bpy

    thing = kit.new_mesh("lighter", points, [tuple(int(v) for v in f if v >= 0) for f in faces])
    thing.modifiers.new("three", "TRIANGULATE")
    if ratio < 1.0:
        thing.modifiers.new("less", "DECIMATE").ratio = ratio
    bpy.context.view_layer.update()
    shown = thing.evaluated_get(bpy.context.evaluated_depsgraph_get())
    made = shown.to_mesh()
    p = np.array([tuple(v.co) for v in made.vertices], float)
    f = np.array([tuple(q.vertices) for q in made.polygons], int)
    shown.to_mesh_clear()
    bpy.data.objects.remove(thing)
    used = np.unique(f)                             # a net's points that no face uses stay behind
    again = np.full(len(p), -1)
    again[used] = np.arange(len(used))
    return p[used], again[f]


def laid_out(points, faces):
    """A layout of a net of triangles: a place in the picture for each corner of each triangle, inside `CORNER`. (triangles, 3, 2)"""
    import blender_kit as kit
    import bpy

    thing = kit.new_mesh("layout", points, faces)
    thing.data.uv_layers.new(name="UVMap")
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(72.0), island_margin=0.004, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    uv = np.zeros(len(thing.data.loops) * 2)
    thing.data.uv_layers[0].data.foreach_get("uv", uv)
    order = np.array([tuple(q.vertices) for q in thing.data.polygons], int)
    assert np.array_equal(order, np.asarray(faces)), "the layout's triangles are not the net's"
    bpy.data.objects.remove(thing)
    uv = uv.reshape(-1, 3, 2)
    low, high = uv.min(axis=(0, 1)), uv.max(axis=(0, 1))
    return (uv - low) / (high - low).max() * CORNER


def normals_of(points, faces):
    n = np.zeros_like(points)
    cross = np.cross(points[faces[:, 1]] - points[faces[:, 0]], points[faces[:, 2]] - points[faces[:, 0]])
    for k in range(3):
        np.add.at(n, faces[:, k], cross)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def threes(faces):
    """Faces of three or four corners (a missing fourth is -1) as triangles, in a fixed order."""
    faces = np.asarray(faces, int)
    if faces.shape[1] == 3:
        return faces
    whole = faces[:, 3] >= 0
    return np.vstack([faces[:, :3], faces[whole][:, [0, 2, 3]]])


def areas(points, faces):
    a, b, c = (points[faces[:, k]] for k in range(3))
    return 0.5 * np.linalg.norm(np.cross(b - a, c - a), axis=1)


def is_stiff(slot, kind) -> bool:
    """A part that does not bend: steel, and the shoulders' plates. Its points move as one piece (the first column of `ride_<SLOT>`
    is each point's part; `stiff_<SLOT>` are the stiff parts' numbers, `stiff_names_<SLOT>` their names)."""
    return kind == "steel" or (slot == "SHOULDERS" and kind == "strap")


def riding(points, fine, faces):
    """Where each point lies on a fine net: rows of (triangle, three shares of its corners, how far over it)."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    faces = threes(faces)
    whole = np.flatnonzero(areas(fine, faces) > 1e-9)       # a triangle without area carries nothing: its shares would all be 0
    tree = BVHTree.FromPolygons(np.asarray(fine).tolist(), faces[whole].tolist())
    out = np.zeros((len(points), 5))
    for i, p in enumerate(points):
        at, _, face, _ = tree.find_nearest(Vector(p))
        face = whole[face]
        a, b, c = fine[faces[face]]
        n = np.cross(b - a, c - a)
        area = max(float(n @ n), 1e-18)
        at = np.array(at)
        shares = np.array([np.cross(b - at, c - at) @ n, np.cross(c - at, a - at) @ n, np.cross(a - at, b - at) @ n]) / area
        out[i] = face, *shares, (p - at) @ n / np.sqrt(area)
    return out


def ridden(ride, fine, faces):
    """The points that ride on a fine net (`riding`), where that net is now."""
    corners = fine[threes(faces)[ride[:, 0].astype(int)]]
    n = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    return np.einsum("ij,ijk->ik", ride[:, 1:4], corners) + n * ride[:, 4:5]


def calmed(points, was, faces, most=2.5):
    """`points` (moved from `was`) with no point moved more than `most` cm otherwise than the points it shares an edge with (the
    middle of their moves): a few points of a cuff that the lay of another body threw aside would stand out of a morph target as a
    spike. Returns the points and how many were held."""
    beside = [set() for _ in points]
    for a, b, c in np.asarray(faces)[:, :3]:
        beside[a] |= {b, c}
        beside[b] |= {a, c}
        beside[c] |= {a, b}
    table = np.full((len(points), max(1, max(len(b) for b in beside))), -1)
    for i, b in enumerate(beside):
        table[i, :len(b)] = sorted(b)
    alone = (table < 0).all(axis=1)
    table[alone, 0] = np.flatnonzero(alone)             # a point without an edge is its own neighbour
    move, held = points - was, np.zeros(len(points), bool)
    for _ in range(6):
        middle = np.nanmedian(np.where(table[:, :, None] >= 0, move[table], np.nan), axis=1)
        far = np.linalg.norm(move - middle, axis=1) > most
        if not far.any():
            break
        move[far], held = middle[far], held | far
    return was + move, int(held.sum())


def carried(words, options):
    """The light nets of another body of the same sex: each point rides on the part of the fine model it was made of, where that part
    has the same faces on both bodies; where it has not, it goes with the nearest skin."""
    import player_clothes_body as pb
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    bodies, work, name = (w for w in words if "=" not in w)
    bodies, work, tag = pathlib.Path(bodies), pathlib.Path(work), options.get("tag", "")
    sex, which = name.split("_", 1)
    first = f"{sex}_{options['from']}"
    told, ours, theirs = np.load(work / f"light_{first}{tag}.npz"), np.load(work / f"laid_{name}{tag}.npz"), np.load(work / f"laid_{first}{tag}.npz")
    here, there = pb.Body(bodies, sex, which), pb.Body(bodies, sex, options["from"])
    skin = BVHTree.FromPolygons(there.corners.tolist(), there.faces.tolist())
    out, with_skin, furthest, held = dict(told), 0, 0.0, 0
    only = options.get("slots", ",".join(SLOTS)).split(",")
    if len(only) < len(SLOTS):
        out = dict(np.load(work / f"light_{name}{tag}.npz"))
    for slot in only:
        out |= {key: told[key] for key in told.files if key.endswith(f"_{slot}")}
        points, ride = told[f"points_{slot}"].copy(), told[f"ride_{slot}"]
        for k, ((_, fine, faces), (_, _, old_faces)) in enumerate(zip(sources(ours, slot), sources(theirs, slot), strict=True)):
            of_part = ride[:, 0] == k
            if np.array_equal(faces, old_faces):
                points[of_part] = ridden(ride[of_part, 1:], fine, faces)
                continue
            for i in np.flatnonzero(of_part):       # this part is not the same net on both bodies: with the skin beside it
                face = skin.find_nearest(Vector(points[i]))[2]
                corners = there.faces[face]
                near = 1 / (np.linalg.norm(there.corners[corners] - points[i], axis=1) + 0.05)
                points[i] += (near[:, None] * (here.corners[corners] - there.corners[corners])).sum(0) / near.sum()
            with_skin += int(of_part.sum())
        points, more = calmed(points, told[f"points_{slot}"], told[f"faces_{slot}"])
        held += more
        furthest = max(furthest, float(np.linalg.norm(points - told[f"points_{slot}"], axis=1).max()))
        out[f"points_{slot}"] = points
    np.savez_compressed(work / f"light_{name}{tag}.npz", **out)
    print(f"## {name}: its light nets ride on its own fine model; {with_skin} points went with the skin; {held} held to the points beside them; "
          f"furthest from {first}: {furthest:.1f} cm", flush=True)


def light(words):
    import blender_kit as kit

    options = dict(w.split("=", 1) for w in words if "=" in w)
    if "from" in options:
        return carried(words, options)
    _, work, name = (w for w in words if "=" not in w)
    work, tag = pathlib.Path(work), options.get("tag", "")
    kit.fresh_scene()
    parts = np.load(work / f"laid_{name}{tag}.npz")
    file, only = work / f"light_{name}{tag}.npz", options.get("slots", ",".join(SLOTS)).split(",")
    out = dict(np.load(file)) if len(only) < len(SLOTS) else {}                 # the other slots' nets, whose bake stays, are left as they are
    counted = {slot: len(out[f"faces_{slot}"]) for slot in SLOTS if slot not in only}
    for slot in only:
        found = sources(parts, slot)
        counts, few = [triangles_of(f) for _, _, f in found], KEPT.get(slot, SMALL)
        share = SHARE[slot] // 2 if slot == "HEAD" else SHARE[slot]         # the hood's net is there twice: outside and inside
        small = sum(c for c in counts if c <= few)
        large = sum(c for c in counts if c > few)
        ratio = min(1.0, (share - small) / large) if large else 1.0
        assert ratio > 0.02 and small <= share, (slot, share, small, large)
        points, faces, ride = [], [], []
        for k, ((_, fine, fine_faces), count) in enumerate(zip(found, counts, strict=True)):
            p, f = lighter(fine, fine_faces, ratio if count > few else 1.0)
            faces.append(f + sum(len(v) for v in points))
            points.append(p)
            ride.append(np.column_stack([np.full(len(p), k), riding(p, fine, fine_faces)]))
        first = len(faces[0])
        points, faces, ride = np.vstack(points), np.vstack(faces), np.vstack(ride)
        uv = laid_out(points, faces)
        inside = np.zeros(len(faces), bool)
        if slot == "HEAD":                          # the inside of the hood: the same net turned round, a little under the outside
            shell = faces[:first]
            used = np.unique(shell)
            moved = points.copy()
            moved[used] -= normals_of(points, shell)[used] * INSIDE
            again = np.full(len(points), -1)
            again[used] = len(points) + np.arange(len(used))
            points = np.vstack([points, moved[used]])
            ride = np.vstack([ride, np.column_stack([np.zeros(len(used)), riding(moved[used], found[0][1], found[0][2])])])
            faces = np.vstack([faces, again[shell][:, ::-1]])
            uv = np.vstack([uv, np.full((len(shell), 3, 2), 0.5 * (CORNER + 1.0)) + np.array([[-0.004, -0.004], [0.004, -0.004], [0.0, 0.004]])])
            inside = np.r_[inside, np.ones(len(shell), bool)]
        stiff = [k for k, (kind, _, _) in enumerate(found) if is_stiff(slot, kind)]
        out |= {f"points_{slot}": points, f"faces_{slot}": faces, f"uv_{slot}": uv, f"inside_{slot}": inside, f"ride_{slot}": ride,
                f"stiff_{slot}": np.array(stiff, int), f"stiff_names_{slot}": np.array([f"{'plate' if found[k][0] == 'strap' else 'buckle'} {k}" for k in stiff])}
        counted[slot] = len(faces)
        print(f"## {slot}: {sum(counts)} triangles in {len(found)} parts become {len(faces)} ({ratio:.3f} of the large ones), {len(points)} points", flush=True)
    assert sum(counted.values()) <= MOST, counted
    np.savez_compressed(file, **out)
    print(f"## {name}: {sum(counted.values())} triangles of {MOST} for the seven pieces {counted}", flush=True)


def light_thing(told, slot):
    """A piece's light net in the scene, with its layout."""
    import blender_kit as kit

    thing = kit.new_mesh(f"light {slot}", told[f"points_{slot}"], told[f"faces_{slot}"])
    thing.data.uv_layers.new(name="UVMap").data.foreach_set("uv", told[f"uv_{slot}"].reshape(-1))
    thing.data.set_sharp_from_angle(angle=math.radians(60.0))
    return thing


class Worn:
    """The outfit as `player_gear_export.come_along` and `covering` ask a look."""

    HIDES = {slot.capitalize(): tuple(row["hides"]) for slot, row in ROWS.items()}
    TOGETHER = 2.0                          # cm: no layer goes through another between the bodies (`player_both_sliders.together`)
    MOST_CM = {True: 0.1, False: 0.7}       # the shoulders' plates stay as near to the jacket as they were approved

    def __init__(self, bodies) -> None:
        self.bodies = bodies

    def body(self, sex, which):
        import player_clothes_body as pb

        return pb.body_now(self.bodies, sex, which)

    def fitted_on(self, sex, which):
        import player_clothes_body as pb

        return pb.Body(self.bodies, sex, which)


def parts_of(told) -> list:
    """The light nets' parts as the export's pieces. THE LARGEST PART OF A SLOT AND EVERY OTHER LARGE ONE is laid over the skin by itself, a shoulder's plate
    as one stiff piece; a seam, a strap, a buckle goes with the one it lies on."""
    out = []
    for slot in SLOTS:
        ride, faces, stiff = told[f"ride_{slot}"][:, 0].astype(int), told[f"faces_{slot}"], set(told[f"stiff_{slot}"].tolist())
        for k in np.unique(ride):
            own = np.flatnonzero(ride == k)
            again = np.full(len(ride), -1)
            again[own] = np.arange(len(own))
            net = again[faces[ride[faces[:, 0]] == k]]
            plate = slot == "SHOULDERS" and k in stiff
            kind = "plate" if plate else "cloth" if k == 0 or len(net) >= LEADS else "strap"
            out.append({"name": f"{slot} {k}", "slot": slot.capitalize(), "kind": kind, "bone": None, "own": own,
                        "stiff": k in stiff, "corners": told[f"points_{slot}"][own].astype(float), "faces": [tuple(f) for f in net.tolist()], "uv": None})
    return out


def fit(words):
    import player_gear_export as export
    import player_turned_faces as turned

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work = (pathlib.Path(w) for w in words if "=" not in w)
    look = Worn(bodies)
    for sex in options.get("sexes", "Man,Woman").split(","):
        told = {which: dict(np.load(work / f"light_{sex}_{which}{options['tag']}.npz")) for which in ("Middle", *ENDS)}
        made = {which: parts_of(one) for which, one in told.items()}
        was = {which: [piece["corners"].copy() for piece in some] for which, some in made.items()}
        export.come_along(look, sex, made)
        along = {which: [piece["corners"].copy() for piece in some] for which, some in made.items()}
        export.covering(look, sex, made)
        for which, some in made.items():
            for n, piece in enumerate(some):
                if piece["stiff"]:                  # a buckle does not bend: it goes as one piece, by the mean of its points' ways
                    piece["corners"] = was[which][n] + (piece["corners"] - was[which][n]).mean(0)
                slot = piece["slot"].upper()
                told[which][f"points_{slot}"] = told[which][f"points_{slot}"].astype(float)
                told[which][f"points_{slot}"][piece["own"]] = piece["corners"]
        for slot in SLOTS:
            faces, uv, many = turned.flipped(told["Middle"][f"points_{slot}"], told["Middle"][f"faces_{slot}"], told["Middle"][f"uv_{slot}"])
            for one in told.values():
                one[f"faces_{slot}"], one[f"uv_{slot}"] = faces, uv
            own = [n for n, piece in enumerate(made["Middle"]) if piece["slot"] == slot.capitalize()]
            far = [max(float(np.linalg.norm(after[which][n] - before[which][n], axis=1).max()) for which in made for n in own)
                   for before, after in ((was, along), (along, {which: [piece["corners"] for piece in some] for which, some in made.items()}))]
            print(f"## {sex} {slot}: with the body's new shoulder tops up to {far[0]:.2f} cm, for both sliders up to {far[1]:.2f} cm; {many} pairs of triangles laid anew, "
                  f"{len(turned.turned(told['Middle'][f'points_{slot}'], faces))} still turned", flush=True)
        for which, one in told.items():
            np.savez_compressed(work / f"light_{sex}_{which}{options['to']}.npz", **one)


def shown_through(material, label):
    """Makes a surface send out, unlit, what it keeps under `label` (or its plain value, where it keeps none)."""
    tree = material.node_tree
    out = next(node for node in tree.nodes if node.type == "OUTPUT_MATERIAL" and node.is_active_output)
    glow = tree.nodes.get("bake glow") or tree.nodes.new("ShaderNodeEmission")
    glow.name = "bake glow"
    kept = tree.nodes.get(label)
    if kept is not None:
        tree.links.new(kept.outputs[2 if label == "clean colour" else 0], glow.inputs["Color"])
    else:
        for link in list(glow.inputs["Color"].links):
            tree.links.remove(link)
        skin = next((node for node in tree.nodes if node.type == "BSDF_PRINCIPLED"), None)
        value = {"clean colour": tuple(skin.inputs["Base Color"].default_value)[:3] if skin else (0.0, 0.0, 0.0),
                 "clean rough": (skin.inputs["Roughness"].default_value if skin else 1.0,) * 3,
                 "clean metal": (0.0,) * 3, "wear": (0.0,) * 3}[label]
        glow.inputs["Color"].default_value = (*value, 1.0)
    tree.links.new(glow.outputs[0], out.inputs["Surface"])


def bake(words):
    import blender_kit as kit
    import bpy
    import player_clothes_body as pb
    import player_leather_real as real

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name = (w for w in words if "=" not in w)
    bodies, work, tag = pathlib.Path(bodies), pathlib.Path(work), options.get("tag", "")
    sex, which = name.split("_", 1)
    kit.fresh_scene()
    kit.use_graphics_card(8)
    scene = bpy.context.scene
    scene.cycles.use_denoising = False
    things = real.fine_model(pb.Body(bodies, sex, which), np.load(work / f"leather_{name}{tag}.npz"), np.load(work / f"laid_{name}{tag}.npz"), 1.0)
    told = np.load(work / f"light_{name}{tag}.npz")
    kept = work / f"bake_{name}{tag}.npz"
    out = dict(np.load(kept)) if kept.exists() else {}
    for slot in options.get("slots", ",".join(SLOTS)).split(","):
        target = light_thing(told, slot)
        side = SIDE[slot]
        picture = bpy.data.images.new(f"bake {slot}", side, side, alpha=False, float_buffer=True, is_data=True)
        material = bpy.data.materials.new(f"light {slot}")
        material.use_nodes = True
        node = material.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = picture
        material.node_tree.nodes.active = node
        target.data.materials.append(material)
        fine = [thing for where, _, thing in things if where == slot]
        for thing in bpy.data.objects:
            thing.hide_render = thing is not target and thing not in fine
            thing.select_set(thing in fine)
        target.select_set(True)
        bpy.context.view_layer.objects.active = target
        for word, what, samples in PASSES:
            scene.cycles.samples = samples
            if what not in ("NORMAL", "AO"):
                for surface in {slot_.material for thing in fine for slot_ in thing.material_slots}:
                    shown_through(surface, what)
            bpy.ops.object.bake(type=what if what in ("NORMAL", "AO") else "EMIT", use_selected_to_active=True, cage_extrusion=OUT, max_ray_distance=FAR,
                                margin=8, use_clear=True, normal_space="TANGENT")
            got = np.zeros(side * side * 4, np.float32)
            picture.pixels.foreach_get(got)
            out[f"{slot}_{word}"] = got.reshape(side, side, 4)[::-1, :, :3].astype(np.float16)         # the top row first
            print(f"## {slot} {word}: mean {got.reshape(-1, 4)[:, :3].mean(axis=0).round(3)}", flush=True)
        target.hide_render = True
        np.savez_compressed(kept, **out)
    print(f"## {name}: baked {sorted({k.split('_')[0] for k in out})}", flush=True)


def to_shown(linear):
    linear = np.clip(linear, 0.0, 1.0)
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)


def names(slot: str, sex: str, kind: str) -> str:
    return f"T_Leather_{slot.capitalize()}_{sex}_Soft_{kind}.png"


def pictures(words):
    """Writes the baked numbers as the game's pictures. Runs without Blender."""
    from PIL import Image

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, name, to = (w for w in words if "=" not in w)
    work, to, tag = pathlib.Path(work), pathlib.Path(to), options.get("tag", "")
    to.mkdir(parents=True, exist_ok=True)
    told, sex = np.load(work / f"bake_{name}{tag}.npz"), name.split("_", 1)[0]
    for slot in SLOTS:
        if f"{slot}_normal" not in told:
            continue
        got = {word: told[f"{slot}_{word}"].astype(np.float32) for word, _, _ in PASSES}
        side = got["normal"].shape[0]
        normal = got["normal"].copy()
        normal[:, :, 1] = 1.0 - normal[:, :, 1]                               # green down, as the engine reads it
        made = {"Color": to_shown(got["colour"]), "Normal": normal,
                "Masks": np.dstack([got["hollows"][:, :, 0], got["rough"][:, :, 0], got["metal"][:, :, 0]]), "Wear": got["wear"]}
        if slot == "HEAD":                          # the inside of the hood: dark with depth, dull, no material, nothing worn
            corner = (slice(0, int(side * (1 - CORNER))), slice(int(side * CORNER), side))
            for kind, value in (("Color", to_shown(np.array(BEHIND))), ("Normal", (0.5, 0.5, 1.0)), ("Masks", (1.0, 1.0, 0.0)), ("Wear", (0.0, 0.0, 0.0))):
                made[kind][corner] = value
        for kind, value in made.items():
            image = Image.fromarray((np.clip(value, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")
            if kind == "Wear":
                image = image.resize((side // 2, side // 2), Image.BOX)
            image.save(to / names(slot, sex, kind))
        print(f"## {slot}: {side} points a side, {', '.join(names(slot, sex, kind) for kind in made)}", flush=True)


def weights_of(body, points, faces, rigid, rounds=6):
    """The weights of the skin next to each point, evened out along the net; every point of a `rigid` part (a number a point, or -1)
    has that part's one set; at most four bones a point."""
    import player_clothes_worn as worn
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    tree = BVHTree.FromPolygons(body.corners.tolist(), body.faces.tolist())
    w = np.zeros((len(points), len(body.bones)))
    for i, p in enumerate(points):
        at, _, face, _ = tree.find_nearest(Vector(p))
        corners = body.faces[face]
        near = 1 / (np.linalg.norm(body.corners[corners] - np.array(at), axis=1) + 0.05)
        w[i] = (near[:, None] * body.weights[corners]).sum(0) / near.sum()
    edges = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 3]] for k in range(3)]), 1), axis=0)
    many = np.bincount(edges.ravel(), minlength=len(w))[:, None]
    for _ in range(rounds):
        more = np.zeros_like(w)
        np.add.at(more, edges[:, 0], w[edges[:, 1]])
        np.add.at(more, edges[:, 1], w[edges[:, 0]])
        w = np.where(many > 0, 0.5 * w + 0.5 * more / np.maximum(many, 1), w)
    for part in np.unique(rigid[rigid >= 0]):
        w[rigid == part] = w[rigid == part].mean(0)
    return worn.fewest(w)


def under_it(body, points, faces) -> dict:
    """How much of each part of the skin lies under a piece: {part of the body: the share of its points over which the piece lies,
    looking 5 cm out from the skin}. The parts are the skin that follows each group of bones (`LIMBS`)."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    tree = BVHTree.FromPolygons(points.tolist(), faces.tolist())
    most = np.array(body.bones)[body.weights.argmax(1)]
    out = {}
    for limb, words_ in LIMBS.items():
        of_limb = np.flatnonzero([any(bone.startswith(word) for word in words_) for bone in most])
        hit = [tree.ray_cast(Vector(body.corners[i] - body.normals[i] * 0.3), Vector(body.normals[i]), 5.3)[0] is not None for i in of_limb]
        out[limb] = round(float(np.mean(hit)), 3) if len(hit) else 0.0
    return out


def meshes(words):
    """The seven pieces of each sex as files for the engine: bound to the body's skeleton in its rest pose, with the sliders' four
    morph targets and the one material place `Gear_Soft`; each is read back and compared."""
    import bpy
    import player_clothes_body as pb
    from mathutils import Matrix

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, to = (pathlib.Path(w) for w in words if "=" not in w)
    tag = options.get("tag", "")
    to.mkdir(parents=True, exist_ok=True)
    for sex in options.get("sexes", "Man,Woman").split(","):
        told = {which: np.load(work / f"light_{sex}_{which}{tag}.npz") for which in ("Middle", *ENDS)}
        body, said = pb.body_now(bodies, sex, "Middle"), {}
        for slot in SLOTS:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.import_scene.fbx(filepath=str(pb.BODIES / sex / f"{sex}_L0.fbx"), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
            frame = next(t for t in bpy.data.objects if t.type == "ARMATURE")
            world, tables = np.array(frame.matrix_world), {}
            for bone in frame.data.bones:
                table = world @ np.array(bone.matrix_local)
                table[:3, 3] /= np.linalg.norm(world[:3, 0])
                table[:3, :3] /= np.linalg.norm(table[:3, :3], axis=0)
                tables[bone.name] = table, bone.parent.name if bone.parent else None
            bpy.ops.wm.read_factory_settings(use_empty=True)
            # THIS NAME ONLY: the engine leaves out a node called Armature and makes one more bone out of any other
            holder = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
            bpy.context.scene.collection.objects.link(holder)
            bpy.context.view_layer.objects.active = holder
            bpy.ops.object.mode_set(mode="EDIT")
            for bone, (table, _) in tables.items():
                made = holder.data.edit_bones.new(bone)
                made.head, made.tail = (0, 0, 0), (0, 4, 0)
                made.matrix = Matrix(table.tolist())
            for bone, (_, parent) in tables.items():
                if parent:
                    holder.data.edit_bones[bone].parent = holder.data.edit_bones[parent]
            bpy.ops.object.mode_set(mode="OBJECT")
            middle = told["Middle"]
            points, faces, ride = middle[f"points_{slot}"], middle[f"faces_{slot}"], middle[f"ride_{slot}"]
            rigid = np.where(np.isin(ride[:, 0].astype(int), middle[f"stiff_{slot}"]), ride[:, 0].astype(int), -1)      # a buckle or a plate does not bend
            weights = weights_of(body, points, faces, rigid)
            file = f"SKM_Leather_{slot.capitalize()}_{sex}"
            mesh = bpy.data.meshes.new(file)
            mesh.from_pydata(points.tolist(), [], faces.tolist())
            mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
            mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", middle[f"uv_{slot}"].astype(np.float32).ravel())
            mesh.materials.append(bpy.data.materials.new(PLACE))
            thing = bpy.data.objects.new(file, mesh)
            bpy.context.scene.collection.objects.link(thing)
            for k, bone in enumerate(body.bones):
                held = np.flatnonzero(weights[:, k] > 0.001)
                if len(held):
                    if bone not in tables:
                        raise ValueError(f"{file}: the body's skeleton has no bone {bone}")
                    group = thing.vertex_groups.new(name=bone)
                    for i in held.tolist():
                        group.add((i,), float(weights[i, k]), "REPLACE")
            thing.shape_key_add(name="Basis", from_mix=False)
            for which in ENDS:
                thing.shape_key_add(name=which, from_mix=False).data.foreach_set("co", told[which][f"points_{slot}"].astype(np.float32).ravel())
            thing.parent = holder
            thing.modifiers.new("Armature", "ARMATURE").object = holder
            for one in bpy.context.scene.objects:
                one.select_set(True)
            bpy.ops.export_scene.fbx(filepath=str(to / f"{file}.fbx"), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                                     mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                                     axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="NONE")
            bones = (weights > 0.001).sum(1)
            said[file] = {"triangles": len(faces), "points": len(points), "bones a point": [int(bones.min()), int(bones.max())],
                          "skin under it": under_it(body, points, faces)} | read_back(
                to / f"{file}.fbx", {"Basis": points} | {which: told[which][f"points_{slot}"] for which in ENDS}, tables)
            print(f"## {file}: {said[file]}", flush=True)
        (work / f"meshes_{sex}{tag}.json").write_text(json.dumps(said, indent=1), encoding="utf-8")


def read_back(path, points: dict, tables: dict) -> dict:
    """The file as it was written, read again: bones, points, morph targets, and at most four bones a point."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
    thing, frame = (next(t for t in bpy.data.objects if t.type == kind) for kind in ("MESH", "ARMATURE"))
    world = np.array(thing.matrix_world)
    size, off = np.linalg.norm(world[:3, 0]), {}
    for key in thing.data.shape_keys.key_blocks:
        p = np.array([v.co for v in key.data]) @ world[:3, :3].T + world[:3, 3]
        off[key.name] = float(np.abs(p / size - points[key.name]).max())
    where = np.array(frame.matrix_world)
    joints = max(float(np.abs((where @ np.array(b.matrix_local))[:3, 3] / np.linalg.norm(where[:3, 0]) - tables[b.name][0][:3, 3]).max()) for b in frame.data.bones)
    most = max(len(v.groups) for v in thing.data.vertices)
    if set(off) != {"Basis", *ENDS} or max(off.values()) > 0.01 or joints > 0.01 or most > 4 or len(frame.data.bones) != len(tables):
        raise ValueError(f"{path.name} is not what was to be written: {off}, joints {joints}, bones a point {most}")
    return {"read back": {"morph targets off by, cm": round(max(off.values()), 4), "bones": len(frame.data.bones), "bones off by, cm": round(joints, 4)}}


def page(words):
    """`Leather.json`, the hand-over page: every mesh and picture, and a row a piece. Runs without Blender, after `meshes` and `pictures`."""
    from PIL import Image

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, to = (pathlib.Path(w) for w in words if "=" not in w)
    tag = options.get("tag", "")
    told = {"look": "Leather", "sexes": ["Man", "Woman"], "slots": [slot.capitalize() for slot in SLOTS], "morphs": list(ENDS), "meshes": {}, "pictures": {},
            "covers": {}, "rows": {}, "items": {}}
    for sex in told["sexes"]:
        said = json.loads((work / f"meshes_{sex}{tag}.json").read_text(encoding="utf-8"))
        for slot in SLOTS:
            file, kinds = f"SKM_Leather_{slot.capitalize()}_{sex}", ("Color", "Normal", "Masks", "Wear")
            for kind in kinds:
                with Image.open(to / names(slot, sex, kind)) as picture:
                    told["pictures"][names(slot, sex, kind)[:-4]] = {"side": picture.size[0]}
            if not (to / f"{file}.fbx").is_file():
                raise ValueError(f"{file}.fbx is not in {to}")
            told["meshes"][file] = {"file": f"{file}.fbx", "slot": slot.capitalize(), "sex": sex, "morphs": list(ENDS), **said[file],
                                    "places": [{"place": PLACE, "look": f"MI_Leather_{slot.capitalize()}_{sex}_Soft",
                                                "pictures": {kind: names(slot, sex, kind)[:-4] for kind in kinds}}]}
    for slot, (colour, rough) in COVERS.items():
        for kind, value in (("Color", to_shown(np.array(colour))), ("Normal", (0.5, 0.5, 1.0)), ("Masks", (1.0, rough, 0.0))):
            name = f"T_Leather_{slot.capitalize()}_Cover_{kind}"
            Image.fromarray(np.zeros((8, 8, 3), np.uint8) + (np.array(value) * 255 + 0.5).astype(np.uint8)).save(to / f"{name}.png")
            told["pictures"][name] = {"side": 8}
        told["covers"][slot.capitalize()] = {"look": f"MI_Leather_{slot.capitalize()}_Cover",
                                             "pictures": {kind: f"T_Leather_{slot.capitalize()}_Cover_{kind}" for kind in ("Color", "Normal", "Masks")},
                                             "deeper": DEEPER}
    for slot, row in ROWS.items():
        told["rows"][slot.capitalize()] = row | {"mans": f"SKM_Leather_{slot.capitalize()}_Man", "womans": f"SKM_Leather_{slot.capitalize()}_Woman",
                                                  "cover": told["covers"].get(slot.capitalize(), {}).get("look")}
        item = to / "items" / f"T_Item_{row['base']}.png"
        told["items"][row["base"]] = {"file": f"items/{item.name}", "there": item.is_file()}
    told["wear"] = ("Color, Normal and Masks are the CLEAN piece. Wear (half the side): red rubbed, green dirty, blue broken; no alpha, the set has no "
                    "gilding. One number, Condition, 0 beaten to 1 pristine, lays it on; until the game sets it, 0.6.")
    (to / "Leather.json").write_text(json.dumps(told, indent=1), encoding="utf-8")
    print(f"## Leather.json: {len(told['meshes'])} meshes, {len(told['pictures'])} pictures, {len(told['rows'])} rows, "
          f"{sum(v['there'] for v in told['items'].values())} item pictures", flush=True)


#: The side of a pair an item's picture shows: the right shoulder has the three plates.
ONE_OF_A_PAIR = {"HANDS": 1, "BOOTS": 1, "SHOULDERS": -1}


def framed(corners, back, half, room=1.06):
    """Where a camera that looks along `-back` with the half angle `half` aims, and how far it stands, so that `corners` fill its
    square picture with a little `room`."""
    right = np.cross([0.0, 0.0, 1.0], back)
    right /= np.linalg.norm(right)
    up = np.cross(back, right)
    across, along = corners @ right, corners @ up
    middle = corners.mean(0)
    middle = middle + right * (0.5 * (across.min() + across.max()) - middle @ right) + up * (0.5 * (along.min() + along.max()) - middle @ up)
    reach = 0.5 * max(across.max() - across.min(), along.max() - along.min())
    return middle, room * reach / math.tan(half) + float(((corners - middle) @ back).max())


def items(words):
    """A picture of each piece by itself for the bag, 256 points a side on nothing: the fine model's piece from three-quarter, a
    little from above; the hood stands empty, dark inside."""
    import blender_kit as kit
    import bpy
    import gear_stage
    import player_clothes_body as pb
    import player_leather_real as real

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name, to = (w for w in words if "=" not in w)
    bodies, work, to, tag = pathlib.Path(bodies), pathlib.Path(work), pathlib.Path(to) / "items", options.get("tag", "")
    to.mkdir(parents=True, exist_ok=True)
    sex, which = name.split("_", 1)
    # `up` too: larger and named Up_, for the pictures in the shape of their cells (`tools/inventory_pictures.py grid <folder>`)
    made, points = ("Up_", 512) if "up" in options else ("T_Item_", 256)
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 128)))
    things = real.fine_model(pb.Body(bodies, sex, which), np.load(work / f"leather_{name}{tag}.npz"), np.load(work / f"laid_{name}{tag}.npz"), 0.6)
    aim = gear_stage.light()
    aim(float(options.get("sun", 30.0)))            # dark leather on nothing: twice the stage's sun, or the bag shows a dark patch
    bpy.context.scene.render.film_transparent = True
    bpy.context.scene.render.image_settings.color_mode = "RGBA"
    for thing in bpy.data.objects:                  # the stage's floor and walls are not in an item's picture
        if thing.type == "MESH" and all(thing is not one for _, _, one in things):
            thing.hide_render = True
    for slot in options.get("slots", ",".join(SLOTS)).split(","):
        shown = [thing for where, _, thing in things if where == slot]
        for where, _, thing in things:
            thing.hide_render = where != slot
        corners = np.vstack([np.array([v.co for v in thing.data.vertices]) for thing in shown])
        if slot in ONE_OF_A_PAIR:                   # one of a pair fills the picture better than two far apart
            side = ONE_OF_A_PAIR[slot]
            for thing in shown:
                thing.hide_render = float(np.mean([v.co[0] for v in thing.data.vertices])) * side < 0.0
            corners = corners[corners[:, 0] * side > 0]
        turn, lift = math.radians(35.0), math.radians(18.0)
        back = np.array([math.sin(turn) * math.cos(lift), -math.cos(turn) * math.cos(lift), math.sin(lift)])
        middle, far = framed(corners, back, math.radians(6.0))
        place = middle + far * back
        for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
            bpy.data.objects.remove(thing)
        kit.camera(tuple(place), tuple(middle), 12.0)
        kit.picture(to / f"{made}{ROWS[slot]['base']}.png", (points, points), look=gear_stage.LOOK)
        print(f"## made {made}{ROWS[slot]['base']}.png", flush=True)


def look(words):
    import blender_kit as kit
    import bpy
    import gear_stage
    import player_clothes_body as pb
    import player_leather_real as real

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, name, pictures_ = (w for w in words if "=" not in w)
    bodies, work, pictures_, tag = pathlib.Path(bodies), pathlib.Path(work), pathlib.Path(pictures_), options.get("tag", "")
    sex, which = name.split("_", 1)
    wide = int(options.get("wide", 700))
    body = pb.Body(bodies, sex, which)
    for word in ("light", "fine"):
        kit.fresh_scene()
        kit.use_graphics_card(int(options.get("samples", 96)))
        if word == "fine":
            real.fine_model(body, np.load(work / f"leather_{name}{tag}.npz"), np.load(work / f"laid_{name}{tag}.npz"), 1.0)
        else:
            kit.new_mesh("skin", body.corners, body.faces).data.materials.append(kit.plain("skin", *real.SKIN))
            told = np.load(work / f"light_{name}{tag}.npz")
            for slot in SLOTS:
                thing = light_thing(told, slot)
                material = bpy.data.materials.new(f"baked {slot}")
                material.use_nodes = True
                tree = material.node_tree
                skin = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
                read = {}
                for kind in ("Color", "Normal", "Masks"):
                    read[kind] = tree.nodes.new("ShaderNodeTexImage")
                    read[kind].image = bpy.data.images.load(str(pictures_ / names(slot, sex, kind)))
                    read[kind].image.colorspace_settings.name = "sRGB" if kind == "Color" else "Non-Color"
                masks, bend = tree.nodes.new("ShaderNodeSeparateColor"), tree.nodes.new("ShaderNodeSeparateColor")
                back, up, bump = tree.nodes.new("ShaderNodeCombineColor"), tree.nodes.new("ShaderNodeMath"), tree.nodes.new("ShaderNodeNormalMap")
                up.operation = "SUBTRACT"
                up.inputs[0].default_value = 1.0
                for a, b in ((read["Masks"].outputs[0], masks.inputs[0]), (read["Normal"].outputs[0], bend.inputs[0]), (bend.outputs[1], up.inputs[1]),
                             (bend.outputs[0], back.inputs[0]), (up.outputs[0], back.inputs[1]), (bend.outputs[2], back.inputs[2]),
                             (back.outputs[0], bump.inputs["Color"]), (bump.outputs[0], skin.inputs["Normal"]),
                             (read["Color"].outputs[0], skin.inputs["Base Color"]), (masks.outputs[1], skin.inputs["Roughness"]),
                             (masks.outputs[2], skin.inputs["Metallic"])):
                    tree.links.new(a, b)
                thing.data.materials.append(material)
        aim = gear_stage.light()
        aim(float(options.get("sun", 40.0)))
        for view in ("front", "game"):
            for thing in [t for t in bpy.data.objects if t.type == "CAMERA"]:
                bpy.data.objects.remove(thing)
            if view == "game":
                kit.camera((0, -640 * math.cos(math.radians(60.0)), 96 + 640 * math.sin(math.radians(60.0))), (0, 0, 96), 10.0)
            else:
                kit.camera((0, -640, 96), (0, 0, 91), 10.0)
            kit.picture(work / f"game_{name}{tag}_{word}_{view}.png", (wide, int(wide * 1.9)), look=gear_stage.LOOK)
            print(f"## made {word} {view}", flush=True)


if __name__ == "__main__":
    if "--" in sys.argv:
        told_ = sys.argv[sys.argv.index("--") + 1:]
        {"light": light, "bake": bake, "look": look, "meshes": meshes, "items": items}[told_[0]](told_[1:])
    else:
        {"fit": fit, "pictures": pictures, "page": page}[sys.argv[1]](sys.argv[2:])
