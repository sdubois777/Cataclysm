"""The iron set in photographed materials: its pictures baked from its own plates, and the set drawn as the game draws it, at any condition.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_iron_real.py --
    B places <work folder> <Sex>                                       one place in a picture for every face: `<work>/game/atlas_<Sex>.npz`
    B bake   <work folder> <Sex> [slots=Chest,...] [size=1.0]           `<work>/game/bake_<Sex>_<Slot>_<Solid|Soft>_<colour|normal|orm|wear>.png`
    python tools/models/player_iron_real.py gaps <work folder> <Sex>    after a bake, outside Blender: what no face reads is filled from beside it
    B look   <work folder> <Sex> [conditions=0.6] [views=front,side,back,game] [grey=1] [body=Weight_High] [word=]   pictures on the calibrated stage (`gear_stage`)

WHY (the owner, 2026-12-31: "everything looks a bit too... bright and shiny/cartoony", "our models and everything look off from real life"): this set
was painted from formulas, and its borders were two to five times too thick. ITS SHAPES STAY: every plate is `player_armour`'s. What is new is what
lies on them: steel, old gilding, wool, leather and mail from `real_surfaces.py`, each at its true size, under the forms the smith cut
(`set_ornament.py`, `cuirass_ornament.py`: `_form` and `_marks`).

EVERY FACE HAS A PLACE OF ITS OWN in its slot's picture (`places`). Until now a cord, a bead and a strap read one short picture eight times round a
plate, and left and right the same one: no wear could be different in two places. THE PLATES ARE BAKED ONTO THEMSELVES: nothing but the surface is
finer than the mesh the game gets, so no ray has to find another one.

WHAT IS BAKED is the clean piece and how early each place of it wears (`tools/gear_wear.py`); `look` lays the wear on with that module's own steps, so
a picture made here at condition 0 is the game's at condition 0. Centimetres.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import gear_look_iron as iron  # noqa: E402
import gear_wear  # noqa: E402
import player_gear_export as export  # noqa: E402
import real_surfaces as rs  # noqa: E402

RINGS = pathlib.Path("C:/gm1_shots/w/rings.npz")        # one tile of modelled mail (`mail_rings.py` makes it anew)
LONGEST = 46.0              # a strip longer than this is cut into parts in its picture, cm
FINE = 0.9                  # the baked copy's edges are at most this long, cm: what is told point by point (how near the plate's edge) is that fine
SIDE, SIDES = 1024, {("Chest", "Gear_Solid"): 2048, ("Chest", "Gear_Soft"): 2048}
SLOT_SOFT = {"Belt": 1024}
TWICE = 2                   # baked this many times finer, then averaged

IRON = (0.066, 0.061, 0.055)
GOLD = (0.290, 0.200, 0.103)
OXBLOOD = (0.036, 0.0052, 0.0042)
BLACK = (0.011, 0.0095, 0.008)
LOOKS = {
    "iron": rs.Look("Metal046B", "steel", tone=IRON, keep=0.25, depth=0.010, rough=(0.04, 1.0)),
    "mail": rs.Look("Metal046B", "steel", tone=(0.105, 0.097, 0.088), keep=0.35, depth=0.004, rough=(0.02, 1.0)),
    "leather": rs.Look("brown_leather", "leather", tone=(0.026, 0.0165, 0.0105), keep=0.35, depth=0.022, rough=(0.02, 1.0), bare=(0.15, 0.095, 0.055), size=0.55),
    "cloth": rs.Look("caban", "cloth", tone=OXBLOOD, keep=0.05, depth=0.040, turn=False, bare=(0.085, 0.030, 0.024), size=0.6),
    "hose": rs.Look("poly_wool_herringbone", "cloth", tone=(0.026, 0.0225, 0.020), keep=0.10, depth=0.05, turn=False, bare=(0.07, 0.062, 0.055)),
}
GILDED = rs.Look("Metal048C", "steel", tone=GOLD, keep=0.30)
MATERIAL = {"plate": "iron", "rim": "iron", "rivet": "iron", "gilt": "iron", "strap": "leather", "cloth": "cloth", "hose": "hose", "mail": "mail"}
#: What the engine's two parents are told of this set (`gear_wear.BARE`, `BEATEN`, `FADED`, `UNDER`), by material.
BARE = {which: iron.BARE["Chest", which] for which in ("Solid", "Soft")}
NEGLECT = {which: iron.NEGLECT["Chest", which] for which in ("Solid", "Soft")}


# ------------------------------------------------------------------ the pieces
def figure(work, sex: str) -> list:
    """The set's pieces on the middle body as it is today."""
    made = {export.MIDDLE: iron.as_made(pathlib.Path(work), sex, export.MIDDLE)}
    export.come_along(iron, sex, made)
    return made[export.MIDDLE]


def unit(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)


def told(piece) -> tuple:
    """(triangles [t, 3], their places in the piece's own picture or None, their places in centimetres [t, 3, 2] or None, each triangle's part)."""
    flat = dict(piece, faces=[face for face in piece["faces"] if len(face) <= 4])
    ends = [face for face in piece["faces"] if len(face) > 4]
    corners, places = export.triangles(flat)
    points = np.asarray(piece["corners"], dtype=float)
    cm = None
    if places is not None:
        per = export.measure(points, corners, places)
        cm = places * per
    elif piece["kind"] != "rivet" and (net := export.net_of(dict(piece, faces=flat["faces"]))) is not None:
        _, cm = export.triangles(dict(flat, uv=net[0], round=None if net[1] is None else np.full(len(net[0]), net[1])))
    part = np.zeros(len(corners), int)
    if cm is not None:
        for axis in (0, 1):
            low = cm[..., axis].min(1) - cm[..., axis].min()
            if low.max() > LONGEST:
                pieces = math.ceil((cm[..., axis].max() - cm[..., axis].min()) / LONGEST)
                part += np.minimum(((low + 1e-3) / ((cm[..., axis].max() - cm[..., axis].min()) / pieces)).astype(int), pieces - 1) * (100 if axis else 1)
    elif piece["kind"] == "rivet":                                  # seen from straight above
        way = unit(points[-1] - points[:8].mean(0))
        side = unit(np.cross(way, (0.3, 0.9, 0.1)))
        cm = np.stack((points @ side, points @ np.cross(way, side)), -1)[corners]
    for k, face in enumerate(ends):
        more = np.array([(face[0], face[i], face[i + 1]) for i in range(1, len(face) - 1)])
        way = unit(np.cross(points[more[:, 1]] - points[more[:, 0]], points[more[:, 2]] - points[more[:, 0]]).sum(0))
        side = unit(np.cross(way, (0.0, 1.0, 0.02) if abs(way[1]) < 0.9 else (1.0, 0.0, 0.0)))
        flat_ = np.stack((points @ side, points @ np.cross(way, side)), -1)[more]
        corners, part = np.vstack([corners, more]), np.concatenate([part, np.full(len(more), 10 ** 6 + k)])
        cm = np.concatenate([cm if cm is not None else np.zeros((len(part) - len(more), 3, 2)), flat_])
        places = None if places is None else np.concatenate([places, np.zeros((len(more), 3, 2))])
    return corners, places, cm, part


def side_of(slot: str, material: str) -> int:
    return SIDES.get((slot, material), SIDE)


def places(words) -> None:
    """Lays every face of the set out once: the charts in centimetres, packed by Blender."""
    import blender_kit as kit
    import bpy

    work, sex = pathlib.Path(words[0]), words[1]
    some = figure(work, sex)
    kept = {}
    for slot in export.SLOTS:
        for material in export.MATERIALS:
            own = [n for n, piece in enumerate(some) if piece["slot"] == slot and piece["material"] == material]
            if not own:
                continue
            kit.fresh_scene()
            corners, flat, loose, owner, charts, chart = [], [], [], [], [], 0
            for n in own:
                t, _, cm, part = told(some[n])
                owner.append(np.full(len(t), n))
                loose.append(np.full(len(t), cm is None))
                corners.append(np.asarray(some[n]["corners"], dtype=float)[t])
                places_, of = np.zeros((len(t), 3, 2)) if cm is None else cm.copy(), np.full(len(t), chart)
                for k in np.unique(part) if cm is not None else (0,):
                    here = part == k
                    places_[here] += (1000.0 * (chart % 40), 1000.0 * (chart // 40)) - places_[here].reshape(-1, 2).min(0)          # no two charts touch
                    of[here] = chart
                    chart += 1
                if cm is None:
                    places_[:] = 0.0
                flat.append(places_)
                charts.append(of)
            points, flat, loose, charts = np.concatenate(corners), np.concatenate(flat), np.concatenate(loose), np.concatenate(charts)
            for triangle in np.flatnonzero(~loose):                          # a face that stands across its picture (an end's strip) would be nothing in it
                a, b = flat[triangle, 1] - flat[triangle, 0], flat[triangle, 2] - flat[triangle, 0]
                if abs(a[0] * b[1] - a[1] * b[0]) < 1e-5:
                    flat[triangle, 2] += (0.02, 0.02)
            # A CHART IS WHAT HANGS TOGETHER: its corners are one where place and picture are the same
            same = np.concatenate((np.repeat(charts, 3)[:, None], np.round(points.reshape(-1, 3), 3), np.round(flat.reshape(-1, 2), 2)), 1)
            _, first, back = np.unique(same, axis=0, return_index=True, return_inverse=True)
            points, corners = points.reshape(-1, 3)[first], back.reshape(-1, 3)
            flatness = (corners[:, 0] == corners[:, 1]) | (corners[:, 1] == corners[:, 2]) | (corners[:, 2] == corners[:, 0])
            _, once = np.unique(np.sort(corners, 1), axis=0, return_index=True)
            good = np.zeros(len(corners), bool)
            good[once] = True
            good &= ~flatness
            thing = kit.new_mesh("charts", points, corners[good])
            layer = thing.data.uv_layers.new(name="atlas")
            layer.data.foreach_set("uv", (flat[good] / 1000.0).astype(np.float32).ravel())
            bpy.context.view_layer.objects.active = thing
            thing.select_set(True)
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="DESELECT")
            bpy.ops.object.mode_set(mode="OBJECT")
            if loose.any():
                thing.data.polygons.foreach_set("select", loose[good].tolist())
                bpy.ops.object.mode_set(mode="EDIT")
                bpy.ops.mesh.select_mode(type="FACE")
                bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, scale_to_bounds=False)
                bpy.ops.object.mode_set(mode="OBJECT")
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.uv.select_all(action="SELECT")
            bpy.ops.uv.average_islands_scale()
            bpy.ops.uv.pack_islands(rotate=True, rotate_method="ANY", scale=True, margin_method="FRACTION", margin=3.0 / side_of(slot, material), shape_method="CONCAVE")
            bpy.ops.object.mode_set(mode="OBJECT")
            out = np.zeros(6 * len(thing.data.polygons), np.float32)
            thing.data.uv_layers["atlas"].data.foreach_get("uv", out)
            out = out.reshape(-1, 3, 2)
            if len(out) != good.sum():
                raise ValueError(f"{slot} {material}: {len(out)} faces came back of {good.sum()}")
            whole = np.full((len(corners), 3, 2), out[0, 0], np.float32)                       # a face without a surface has one point of it
            whole[good], out = out, whole
            area = lambda p: 0.5 * np.abs((p[:, 1, 0] - p[:, 0, 0]) * (p[:, 2, 1] - p[:, 0, 1]) - (p[:, 2, 0] - p[:, 0, 0]) * (p[:, 1, 1] - p[:, 0, 1]))  # noqa: E731
            real = 0.5 * np.linalg.norm(np.cross(points[corners[:, 1]] - points[corners[:, 0]], points[corners[:, 2]] - points[corners[:, 0]]), axis=1)
            used, side = float(area(out).sum()), side_of(slot, material)
            print(f"## {sex} {slot} {material}: {len(own)} pieces, {len(out)} triangles, {used:.0%} of {side} used, {side * math.sqrt(used / real.sum()):.1f} points a cm", flush=True)
            owner = np.concatenate(owner)
            for n in own:
                kept[str(n)] = out[owner == n]
    (work / "game").mkdir(exist_ok=True)
    np.savez_compressed(work / "game" / f"atlas_{sex}.npz", names=np.array([piece["name"] for piece in some]), **kept)
    print(f"## {sex}: {sum(len(v) for v in kept.values())} triangles in all", flush=True)


# ------------------------------------------------------------------ the fine copies
def finer(points, normals, corners, loops: list, longest: float):
    """Triangles cut at their edges' middles until none is longer than `longest`; what is known at their corners [t, 3, k] goes along."""
    p, n = points[corners], normals[corners]
    while True:
        edge = np.linalg.norm(p - p[:, [1, 2, 0]], axis=2).max()
        if edge <= longest or len(p) > 900000:
            return p, n, loops

        def cut(a):
            m = 0.5 * (a + a[:, [1, 2, 0]])
            return np.concatenate([np.stack((a[:, 0], m[:, 0], m[:, 2]), 1), np.stack((m[:, 0], a[:, 1], m[:, 1]), 1), np.stack((m[:, 2], m[:, 1], a[:, 2]), 1), m])
        long = np.linalg.norm(p - p[:, [1, 2, 0]], axis=2).max(1) > longest
        p, n, loops = (np.concatenate([a[~long], cut(a[long])]) for a in (p, n, None) if a is not None) if False else _cut_some(p, n, loops, long, cut)


def _cut_some(p, n, loops, long, cut):
    return np.concatenate([p[~long], cut(p[long])]), np.concatenate([n[~long], cut(n[long])]), [None if a is None else np.concatenate([a[~long], cut(a[long])]) for a in loops]


def far_from_edge(points, corners, at) -> np.ndarray:
    """How far each of `at` lies from the piece's open edge, cm (20 where it has none)."""
    edges = {}
    for t in corners:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            key = (min(a, b), max(a, b))
            edges[key] = edges.get(key, 0) + 1
    open_ = np.array([key for key, many in edges.items() if many == 1])
    out = np.full(len(at), 20.0)
    if not len(open_):
        return out
    a, way = points[open_[:, 0]], points[open_[:, 1]] - points[open_[:, 0]]
    long = np.maximum((way ** 2).sum(1), 1e-9)
    for start in range(0, len(at), 4000):
        q = at[start:start + 4000, None]
        t = np.clip(((q - a[None]) * way[None]).sum(2) / long[None], 0, 1)
        out[start:start + 4000] = np.linalg.norm(q - a[None] - t[..., None] * way[None], axis=2).min(1)
    return out


def told_of(piece, points, corners, at, body) -> dict:
    """What the wear asks of each point of a piece, 0 to 1: {touch, soil, wet}, and `rim`, its distance from the open edge in cm."""
    name, kind, zero = piece["name"], piece["kind"], np.zeros(len(at))
    soft = lambda x, low, high: (lambda t: t * t * (3 - 2 * t))(np.clip((x - low) / (high - low), 0, 1))  # noqa: E731
    rim = far_from_edge(points, corners, at)
    touch, soil, wet = np.full(len(at), 0.12), zero.copy(), zero.copy()
    low = at[:, 2] - points[:, 2].min()
    if kind in ("plate", "rim", "gilt", "rivet"):
        wet = 0.55 * (1 - soft(low, 0.3, 0.3 + 0.22 * np.ptp(points[:, 2])))            # water runs down and stays at a plate's lower edge
        if name.startswith("sabaton"):
            soil, wet = 0.95 * (1 - soft(at[:, 2], 1.0, 15.0)), np.maximum(wet, 0.5 * (1 - soft(at[:, 2], 2.0, 12.0)))
        if "hand" in name or "finger" in name or "thumb" in name:
            touch = np.full(len(at), 0.45)
        if name.startswith(("elbow", "knee")):
            touch = np.full(len(at), 0.38)
        if name.startswith("fauld"):
            touch = np.full(len(at), 0.28)
    elif name.startswith("skirt"):
        soil = np.maximum(1.05 * (1 - soft(low, 1.0, 13.0)), 0.06)
        touch = 0.12 + 0.75 * (1 - soft(low, 0.0, 2.2))
    elif kind == "strap":
        touch = np.full(len(at), 0.42)
    elif kind == "hose":
        soil = 0.8 * (1 - soft(at[:, 2], 30.0, 52.0))
        touch = 0.15 + 0.5 * np.exp(-((at[:, 2] - float(body.at["calf_l"][2])) / 6.0) ** 2)
    elif kind == "mail":
        wet = 0.45 * np.exp(-((at[:, 2] - float(body.at["upperarm_l"][2]) + 8.0) / 8.0) ** 2)
    else:
        soil = np.full(len(at), 0.22)
    return {"touch": touch, "soil": soil, "wet": wet, "rim": rim}


def things_of(some: list, atlas, slot: str, material: str, body) -> list:
    """The pieces of one picture set as fine copies in the scene, each with its material, its places and what the wear asks."""
    import blender_kit as kit
    import player_clothes_body as pb

    made, out = {}, []
    for n, piece in enumerate(some):
        if piece["slot"] != slot or piece["material"] != material:
            continue
        points = np.asarray(piece["corners"], dtype=float)
        corners, own, _, _ = told(piece)
        welded, back = np.unique(np.round(points, 3), axis=0, return_inverse=True)            # a closed strip has its first points twice
        normals = pb.normals_of(welded, back.reshape(-1)[corners])[back.reshape(-1)]
        p, normal, (own, place) = finer(points, normals, corners, [own, atlas[str(n)].astype(float)], FINE if piece["kind"] != "rivet" else 9.0)
        thing = kit.new_mesh(f"{n} {piece['name']}", p.reshape(-1, 3), np.arange(3 * len(p)).reshape(-1, 3))
        thing.data.normals_split_custom_set(unit(normal.reshape(-1, 3)).tolist())
        for layer, uv in (("plate", own), ("atlas", place)):
            if uv is not None:
                thing.data.uv_layers.new(name=layer).data.foreach_set("uv", uv.astype(np.float32).ravel())
        if piece["kind"] == "mail":
            thing.data.uv_layers.new(name="mail").data.foreach_set("uv", (own * 6.0).astype(np.float32).ravel())
        thing.data.uv_layers.active = thing.data.uv_layers["atlas"]
        for word, values in told_of(piece, points, corners, p.reshape(-1, 3), body).items():
            rs.painted(thing, word, values)
        rs.painted(thing, "panel", np.full(len(p), 10.0 + n), on_faces=True)
        key = (piece["kind"] == "gilt", piece["kind"], piece["picture"])
        if key not in made:
            made[key] = surface(piece)
        thing.data.materials.append(made[key])
        out.append(thing)
    return out


# ------------------------------------------------------------------ the materials
WORK: dict = {}         # {"folder": where the smith's pictures are, "trousers": ...}


def surface(piece):
    """The clean material of a kind of piece, with how early it wears: `real_surfaces`', and on it what the smith made."""
    kind = piece["kind"]
    if kind == "shadow":
        return rs.nothing()
    key = MATERIAL[kind]
    look = LOOKS[key]
    material = rs.surface(f"{key} {kind} {piece['picture']}", look, 1.0, edge=0.22, hollow=2.2, dust=30.0)
    n = rs.Nodes(material)
    nodes = n.tree.nodes
    skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    came = lambda socket: socket.links[0].from_socket if socket.links else socket.default_value  # noqa: E731
    value = lambda word: n.new("Attribute", attribute_name=word).outputs["Fac"]  # noqa: E731
    clean, rough, metal = nodes["clean colour"].inputs[6], nodes["clean rough"].inputs[2], nodes["clean metal"].inputs[2]
    wear = nodes["wear"]
    colour, dull, shine, height = came(clean), came(rough), came(metal), n.math("MULTIPLY", came(nodes["height"].inputs[2]), look.depth)
    rubbed, dirty, broken = (came(socket) for socket in wear.inputs[:3])
    place = n.new("TexCoord").outputs["Object"]
    photo = rs.Laid(n, (rs.TILE["Metal053C"] * 1.7,) * 2, True, "panel", 9.0)
    stain = n.light_of(photo.read(rs.files("Metal053C")["rough"]))                       # large irregular stains, from a photo of an old sheet
    gild = n.new("CombineColor", label="gilding", name="gilding")

    form = marks = None
    if piece["picture"] and (WORK["folder"] / f"{piece['picture']}_form.png").exists():
        at = n.new("UVMap", uv_map="plate").outputs[0]
        form = n.light_of(n.picture(WORK["folder"] / f"{piece['picture']}_form.png", True, at))
        marks = n.new("SeparateColor")
        n.put(marks.inputs[0], n.picture(WORK["folder"] / f"{piece['picture']}_marks.png", True, at))
        low, high = WORK["scale"].get(piece["picture"], iron.RELIEF)
        height = n.math("ADD", height, n.math("MULTIPLY", form, (high - low) / 10.0))
    stands = n.math("SUBTRACT", marks.outputs[2], 0.5) if marks else 0.0
    cut_in = n.step(n.math("MULTIPLY", stands, -1.0), 0.03, 0.30) if marks else 0.0
    over = n.step(stands, 0.03, 0.30) if marks else 0.0

    if key == "iron":
        # STEEL: dark and oiled, uneven in large stains, dented, scratched
        scratch = rs.Laid(n, (rs.TILE["Metal038"] * 0.8,) * 2, True, "panel", 4.0).read(rs.files("Metal038")["rough"])
        scratch = n.step(n.math("SUBTRACT", 0.375, n.light_of(scratch)), 0.02, 0.10)
        colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.62, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.72)))
        dull = n.math("ADD", n.math("ADD", dull, n.math("MULTIPLY", n.math("SUBTRACT", stain, 0.45), 0.34)), 0.05)
        colour, dull = n.mix(n.math("MULTIPLY", scratch, 0.45), colour, (0.21, 0.20, 0.185)), n.math("SUBTRACT", dull, n.math("MULTIPLY", scratch, 0.12))
        height = n.math("ADD", height, n.math("MULTIPLY", scratch, -0.010))
        for size, deep, chance in ((8.5, 0.13, 0.42), (3.6, 0.05, 0.52)):
            bent = n.vector("ADD", place, n.vector("SCALE", n.new("TexNoise").outputs["Color"], scale=0.0))
            warp = n.new("TexNoise", noise_dimensions="3D")
            n.put(warp.inputs["Vector"], place)
            n.put(warp.inputs["Scale"], 1.1 / size)
            bent = n.vector("ADD", place, n.vector("SCALE", warp.outputs["Color"], scale=0.9 * size))
            cells = n.new("TexVoronoi", voronoi_dimensions="3D", feature="F1")
            n.put(cells.inputs["Vector"], bent)
            n.put(cells.inputs["Scale"], 1.0 / size)
            which = n.parts(cells.outputs["Color"])
            reach = n.math("ADD", 0.18, n.math("MULTIPLY", which[1], 0.30))
            dent = n.math("SUBTRACT", 1.0, n.step(n.math("DIVIDE", cells.outputs["Distance"], reach), 0.0, 1.0))
            dent = n.math("MULTIPLY", dent, n.math("GREATER_THAN", which[0], chance))
            height = n.math("SUBTRACT", height, n.math("MULTIPLY", dent, deep))
        # GOLD: laid thin on the iron, dull, dark in every cut line
        gilt = 1.0 if kind == "gilt" and not marks else marks.outputs[0] if marks else 0.0
        if gilt != 0.0:
            laid = rs.Laid(n, (rs.TILE["Metal048C"] * 0.6,) * 2, True, "panel", 2.0)
            leaf = rs.files("Metal048C")
            bright = n.math("DIVIDE", n.light_of(laid.read(leaf["colour"], False)), rs.mean_light(leaf["colour"]))
            own = n.vector("SCALE", GOLD, scale=n.math("MULTIPLY", n.math("POWER", bright, 1.6), n.math("ADD", 0.68, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.55))))
            own = n.mix(n.math("MULTIPLY", cut_in, 0.88) if marks else 0.0, own, (0.022, 0.0145, 0.0075))
            flat = n.math("ADD", 0.47, n.math("ADD", n.math("MULTIPLY", n.light_of(laid.read(leaf["rough"])), 0.45), n.math("MULTIPLY", n.math("SUBTRACT", stain, 0.5), 0.22)))
            flat = n.math("ADD", flat, n.math("MULTIPLY", cut_in, 0.25)) if marks else flat
            gilt = n.step(gilt, 0.35, 0.65) if marks else 1.0
            colour, dull, shine = n.mix(gilt, colour, own), n.blend(gilt, dull, flat), n.blend(gilt, shine, 0.94)
        if marks:
            sunk = n.math("MULTIPLY", marks.outputs[1], n.math("SUBTRACT", 1.0, gilt))          # a motif that stands ON a blackened ground (the corner flowers) is gold
            colour, dull, shine = n.mix(n.math("MULTIPLY", sunk, 0.9), colour, BLACK), n.blend(sunk, dull, 0.82), n.blend(sunk, shine, 0.45)
            iron_cut = n.math("MULTIPLY", cut_in, 0.72)
            colour = n.mix(iron_cut, colour, n.vector("SCALE", colour, scale=0.28))
        near = n.math("SUBTRACT", 1.0, n.step(value("rim"), 0.45, 2.4))
        hollow = n.new("AmbientOcclusion", samples=8)
        n.put(hollow.inputs["Distance"], 1.6)
        shut = n.math("SUBTRACT", 1.0, n.step(hollow.outputs["AO"], 0.35, 0.95))
        colour = n.vector("SCALE", colour, scale=n.math("SUBTRACT", 1.0, n.math("MULTIPLY", shut, 0.55)))       # black in corners and under rims
        dull = n.math("ADD", dull, n.math("MULTIPLY", shut, 0.18))
        # HOW EARLY: gold goes from what stands out, and in patches; rust begins where water stays; chips at the rim
        pits = n.math("SUBTRACT", 1.0, n.light_of(rs.Laid(n, (rs.TILE["Metal053C"] * 0.55,) * 2, True, "panel", 5.0).read(rs.files("Metal053C")["metal"])))
        broken = n.math("MULTIPLY", n.math("ADD", n.math("MULTIPLY", pits, 0.62), n.math("MULTIPLY", stain, 0.30)),
                        n.math("ADD", 0.26, n.math("ADD", n.math("MULTIPLY", shut, 0.62), n.math("ADD", n.math("MULTIPLY", near, 0.24), n.math("MULTIPLY", value("wet"), 0.55)))), clamp=True)
        broken = n.math("SUBTRACT", broken, 0.11, clamp=True)                # the soundest third of a plate never rusts: a beaten one is patched with rust, not painted with it
        rubbed = n.math("MAXIMUM", n.math("MULTIPLY", rubbed, 0.9), n.math("MAXIMUM", n.math("MULTIPLY", scratch, 0.78), n.math("MULTIPLY", over, 0.40)), clamp=True)
        kept = n.math("MULTIPLY", n.math("MULTIPLY", n.step(shut, 0.45, 0.95), n.step(pits, 0.40, 0.75)), 0.74)            # and at condition 0.5 already in a hollow and round a rivet
        broken = n.math("MAXIMUM", broken, kept)
        if gilt != 0.0:
            gone = n.math("ADD", n.math("ADD", 0.16, n.math("MULTIPLY", stain, 0.46)), n.math("ADD", n.math("MULTIPLY", over, 0.52) if marks else 0.0, n.math("ADD", n.math("MULTIPLY", near, 0.20), n.math("MULTIPLY", rubbed, 0.30 if marks else 0.24))))
            gone = n.math("MULTIPLY", gone, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", cut_in, 0.4)), clamp=True) if marks else n.math("ADD", gone, 0.0, clamp=True)
            rubbed = n.blend(gilt, rubbed, gone)
            broken = n.blend(n.math("MULTIPLY", gilt, 0.45), broken, 0.0)
        dirty = n.math("MAXIMUM", dirty, n.math("MAXIMUM", n.math("MULTIPLY", cut_in, 0.82) if marks else 0.0, n.math("MULTIPLY", value("soil"), n.math("ADD", 0.35, n.math("MULTIPLY", stain, 0.9)))), clamp=True)
        for socket in gild.inputs:
            n.put(socket, gilt)
        dull = n.math("MAXIMUM", n.math("MINIMUM", dull, 0.92), 0.42)
    elif key == "mail":
        import mail_rings as mr
        import player_mail_real as mail

        mail.rung(material, mr.levels(np.load(RINGS)["tile"]), 0.02, most=0.6)
        colour, dull = came(clean), n.math("MAXIMUM", dull, 0.46)
        broken = n.math("MAXIMUM", came(wear.inputs[2]), n.math("MULTIPLY", value("wet"), n.math("ADD", 0.3, stain)), clamp=True)
        rubbed, dirty, height = came(wear.inputs[0]), came(wear.inputs[1]), None
    else:
        if key == "leather":                          # oiled and handled: the tooling dark, its edges rubbed
            colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.72, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.6)))
            dull = n.math("ADD", dull, n.math("MULTIPLY", n.math("SUBTRACT", stain, 0.5), 0.28))
            if marks:
                colour = n.mix(n.math("MULTIPLY", cut_in, 0.8), colour, (0.006, 0.0042, 0.003))
                colour = n.mix(n.math("MULTIPLY", marks.outputs[0], 0.85), colour, (0.085, 0.060, 0.034))                     # the waxed thread
                colour = n.mix(marks.outputs[1], colour, (0.003, 0.0025, 0.002))
                rubbed = n.math("MAXIMUM", rubbed, n.math("MULTIPLY", over, 0.6), clamp=True)
            edge = n.math("SUBTRACT", 1.0, n.step(value("rim"), 0.05, 0.45))
            rubbed = n.math("MAXIMUM", rubbed, n.math("MULTIPLY", edge, 0.5), clamp=True)
        else:                                         # wool: dark in its folds, paler on them, its hem dirty and bare
            colour = n.vector("SCALE", colour, scale=n.math("ADD", 0.70, n.math("MULTIPLY", n.math("SUBTRACT", 1.0, stain), 0.65)))
            if marks:
                colour = n.vector("SCALE", colour, scale=n.math("SUBTRACT", 1.0, n.math("MULTIPLY", cut_in, 0.35)))
                rubbed = n.math("MAXIMUM", rubbed, n.math("MULTIPLY", over, 0.55), clamp=True)
            hem = n.math("SUBTRACT", 1.0, n.step(value("rim"), 0.0, 1.1))
            dull = n.math("MAXIMUM", dull, 0.80)
            rubbed = n.math("MAXIMUM", rubbed, n.math("MULTIPLY", hem, n.math("ADD", 0.25, n.math("MULTIPLY", stain, 0.7))), clamp=True)
        mud = n.math("MULTIPLY", value("soil"), n.math("ADD", 0.30, n.math("MULTIPLY", stain, 1.0)))
        dirty = n.math("MAXIMUM", dirty, mud, clamp=True)
        colour = n.mix(n.math("MULTIPLY", n.step(mud, 0.45, 1.0), 0.45), colour, (0.024, 0.018, 0.013))                  # a hem that is dragged is never quite clean
    for socket, what in ((clean, colour), (rough, dull), (metal, shine), *zip(wear.inputs, (rubbed, dirty, broken), strict=False)):
        n.put(socket, what)
    if height is not None:
        bump = n.new("Bump")
        n.put(bump.inputs["Height"], height)
        n.put(bump.inputs["Distance"], 1.0)
        n.put(bump.inputs["Strength"], 1.0)
        n.put(skin.inputs["Normal"], bump.outputs[0])
    for socket, what in (("Base Color", nodes["clean colour"].outputs[2]), ("Roughness", nodes["clean rough"].outputs[0]), ("Metallic", nodes["clean metal"].outputs[0])):
        n.put(skin.inputs[socket], what)
    return material


# ------------------------------------------------------------------ the bake
def without_gaps(picture, read):
    """`picture` [side, side, n] with what nothing reads filled from what lies nearest, ever more broadly: seen from afar the game mixes neighbours, and black
    between two pieces would draw a dark seam along both."""
    if read.all() or min(read.shape) < 2:
        return np.where(read[..., None], picture, picture[read].mean(axis=0) if read.any() else picture)
    share = read.reshape(read.shape[0] // 2, 2, read.shape[1] // 2, 2).sum((1, 3))
    told = (picture * read[..., None]).reshape(*(n for half in share.shape for n in (half, 2)), -1).sum((1, 3)) / np.maximum(share, 1)[..., None]
    broad = without_gaps(told, share > 0)
    return np.where(read[..., None], picture, broad.repeat(2, 0).repeat(2, 1))


def gaps(words) -> None:
    """`<work folder> <Man|Woman>`: every baked picture of the sex without its gaps. What was read has a roughness, which is never 0."""
    from PIL import Image

    work, sex = words
    for orm in sorted((pathlib.Path(work) / "game").glob(f"bake_{sex}_*_orm.png")):
        read = np.asarray(Image.open(orm))[..., 1] > 0
        for kind in ("colour", "wear", "orm"):
            file = orm.with_name(orm.name.replace("_orm", f"_{kind}"))
            Image.fromarray(np.rint(without_gaps(np.asarray(Image.open(file)).astype(float), read)).astype(np.uint8)).save(file)
        print(f"## {orm.stem[:-4]}: {100 * read.mean():.0f} of 100 points were read, the rest filled", flush=True)


def bake(words) -> None:
    import blender_kit as kit
    import bpy
    import player_robes_bake as robes

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, sex = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    some, atlas = figure(work, sex), robes.whole(work / "game" / f"atlas_{sex}.npz")
    if [str(name) for name in atlas["names"]] != [piece["name"] for piece in some]:
        raise ValueError("the set has other pieces than its places were laid out for: run `places` again")
    ready(work, sex)
    body = iron.body(sex, export.MIDDLE)
    wanted = options.get("slots", ",".join(export.SLOTS)).split(",")
    for slot in wanted:
        for material in export.MATERIALS:
            if not any(piece["slot"] == slot and piece["material"] == material for piece in some):
                continue
            kit.fresh_scene()
            kit.use_graphics_card(8)
            scene = bpy.context.scene
            scene.cycles.use_denoising = False
            own = things_of(some, atlas, slot, material, body)
            own[0].select_set(True)
            for thing in own:
                thing.select_set(True)
            bpy.context.view_layer.objects.active = own[0]
            how = scene.render.bake
            how.use_selected_to_active, how.use_clear, how.margin, how.margin_type, how.normal_g, how.normal_space = False, True, 10, "EXTEND", "POS_Y", "TANGENT"
            side, seen = int(side_of(slot, material) * float(options.get("size", 1.0))), {}
            bpy.ops.object.join()                                   # one thing: a bake of many clears the picture for each
            for what in robes.PASSES:
                image = bpy.data.images.new(what, side * TWICE, side * TWICE, float_buffer=True, is_data=True)
                for one in bpy.data.materials:
                    if one.use_nodes:
                        node = one.node_tree.nodes.get("target") or one.node_tree.nodes.new("ShaderNodeTexImage")
                        node.name, node.image = "target", image
                        one.node_tree.nodes.active = node
                undo = robes.shown_as(what) if what != "normal" else None
                scene.cycles.samples = 24 if what in ("orm", "wear") else 12 if what == "colour" else 4
                bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT")
                if undo:
                    undo()
                flat = np.empty((side * TWICE) ** 2 * 4, np.float32)
                image.pixels.foreach_get(flat)
                flat = flat.reshape(side, TWICE, side, TWICE, 4).mean((1, 3))[::-1]
                seen[what] = flat[..., :3]
                bpy.data.images.remove(image)
            stem = work / "game" / f"bake_{sex}_{slot}_{export.MATERIALS[material]}"
            bent = seen["normal"] * 2 - 1
            bent = np.where(np.abs(seen["normal"]).max(2, keepdims=True) < 1e-4, (0.0, 0.0, 1.0), unit(bent))
            byte = lambda a: np.clip(np.rint(a * 255), 0, 255).astype(np.uint8)  # noqa: E731
            robes.written(pathlib.Path(f"{stem}_colour.png"), np.clip(np.rint(export.to_shown(np.clip(seen["colour"], 0, 1))), 0, 255).astype(np.uint8))
            robes.written(pathlib.Path(f"{stem}_normal.png"), byte(bent * 0.5 + 0.5))
            robes.written(pathlib.Path(f"{stem}_orm.png"), byte(seen["orm"]))
            robes.written(pathlib.Path(f"{stem}_wear.png"), byte(np.dstack([seen["wear"], seen["gilt"][..., :1]])))
            print(f"## baked {stem.name}: {side} points", flush=True)


def ready(work, sex: str) -> None:
    """Where the smith's pictures are, and what their heights stand for."""
    folder = work / f"{sex}_{export.MIDDLE}"
    WORK.update(folder=folder, scale={path.stem: (float(kept["low"]), float(kept["high"])) for path in folder.glob("*.npz") if "low" in (kept := np.load(path)).files})


# ------------------------------------------------------------------ as the game draws it
def as_the_game(files: dict, soft: bool, state: float, written: bool = False, places: str = "atlas"):
    """A material that reads a set's four pictures and lays the wear on with the steps of `gear_wear.laid_on`. `written`: the pictures are those written for
    the game, whose relief looks down in green and whose wear says where NO gold lies; `places` is the net's own layer of places."""
    import bpy

    material = bpy.data.materials.new("worn")
    material.use_nodes = True
    n = rs.Nodes(material)
    skin = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    at = n.new("UVMap", uv_map=places).outputs[0]
    colour, orm, seen = n.picture(files["colour"], False, at), n.new("SeparateColor"), n.new("SeparateColor")
    n.put(orm.inputs[0], n.picture(files["orm"], True, at))
    worn = n.new("TexImage", interpolation="Linear")
    worn.image = bpy.data.images.load(str(files["wear"]), check_existing=True)
    worn.image.colorspace_settings.name, worn.image.alpha_mode = "Non-Color", "CHANNEL_PACKED"
    n.put(worn.inputs[0], at)
    n.put(seen.inputs[0], worn.outputs[0])
    gold = n.math("SUBTRACT", 1.0, worn.outputs[1]) if written else worn.outputs[1]
    rough, metal = orm.outputs[1], orm.outputs[2]
    told, bare = NEGLECT["Soft" if soft else "Solid"], BARE["Soft" if soft else "Solid"]
    step = lambda value, low, over: n.step(value, low, low + over)  # noqa: E731
    smooth = lambda x: (lambda t: t * t * (3 - 2 * t))(min(max(x, 0.0), 1.0))  # noqa: E731
    rubbed, dirty, broken = (step(channel, state, gear_wear.OVER) for channel in seen.outputs[:3])
    if soft:
        new = n.vector("SCALE", n.mix(n.math("MULTIPLY", rubbed, 0.7), colour, bare[:3]), scale=n.math("SUBTRACT", 1.0, n.math("MULTIPLY", broken, 0.55)))
        dull, shine = n.math("ADD", rough, n.math("ADD", n.math("MULTIPLY", rubbed, bare[3]), n.math("MULTIPLY", broken, 0.12))), metal
    else:
        lost = n.math("MULTIPLY", n.math("MULTIPLY", gold, n.math("ADD", rubbed, broken, clamp=True)), told["Under"][3])
        base = n.mix(lost, colour, told["Under"][:3])
        rubbed = n.math("MULTIPLY", rubbed, n.math("SUBTRACT", 1.0, lost))
        polish = n.math("MULTIPLY", smooth((state - 0.5) / 0.5), told["Polished"][3])
        steel = n.math("MULTIPLY", n.math("MULTIPLY", polish, n.math("SUBTRACT", 1.0, gold)), step(metal, *gear_wear.STEEL))
        gilt = n.math("MULTIPLY", polish, gold)
        base = n.vector("SCALE", n.mix(steel, base, told["Polished"][:3]), scale=n.math("ADD", 1.0, n.math("MULTIPLY", gilt, gear_wear.GOLD_LIGHTER)))
        rough = n.blend(n.math("ADD", steel, n.math("MULTIPLY", gilt, 0.5)), rough, gear_wear.MIRROR)
        new = n.mix(broken, n.mix(n.math("MULTIPLY", rubbed, 0.6), base, bare[:3]), gear_wear.RUST)
        dull = n.blend(broken, n.blend(n.math("MULTIPLY", rubbed, 0.7), rough, 0.28), 0.92)
        shine = n.math("MULTIPLY", n.math("MULTIPLY", n.blend(steel, metal, 1.0), n.math("SUBTRACT", 1.0, broken)), n.math("SUBTRACT", 1.0, n.math("MULTIPLY", dirty, 0.8)))
    new, dull = n.mix(n.math("MULTIPLY", dirty, 0.75), new, gear_wear.DIRT), n.blend(n.math("MULTIPLY", dirty, 0.75), dull, 0.93)
    old = 1.0 - smooth(state / 0.6)
    if soft:
        new, dull = n.mix(0.4 * old, new, n.vector("SCALE", (1.0, 0.95, 0.88), scale=n.light_of(new))), n.math("ADD", dull, 0.1 * old)
    new = n.vector("MULTIPLY", new, tuple(1.0 + old * (told["Beaten"][k] - 1.0) for k in range(3)))
    dull = n.math("SUBTRACT", dull, smooth((state - 0.5) / 0.5) * 0.12, clamp=True)
    bent, relief = n.new("NormalMap", space="TANGENT", uv_map=places), n.picture(files["normal"], True, at)
    if written:
        way, up = n.new("SeparateColor"), n.new("CombineColor")
        n.put(way.inputs[0], relief)
        for k, value in enumerate((way.outputs[0], n.math("SUBTRACT", 1.0, way.outputs[1]), way.outputs[2])):
            n.put(up.inputs[k], value)
        relief = up.outputs[0]
    n.put(bent.inputs["Color"], relief)
    shade = n.vector("SCALE", new, scale=n.math("ADD", 0.45, n.math("MULTIPLY", orm.outputs[0], 0.55)))        # the engine's occlusion darkens what the sky gives
    for socket, value in (("Base Color", shade), ("Roughness", dull), ("Metallic", shine), ("Normal", bent.outputs[0])):
        n.put(skin.inputs[socket], value)
    return material


#: name: (turned round by, the height looked at, how far, how much higher the camera stands, wide, tall / wide)
VIEWS = {"front": (0, 92, 620, 40, 128, 1.55), "side": (90, 92, 620, 40, 128, 1.55), "back": (180, 92, 620, 40, 128, 1.55), "half": (38, 92, 620, 40, 128, 1.55),
         "chest": (14, 131, 420, 30, 62, 1.0), "arm": (62, 122, 420, 20, 52, 1.35), "armback": (140, 122, 420, 20, 52, 1.35), "head": (24, 163, 420, 25, 46, 1.0),
         "legs": (22, 42, 420, 30, 62, 1.45), "skirt": (18, 84, 420, 20, 60, 0.9), "shoulder": (74, 145, 420, 40, 40, 1.0),
         "nape": (180, 157, 420, 30, 46, 0.9), "napeside": (97, 157, 420, 10, 46, 0.9), "napefront": (28, 157, 420, 15, 46, 0.9)}


def place_of(body, faces) -> np.ndarray:
    """The name of the place of the skin each of `faces` belongs to, '' for the head's."""
    import player_skin_places as places_

    own = faces.max(axis=1) < body.of_body
    order = np.argsort(-body.weights, axis=1)[:, :8]
    out = np.full(len(faces), "", dtype=object)
    out[own] = np.array(places_.PLACES, dtype=object)[places_.places_of(body.corners, faces[own], order, np.take_along_axis(body.weights, order, 1), body.bones, body.at, places_.CUTS[body.sex])]
    return out.astype(str)


def look(words) -> None:
    import blender_kit as kit
    import bpy
    import gear_stage
    import player_armour_worn as worn
    import player_clothes_worn as pw
    import player_robes_bake as robes

    options = dict(w.split("=", 1) for w in words if "=" in w)
    work, sex = (w for w in words if "=" not in w)
    work, wide = pathlib.Path(work), int(options.get("wide", 760))
    which, grey = options.get("body", export.MIDDLE), "grey" in options
    some, body = figure(work, sex) if which == export.MIDDLE else export.figure(iron, work, sex)[which], iron.body(sex, which)
    atlas = None if grey else robes.whole(work / "game" / f"atlas_{sex}.npz")
    slots = options.get("slots", ",".join(export.SLOTS)).split(",")
    kit.fresh_scene()
    kit.use_graphics_card(int(options.get("samples", 96)))
    hidden = iron.HIDES if len(slots) == len(export.SLOTS) else ("Trunk",) if "Chest" in slots else ()
    shown = export.drawn_skin(body, hidden)
    skin = kit.new_mesh("skin", body.corners, shown)
    skin.data.materials.append(kit.plain("skin", (0.42, 0.27, 0.20), 0.55))
    covered = (("Chest", ("Chest", "UpperArms"), rs.surface("under the mail", LOOKS["hose"], 1.0)), ("Hands", ("Hands",), rs.surface("gloves", LOOKS["leather"], 1.0)))
    place = place_of(body, shown)
    for k, (slot, names, material) in enumerate(covered, 1):          # the skin a row COVERS is drawn in the row's cloth or leather
        skin.data.materials.append(material)
        if slot in slots:
            skin.data.polygons.foreach_set("material_index", np.where(np.isin(place, names), k, [polygon.material_index for polygon in skin.data.polygons]).astype(np.int32))
    weights, rest = iron.weights(sex, [piece for piece in some if piece.get("weights") is None]), {}
    bones, held = weights[0], iter(weights[1])
    made, things = {}, []
    greys = {"plate": (0.20, 0.5, 1.0), "rim": (0.28, 0.45, 1.0), "rivet": (0.35, 0.4, 1.0), "gilt": (0.45, 0.45, 1.0), "strap": (0.10, 0.7, 0.0), "cloth": (0.07, 0.9, 0.0), "hose": (0.05, 0.9, 0.0),
             "mail": (0.13, 0.7, 0.5), "shadow": (0.0, 1.0, 0.0)}
    for n, piece in enumerate(some):
        w = piece["weights"] if piece.get("weights") is not None else next(held)
        if piece["slot"] not in slots:
            continue
        corners, *_ = told(piece)
        points = np.asarray(piece["corners"], dtype=float)
        thing = kit.new_mesh(f"{n} {piece['name']}", points, corners)
        rest[thing.name] = points, w[:, :len(body.bones)] if len(bones) >= len(body.bones) else w
        if grey:
            key = piece["kind"]
            made[key] = made.get(key) or kit.plain(key, (greys[key][0],) * 3, greys[key][1], greys[key][2])
        else:
            key = (piece["slot"], piece["material"])
            thing.data.uv_layers.new(name="atlas").data.foreach_set("uv", atlas[str(n)].ravel())
        thing.data.materials.append(made.get(key))
        things.append((thing, key))
    aim = gear_stage.light()
    for state in [float(s) for s in options.get("conditions", "0.6").split(",")]:
        if not grey:
            for key in {key for _, key in things}:
                stem = f"bake_{sex}_{key[0]}_{export.MATERIALS[key[1]]}"
                made[key] = as_the_game({kind: work / "game" / f"{stem}_{kind}.png" for kind in ("colour", "normal", "orm", "wear")}, key[1] == "Gear_Soft", state)
            for thing, key in things:
                thing.data.materials[0] = made[key]
        for pose in options.get("poses", "rest").split(","):
            if pose != "rest" or "poses" in options:
                pw.POSES.update(worn.POSES)
                moved = (lambda p, w, f: pw.posed(p, w, f)) if pose != "rest" else (lambda p, w, f: p)
                frames = pw.frames_of(body, pose.replace("_", " ")) if pose != "rest" else None
                at = moved(body.corners, body.weights, frames)
                down = np.array((0, 0, at[:, 2].min()))
                skin.data.vertices.foreach_set("co", (at - down).astype(np.float32).ravel())
                skin.data.update()
                for thing, _ in things:
                    points, w = rest[thing.name]
                    thing.data.vertices.foreach_set("co", (moved(points, w, frames) - down).astype(np.float32).ravel())
                    thing.data.update()
            for view in options.get("views", "front,side,back,game").split(","):
                for camera in [thing for thing in bpy.data.objects if thing.type == "CAMERA"]:
                    bpy.data.objects.remove(camera)
                word = f"{'grey' if grey else f'c{state:g}'}_{sex}_{'' if pose == 'rest' else pose.replace(' ', '_') + '_'}{view}{options.get('word', '')}"
                if view.startswith("game"):                          # the game's camera at 8 m, and how large a person is on its screen
                    turn = math.radians(28.0)
                    far, steep = 800.0, math.radians(60.0)
                    back = np.array((-math.sin(turn) * math.cos(steep), -math.cos(turn) * math.cos(steep), math.sin(steep))) * far
                    kit.camera(back + (0, 0, 90), (0, 0, 90), 15.4)
                    aim(40.0 + 28.0)
                    size = (600, 600)
                else:
                    turned, high, far, more, across, tall = VIEWS[view]
                    angle = math.radians(turned)
                    place = np.array((math.sin(angle) * far, -math.cos(angle) * far, high + more))
                    shift = np.array((27.0, 0, 0)) if view.startswith("arm") else np.array((16.0, 0, 0)) if view == "shoulder" else np.zeros(3)
                    kit.camera(place + shift, shift + (0, 0, high), 2 * math.degrees(math.atan(0.5 * across / far)))
                    aim(40.0 - turned)
                    size = (wide, int(wide * tall))
                kit.picture(work / "looks" / f"{word}.png", size, look=gear_stage.LOOK)
                print(f"## made {word}", flush=True)


if __name__ == "__main__":
    said = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    {"places": places, "bake": bake, "gaps": gaps, "look": look}[said[0]](said[1:])
