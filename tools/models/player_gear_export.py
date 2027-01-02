"""A look of gear as files for the engine: seven meshes a sex with the sliders' four morph targets, and ONE set of pictures
for each slot and material.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py
    python tools/models/player_gear_export.py <Look> <work folder> <out folder>          the pictures and <Look>.json, outside Blender
    B --geometry --background --factory-startup --python tools/models/player_gear_export.py -- <Look> <work folder> <out folder>
                                                                                      the meshes, each read back and compared
    B --background --factory-startup --python tools/models/player_gear_export.py -- stage <Look> <work folder> <out folder> <Sex> <Slot> [views ...]
                                                                                      the written pictures on the written nets, on the stage of `gear_stage`

THE PICTURES FIRST, THEN THE MESHES: the pictures' run writes `<Look>.json` anew, and the meshes' run adds to it what it read back
of each mesh, without which the import takes none.
`<Look>` names a module `gear_look_<look>.py` (see `gear_look_iron.py` for what a look says of itself): this file knows no
look. `tools/generate_player_gear.py` brings the out folder into the engine, by `<Look>.json` alone.

WHAT IS WRITTEN
  `SKM_<Look>_<Slot>_<Sex>.fbx`                    Head, Shoulders, Chest, Hands, Belt, Pants, Boots; Man, Woman. Bound in the rest
                                                  pose of that sex's body, on its own bones; at most two material places,
                                                  `Gear_Solid` and `Gear_Soft`; morph targets Weight_Low, Weight_High, Muscle_Low,
                                                  Muscle_High = the piece on that end's body minus the piece on the middle one.
  `T_<Look>_<Slot>_<Sex>_<Solid|Soft>_<Kind>.png`  Color (alpha 255, or a cloth's cut-out), Normal (green down, as the engine reads it),
                                                  Masks (red shade, green roughness, blue metal)
  `T_<Look>_<Slot>_Cover_<Kind>.png`               one colour: what the slot draws covered skin in (`COVERS`)
  `<Look>.json`                                    every mesh with its places and pictures, every picture with its size

THE PICTURE SET OF A SLOT AND MATERIAL (the atlas). A look paints one picture a plate, and pictures that come again along a
rim (a cord, a bead, mail); the engine wants one set a material place. So every picture a slot uses gets ONE RECTANGLE,
as large as all the pieces that read it reach in it: a cord that goes eight times round a plate is laid out eight times.
A piece without a picture that is a net of rows (a leg plate, the skirt) gets a rectangle of its own measure in
centimetres, painted in its kind's colour with clouds (`PLAIN`); every other one (rims, rivets, buckles) reads one point of its
kind's colour. All rectangles of a set have the same points a centimetre, as many as fit, and none more than its picture has.
THE HEIGHT PICTURES BECOME NORMALS HERE, by the rectangle's real measure. NOTHING IS RENDERED: what the sheet's light did to a
picture is not in it.

BOTH SLIDERS: the pieces fit the five bodies one by one, and the game adds two ends up. Before the reliefs are carried `covering` lays
them over the skin at the corners as well (`player_both_sliders.py`): a cloth softly, a plate as one stiff piece, and what
stands on one of them with it. Only the skin that the game still draws under the set is asked (a look's `HIDES`). Where two layers
cross, the plate goes out, or the cloth that the look names in `PRESSED` goes in under it. A look made on an older skin than `body`
names that one too (`fitted_on`), and its pieces first come along to today's (`come_along`).

A RELIEF (`on`) is given for the middle body alone: each of its points is held to the nearest place of the plate it
stands on (which triangle, where in it, how high over it) and carried to the four ends with that plate.
"""

from __future__ import annotations

import importlib
import json
import pathlib
import struct
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_both_sliders as both  # noqa: E402
import player_skin_places as skin_places  # noqa: E402
import player_turned_faces  # noqa: E402

SEXES, MIDDLE = ("Man", "Woman"), "Middle"
ENDS = ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")
SLOTS = ("Head", "Shoulders", "Chest", "Hands", "Belt", "Pants", "Boots")
MATERIALS = {"Gear_Solid": "Solid", "Gear_Soft": "Soft"}
KINDS = ("Color", "Normal", "Masks")
SMOOTH = ("plate", "rim", "rivet", "gilt", "mail", "hose")       # as the sheets draw them; cloth and straps show their faces
CLOTHS, PLATES = ("cloth", "mail", "hose"), ("plate",)         # what is laid over the skin by itself; every other kind goes with the nearest of them
NETS = ("plate", "cloth")        # kinds whose pieces without a picture are nets of rows worth a rectangle of their own
#: No end of a piece is moved further than this for both sliders, a plate and a cloth: in an armpit mail has nowhere to go and would stand off elsewhere.
MOST_CM = {True: 1.2, False: 0.7}
WORTH = 0.7                      # a piece is pushed off the layer under it only where that leaves less than this share of what it lacked
PAD = 4                          # points round a rectangle that repeat its edge: a smaller level of the picture reads them
POINT = 8                        # the side of a kind's one colour, points
DENSEST = 24.0                   # points a centimetre at the most: the chest's large plates get about 19
SMALLEST, KEPT = 256, 0.75       # a set's square is halved down to this side while it keeps this share of its points
MOST = 20000                     # triangles of one mesh
MOST_BONES = 4
BLANK = {"Color": (40, 38, 36, 255), "Normal": (128, 128, 255), "Masks": (255, 200, 0)}


def look_of(name: str):
    return importlib.import_module(f"gear_look_{name.lower()}")


def png_size(path) -> tuple:
    """A picture's (width, height), read off its first bytes."""
    with open(path, "rb") as file:
        head = file.read(24)
    return struct.unpack(">II", head[16:24])


# ------------------------------------------------------------------------------------------------ pieces as triangles
def triangles(piece) -> tuple:
    """(triangles [t, 3] of corners, their places in the piece's picture [t, 3, 2] or None). A face that closes a ring reads
    its picture on past the ring's end (`round`), as the sheets lay it (`player_armour_sheet.give_uv`)."""
    corners, places = [], []
    uv, once, loops = piece.get("uv"), piece.get("round"), piece.get("loop_uv")
    for n, face in enumerate(piece["faces"]):
        face = list(face)
        if loops is not None:
            here = np.asarray(loops[n], dtype=float)[:len(face)]
        elif uv is not None:
            here = np.asarray(uv, dtype=float)[face].copy()
            if once is not None:
                turn = np.asarray(once, dtype=float)[face]
                if np.ptp(here[:, 0]) > 0.5 * turn.max():
                    here[:, 0] += turn * (here[:, 0] < here[:, 0].min() + 0.5 * turn.max())
            else:
                for axis in (0, 1):
                    if np.ptp(here[:, axis]) > 0.5:
                        here[:, axis] += here[:, axis] < here[:, axis].min() + 0.5
        for k in range(1, len(face) - 1):
            corners.append((face[0], face[k], face[k + 1]))
            if loops is not None or uv is not None:
                places.append(here[[0, k, k + 1]])
    return np.array(corners, dtype=int).reshape(-1, 3), (np.array(places) if places else None)


def net_of(piece):
    """A piece without a picture that is a net of rows (`player_armour.grid`), measured: its points' places in centimetres
    [n, 2] and how far it is once round where it closes on itself, or None for a piece that is no such net."""
    faces, count = piece["faces"], len(piece["corners"])
    first = next((sorted(face) for face in faces if len(face) == 4 and 0 in face), None)
    if first is None or first[1] != 1 or first[3] != first[2] + 1 or count % first[2]:
        return None
    rows, across = first[2], count // first[2]
    if across < 2 or rows < 2:
        return None
    for face in faces:                           # every four-sided face is a cell of that net; a larger one closes an end
        if len(face) == 4:
            i, j = np.divmod(np.array(sorted(face)), rows)
            if not (j[0] == j[2] and j[1] == j[3] == j[0] + 1 and (i[2] - i[0] in (1, across - 1))):
                return None
    net = np.asarray(piece["corners"], dtype=float).reshape(across, rows, 3)
    closes = any(len(face) == 4 and min(face) < rows and max(face) >= (across - 1) * rows for face in faces) and across > 2
    along = np.concatenate(([0.0], np.cumsum(np.linalg.norm(np.diff(net, axis=1), axis=2).mean(axis=0))))
    steps = np.linalg.norm(np.diff(np.concatenate((net, net[:1])) if closes else net, axis=0), axis=2).mean(axis=1)
    round_ = np.concatenate(([0.0], np.cumsum(steps)))
    uv = np.stack(np.broadcast_arrays(round_[:across, None], along[None, :]), -1).reshape(-1, 2)
    return uv, (float(round_[-1]) if closes else None)


def measure(points, corners, places, even: bool = False) -> tuple:
    """How many centimetres one step of a picture's first and of its second coordinate is on the pieces that read it. `even`: the picture was laid out with
    as many points a centimetre both ways, and its many small pieces, turned all ways, must not be asked for each way apart (the iron's mail and skirt came
    out at a quarter of their height)."""
    a, b = corners[:, [0, 1, 2]].ravel(), corners[:, [1, 2, 0]].ravel()
    long = ((points[a] - points[b]) ** 2).sum(axis=1)
    step = (places.reshape(-1, 2) - places[:, [1, 2, 0]].reshape(-1, 2)) ** 2
    found, *_ = np.linalg.lstsq(step, long, rcond=None)
    if even or (found <= 1e-9).any():            # a strip that never turns says nothing of its other direction
        both = float(np.sqrt(long.sum() / max(step.sum(), 1e-12)))
        return both, both
    return float(np.sqrt(found[0])), float(np.sqrt(found[1]))


def groups_of(look, work, sex: str, some: list) -> list:
    """What one picture set holds, for the pieces `some` of one slot and material on the middle body: a list of
    {key, picture or kind, members [(piece's number in `some`, triangles, places)], box (u, v, u, v), cm (wide, tall), most}."""
    found = {}
    for n, piece in enumerate(some):
        corners, places = triangles(piece)
        if places is not None:
            key, kind = ("picture", piece["picture"]), None
        elif piece["kind"] in NETS and (net := net_of(piece)) is not None:
            corners, places = triangles(dict(piece, uv=net[0], round=None if net[1] is None else np.full(len(net[0]), net[1])))
            key, kind = ("net", piece["kind"], piece["name"].replace("right", "left")), piece["kind"]
        else:
            key, kind = ("point", piece["kind"]), piece["kind"]
        group = found.setdefault(key, {"key": key, "kind": kind, "picture": piece["picture"] if key[0] == "picture" else None, "members": []})
        group["members"].append((n, corners, places))
    out = []
    for group in found.values():
        if group["key"][0] == "point":
            group.update(box=(0.0, 0.0, 1.0, 1.0), cm=(0.0, 0.0), most=(POINT, POINT))
        else:
            every = np.vstack([places.reshape(-1, 2) for _, _, places in group["members"]])
            box = (*every.min(axis=0), *every.max(axis=0))
            if group["picture"]:
                flat = [(some[n]["corners"], corners, places) for n, corners, places in group["members"] if some[n].get("on") is None]
                starts = np.cumsum([0] + [len(points) for points, _, _ in flat])
                per = measure(np.vstack([points for points, _, _ in flat]), np.vstack([corners + start for (_, corners, _), start in zip(flat, starts, strict=False)]),
                              np.vstack([places for _, _, places in flat]), getattr(look, "EVEN", False))
                wide, tall = png_size(look.picture(work, sex, group["picture"])["colour"])
                most = (max(POINT, round((box[2] - box[0]) * wide)), max(POINT, round((box[3] - box[1]) * tall)))
            else:
                per, most = (1.0, 1.0), (10 ** 6, 10 ** 6)
            group.update(box=tuple(float(x) for x in box), cm=((box[2] - box[0]) * per[0], (box[3] - box[1]) * per[1]), most=most)
        out.append(group)
    return out


def packed(groups: list, side: int):
    """Lays the groups' rectangles into a square of `side` points, all with the same points a centimetre, as many as fit:
    each group gets `rect` (left, top, wide, tall), without its `PAD`. Answers the points a centimetre."""
    def sizes(dense: float):
        return [(POINT, POINT) if group["key"][0] == "point" else
                (int(min(max(POINT, round(group["cm"][0] * dense)), group["most"][0], side - 2 * PAD)), int(min(max(POINT, round(group["cm"][1] * dense)), group["most"][1], side - 2 * PAD)))
                for group in groups]

    def laid(dense: float):
        want = sizes(dense)
        order = sorted(range(len(groups)), key=lambda n: (-want[n][1], -want[n][0], n))
        x = y = shelf = 0
        rects = {}
        for n in order:
            wide, tall = want[n][0] + 2 * PAD, want[n][1] + 2 * PAD
            if x + wide > side:
                x, y, shelf = 0, y + shelf, 0
            if y + tall > side:
                return None
            rects[n] = (x + PAD, y + PAD, want[n][0], want[n][1])
            x, shelf = x + wide, max(shelf, tall)
        return rects

    low, high = 0.05, DENSEST
    best = laid(low)
    if best is None:
        raise ValueError("the pictures of one slot do not fit their square at any size")
    if (most := laid(high)) is not None:
        best, low = most, high
    for _ in range(24):
        if high - low < 0.01:
            break
        middle = 0.5 * (low + high)
        found = laid(middle)
        if found is None:
            high = middle
        else:
            best, low = found, middle
    for n, group in enumerate(groups):
        group["rect"] = best[n]
    return low


def in_set(group, places, side: int):
    """Places in a group's picture -> places in the slot's picture set, 0 to 1 from below left."""
    (u0, v0, u1, v1), (x, y, wide, tall) = group["box"], group["rect"]
    if group["key"][0] == "point":
        return np.broadcast_to(np.array(((x + 0.5 * wide) / side, 1.0 - (y + 0.5 * tall) / side)), places.shape if places is not None else (0, 3, 2))
    across = x + (places[..., 0] - u0) / max(u1 - u0, 1e-12) * wide
    down = y + (1.0 - (places[..., 1] - v0) / max(v1 - v0, 1e-12)) * tall
    return np.stack((across / side, 1.0 - down / side), -1)


def sets_of(look, work, sex: str, middle: list) -> dict:
    """{(slot, material): (the middle body's pieces of it by their number in `middle`, its groups, its side, points a centimetre)}."""
    out = {}
    for slot in SLOTS:
        for material in MATERIALS:
            numbers = [n for n, piece in enumerate(middle) if piece["slot"] == slot and piece["material"] == material]
            if numbers:
                groups = groups_of(look, work, sex, [middle[n] for n in numbers])
                side = look.SIDES.get(slot, look.SIDE)
                dense, whole = packed(groups, side), sum(group["rect"][2] * group["rect"][3] for group in groups)
                while side > SMALLEST:           # a set that holds little is a smaller square, while it keeps most of its points
                    half = [dict(group) for group in groups]
                    less = packed(half, side // 2)
                    if sum(group["rect"][2] * group["rect"][3] for group in half) < KEPT * whole:
                        break
                    groups, side, dense = half, side // 2, less
                out[slot, material] = (numbers, groups, side, dense)
    return out


def layout(look, work, sex: str) -> dict:
    """`sets_of` the pieces AS THE LOOK MADE THEM: the one layout for the pictures and for every net that reads them. `figure` moves the pieces
    afterwards, and a piece that is longer then would get another rectangle than the one painted for it."""
    return sets_of(look, work, sex, look.pieces(work, sex, MIDDLE))


def nets_to_write(look, work, sex: str) -> dict:
    """{slot: its net (`joined`)} as `meshes` writes them: the pieces where the figure wears them, each face's place from the layout."""
    made, sets = figure(look, work, sex), layout(look, work, sex)
    return {slot: joined(look, work, sex, made, sets, slot) for slot in SLOTS if any((slot, material) in sets for material in MATERIALS)}


def names(look, slot: str, sex: str, material: str | None = None, kind: str | None = None) -> str:
    if material is None:
        return f"SKM_{look.NAME}_{slot}_{sex}"
    return f"T_{look.NAME}_{slot}_{sex}_{MATERIALS[material]}_{kind}" if kind else f"MI_{look.NAME}_{slot}_{sex}_{MATERIALS[material]}"


# ------------------------------------------------------------------------------------------------ the pictures (outside Blender)
def to_linear(shown):
    shown = np.asarray(shown, dtype=float) / 255.0
    return np.where(shown <= 0.04045, shown / 12.92, ((shown + 0.055) / 1.055) ** 2.4)


def to_shown(linear):
    linear = np.clip(np.asarray(linear, dtype=float), 0.0, 1.0)
    return np.rint(255.0 * np.where(linear <= 0.0031308, 12.92 * linear, 1.055 * linear ** (1.0 / 2.4) - 0.055)).astype(np.uint8)


def clouds(wide: int, tall: int, cm: float, seed: int):
    """Soft clouds [tall, wide] about 0.5 (most of them between 0.3 and 0.7), `cm` centimetres from one to the next."""
    made = np.random.default_rng(seed)
    out, weight, total = np.zeros((tall, wide)), 1.0, 0.0
    for octave in range(4):
        step = max(cm / 2 ** octave, 1.0)
        rows, columns = int(tall / step) + 3, int(wide / step) + 3
        coarse = made.random((rows, columns))
        y, x = np.arange(tall) / step, np.arange(wide) / step
        y0, x0 = y.astype(int), x.astype(int)
        fy, fx = (y - y0)[:, None], (x - x0)[None, :]
        fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
        a, b = coarse[y0][:, x0], coarse[y0][:, x0 + 1]
        c, d = coarse[y0 + 1][:, x0], coarse[y0 + 1][:, x0 + 1]
        out += weight * ((a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy)
        total += weight
        weight *= 0.5
    return 0.5 + (out / total - 0.5) * 0.8


def plain(look, kind: str, wide: int, tall: int, dense: float, seed: int, even: bool = False) -> dict:
    """A kind's own colour as the three pictures [tall, wide]; with clouds unless `even`."""
    colour, rough, metal, strength, grain = look.PLAIN[kind]
    share = np.full((tall, wide), 0.5) if even else clouds(wide, tall, dense / max(grain, 1e-3), seed)
    shade = (1.0 - strength) + 2.0 * strength * share
    color = np.dstack((to_shown(np.asarray(colour)[None, None, :] * shade[..., None]), np.full((tall, wide), 255, np.uint8)))
    masks = np.dstack((np.full((tall, wide), 255), np.clip(255 * (rough - 0.12 + 0.24 * share), 0, 255), np.full((tall, wide), 255 * metal))).astype(np.uint8)
    return {"Color": color, "Normal": np.broadcast_to(np.array(BLANK["Normal"], np.uint8), (tall, wide, 3)), "Masks": masks}


def cut_of(path, box, wide: int, tall: int, mode: str):
    """The part `box` (u, v, u, v) of a picture, with `PAD` more round it, as [tall + 2 PAD, wide + 2 PAD(, 4)]: a picture
    that is read past its edge comes again there, any other repeats its edge."""
    from PIL import Image

    seen = Image.open(path)
    seen = seen.convert("F") if mode == "F" else seen.convert("RGBA")
    held = np.asarray(seen)
    high, across = held.shape[:2]
    u0, v0, u1, v1 = box
    pad_u, pad_v = PAD * (u1 - u0) / wide, PAD * (v1 - v0) / tall
    columns = np.arange(int(np.floor((u0 - pad_u) * across)), int(np.ceil((u1 + pad_u) * across)))
    rows = np.arange(int(np.floor((1.0 - v1 - pad_v) * high)), int(np.ceil((1.0 - v0 + pad_v) * high)))
    again = u0 < -1e-3 or u1 > 1.0 + 1e-3 or v0 < -1e-3 or v1 > 1.0 + 1e-3
    columns, rows = (columns % across, rows % high) if again else (np.clip(columns, 0, across - 1), np.clip(rows, 0, high - 1))
    part = held[rows][:, columns]
    size = (wide + 2 * PAD, tall + 2 * PAD)
    if mode == "F":
        return np.asarray(Image.fromarray(part).resize(size, Image.LANCZOS if part.shape[1] >= size[0] else Image.BICUBIC))
    return np.asarray(Image.fromarray(part).resize(size, Image.LANCZOS))


def normals_of(height_cm, cm_wide: float, cm_tall: float):
    """A height [rows, columns] in centimetres, whose points are that far apart, as the engine's normal picture: red to the
    right, green DOWN the picture."""
    down, right = np.gradient(height_cm)
    n = np.dstack((-right / cm_wide, -down / cm_tall, np.ones_like(height_cm)))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return np.rint(127.5 + 127.5 * n).astype(np.uint8)


def painted(look, work, sex: str, group, dense: float, seed: int) -> dict:
    """A group's rectangle with its pad, as the three pictures."""
    x, y, wide, tall = group["rect"]
    if group["key"][0] == "point":
        return plain(look, group["kind"], wide + 2 * PAD, tall + 2 * PAD, dense, seed, even=True)
    if group["picture"] is None:
        return plain(look, group["kind"], wide + 2 * PAD, tall + 2 * PAD, dense, seed)
    told = look.picture(work, sex, group["picture"])
    color = cut_of(told["colour"], group["box"], wide, tall, "RGBA").copy()
    if "mean" in told:                           # dyed: the picture's own light and dark about another colour
        seen = to_linear(color[..., :3])
        own = seen[color[..., 3] > 127].mean(axis=0)
        color[..., :3] = to_shown(seen * (np.asarray(told["mean"]) / np.maximum(own, 1e-6))[None, None, :])
    if "normal" in told:
        normal = cut_of(told["normal"], group["box"], wide, tall, "RGBA")[..., :3].copy()
        normal[..., 1] = 255 - normal[..., 1]                    # the engine's green looks down
        masks = cut_of(told["orm"], group["box"], wide, tall, "RGBA")[..., :3]
    else:
        color[..., 3] = 255
        high = cut_of(told["height"], group["box"], wide, tall, "F") / 65535.0
        normal = normals_of((told["low"] + high * (told["high"] - told["low"])) / 10.0, group["cm"][0] / wide, group["cm"][1] / tall)
        surface = cut_of(told["surface"], group["box"], wide, tall, "RGBA")
        masks = np.dstack((np.full(surface.shape[:2], 255, np.uint8), surface[..., 1], surface[..., 0]))
    return {"Color": color, "Normal": normal, "Masks": masks}


def cover_of(material: str, times: int, colour, rough: float, side: int = 1024) -> dict:
    """A cover's three pictures from a photographed material, `times` by `times` over the body's own picture places: its light and grain about the cover's
    colour and roughness, and its relief."""
    import real_surfaces as rs
    from PIL import Image

    files, small = rs.files(material), side // times
    read = {kind: np.asarray(Image.open(files[kind]).convert("F" if kind == "height" else "RGB").resize((small, small), Image.BOX), float) for kind in ("colour", "rough", "height")}
    light = to_linear(read["colour"]) @ (0.2126, 0.7152, 0.0722)
    light = np.clip(light / light.mean(), 0.4, 1.9)[..., None]
    grain = read["rough"].mean(axis=2) / 255.0
    height = (read["height"] - read["height"].min()) / max(1e-6, float(np.ptp(read["height"])))
    dx, dy = (np.roll(height, -1, axis) - np.roll(height, 1, axis) for axis in (1, 0))
    way = np.stack((-2.0 * dx, 2.0 * dy, np.ones_like(dx)), -1)
    way /= np.linalg.norm(way, axis=2, keepdims=True)
    parts = {"Color": np.concatenate((to_shown(light * np.asarray(colour)), np.full((small, small, 1), 255)), axis=2),
             "Normal": np.rint(127.5 + 127.5 * way), "Masks": np.stack((np.full((small, small), 255.0), 255.0 * np.clip(rough + grain - grain.mean(), 0.3, 1.0), np.zeros((small, small))), -1)}
    return {kind: np.tile(np.asarray(part).astype(np.uint8), (times, times, 1)) for kind, part in parts.items()}


def pictures(look, work: pathlib.Path, to: pathlib.Path) -> dict:
    """Every slot's picture sets and the covers' colours as files; what `<Look>.json` says of them and of the meshes."""
    from PIL import Image

    to.mkdir(parents=True, exist_ok=True)
    told = {"look": look.NAME, "sexes": list(SEXES), "slots": list(SLOTS), "morphs": list(ENDS), "meshes": {}, "pictures": {}, "covers": {}}
    for sex in SEXES:
        sets = layout(look, work, sex)
        for slot in SLOTS:
            places = [material for material in MATERIALS if (slot, material) in sets]
            if places:
                told["meshes"][names(look, slot, sex)] = {"file": f"{names(look, slot, sex)}.fbx", "slot": slot, "sex": sex, "places": [
                    {"place": material, "look": names(look, slot, sex, material), "pictures": {kind: names(look, slot, sex, material, kind) for kind in KINDS}} for material in places]}
        for (slot, material), (_, groups, side, dense) in sets.items():
            sheets = {kind: np.zeros((side, side, len(BLANK[kind])), np.uint8) + np.array(BLANK[kind], np.uint8) for kind in KINDS}
            used = np.zeros((side, side), bool)
            for n, group in enumerate(groups):
                x, y, wide, tall = group["rect"]
                for kind, part in painted(look, work, sex, group, dense, n + 1).items():
                    sheets[kind][y - PAD:y + tall + PAD, x - PAD:x + wide + PAD] = part
                used[y - PAD:y + tall + PAD, x - PAD:x + wide + PAD] = True
            for kind, sheet in sheets.items():
                if kind != "Normal" and not used.all():      # what no piece reads is the set's mean: a smaller level of the picture mixes it in at the rectangles' edges
                    sheet[~used] = np.rint(sheet[used].mean(axis=0)).astype(np.uint8)
                    sheet[..., 3:] = np.maximum(sheet[..., 3:], np.where(used, 0, 255)[..., None].astype(np.uint8))
                Image.fromarray(sheet).save(to / f"{names(look, slot, sex, material, kind)}.png")
                told["pictures"][names(look, slot, sex, material, kind)] = {"side": side, "points a centimetre": round(dense, 2), "rectangles": len(groups)}
            print(f"## {names(look, slot, sex, material, 'Color')}: {side} points, {len(groups)} rectangles, {dense:.1f} points a centimetre; "
                  + ", ".join(f"{group['picture'] or '/'.join(group['key'][1:])} {group['rect'][2]}x{group['rect'][3]}" for group in groups if group["key"][0] != "point"), flush=True)
    for slot, (colour, rough) in look.COVERS.items():
        for kind, value in (("Color", (*to_shown(colour).tolist(), 255)), ("Normal", BLANK["Normal"]), ("Masks", (255, round(255 * rough), 0))):
            one = np.zeros((POINT, POINT, len(value)), np.uint8) + np.array(value, np.uint8)
            if slot in getattr(look, "COVER_OF", {}):
                one = cover_of(*look.COVER_OF[slot], colour, rough)[kind]
            Image.fromarray(one).save(to / f"T_{look.NAME}_{slot}_Cover_{kind}.png")
            told["pictures"][f"T_{look.NAME}_{slot}_Cover_{kind}"] = {"side": one.shape[0]}
        told["covers"][slot] = {"look": f"MI_{look.NAME}_{slot}_Cover", "pictures": {kind: f"T_{look.NAME}_{slot}_Cover_{kind}" for kind in KINDS}}
        if getattr(look, "DEEPER", 0.0):
            told["covers"][slot]["deeper"] = look.DEEPER
    (to / f"{look.NAME}.json").write_text(json.dumps(told, indent=1), encoding="utf-8")
    return told


# ------------------------------------------------------------------------------------------------ the meshes (inside Blender)
def corner_normals(points, corners):
    out = np.zeros_like(points)
    flat = np.cross(points[corners[:, 1]] - points[corners[:, 0]], points[corners[:, 2]] - points[corners[:, 0]])
    for k in range(3):
        np.add.at(out, corners[:, k], flat)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


def carried(relief, plate_corners, plate_middle, plate_end):
    """A relief's points on another body: each held to the nearest place of the plate it stands on."""
    from mathutils.bvhtree import BVHTree

    tree = BVHTree.FromPolygons(plate_middle.tolist(), plate_corners.tolist())
    ways, ways_end = corner_normals(plate_middle, plate_corners), corner_normals(plate_end, plate_corners)
    out = np.zeros_like(relief)
    for n, point in enumerate(relief):
        at, _, face, _ = tree.find_nearest(point.tolist())
        a, b, c = plate_corners[face]
        edges = np.stack((plate_middle[b] - plate_middle[a], plate_middle[c] - plate_middle[a]), 1)
        share, *_ = np.linalg.lstsq(edges, np.asarray(at) - plate_middle[a], rcond=None)
        w = np.array((1.0 - share.sum(), share[0], share[1]))
        way = w @ ways[[a, b, c]]
        way /= max(np.linalg.norm(way), 1e-12)
        off = point - np.asarray(at)
        over = float(off @ way)
        way_end = w @ ways_end[[a, b, c]]
        way_end /= max(np.linalg.norm(way_end), 1e-12)
        out[n] = w @ plate_end[[a, b, c]] + way_end * over + (off - way * over)
    return out


def hidden_under(look) -> tuple:
    """A look's `HIDES`, which names the places under the whole set or {slot: the places that piece hides}."""
    told = getattr(look, "HIDES", ())
    return tuple(place for some in told.values() for place in some) if isinstance(told, dict) else tuple(told)


def drawn_skin(body, hides) -> np.ndarray:
    """The triangles of a middle body (`player_clothes_body.Body`) that the game draws under a whole set: without the body's
    places in `hides`, and of the head only shoulder tops, neck and throat where `hides` names the Head."""
    own = body.faces.max(axis=1) < body.of_body
    order = np.argsort(-body.weights, axis=1)[:, :8]
    place = skin_places.places_of(body.corners, body.faces[own], order, np.take_along_axis(body.weights, order, 1), body.bones, body.at, skin_places.CUTS[body.sex])
    shown = np.ones(len(body.faces), bool)
    shown[own] = ~np.isin(place, [skin_places.PLACES.index(name) for name in hides if name != "Head"])
    if "Head" in hides:
        shown[~own] = skin_places.head_neck(body.corners, body.faces[~own], np.ones((~own).sum(), bool), float(body.at["neck_01"][2]))
    return body.faces[shown]


def come_along(look, sex: str, made: dict) -> None:
    """Brings the pieces from the skin they were made on (`look.fitted_on`) onto today's (`look.body`), rims, rivets and reliefs with their plates
    in one smooth field. What hangs on the head stays: the head did not move."""
    old, new = ({which: of(sex, which) for which in made} for of in (look.fitted_on, look.body))
    skins, faces = [{which: body.corners for which, body in bodies.items()} for bodies in (old, new)], new[MIDDLE].faces
    if all(np.array_equal(skins[0][which], skins[1][which]) for which in made):
        return
    for n, piece in enumerate(made[MIDDLE]):
        if piece["bone"] == "head":
            continue
        own = [which for which in made if made[which][n]["corners"] is not None]            # a relief has its middle alone; its plate carries it to the ends
        for which, corners in both.following({which: np.asarray(made[which][n]["corners"], dtype=float) for which in own}, *skins, faces).items():
            made[which][n]["corners"] = corners


def covering(look, sex: str, made: dict) -> None:
    """Lays the pieces of `made` over the drawn skin, and its layers over each other, wherever both sliders stand: their four ends change, the middle does not."""
    bodies = {which: look.body(sex, which) for which in made}
    skin, faces = {which: body.corners for which, body in bodies.items()}, drawn_skin(bodies[MIDDLE], hidden_under(look))
    given = [{which: np.asarray(made[which][n]["corners"], dtype=float) for which in made} if piece.get("on") is None else None for n, piece in enumerate(made[MIDDLE])]
    as_given = getattr(look, "AS_GIVEN", ())                  # slots the look has fitted itself, to more than this skin shows (a helm over every face): not moved here
    kept = {n for n, piece in enumerate(made[MIDDLE]) if piece["slot"] in as_given}
    if getattr(look, "TOGETHER", None):                       # every layer of every piece moves as one from body to body (cm; `player_both_sliders.together`)
        free = [n for n, one in enumerate(given) if one is not None and n not in kept]
        begins = np.cumsum([0] + [len(given[n][MIDDLE]) for n in free])
        as_one = both.together({which: np.vstack([given[n][which] for n in free]) for which in made}, look.TOGETHER)
        for k, n in enumerate(free):
            given[n] = {which: points[begins[k]:begins[k + 1]] for which, points in as_one.items()}
    leads = [n for n, piece in enumerate(made[MIDDLE]) if given[n] is not None and n not in kept and piece["kind"] in (*CLOTHS, *PLATES)]
    nets, kinds = {n: triangles(made[MIDDLE][n])[0] for n in leads}, {n: made[MIDDLE][n]["kind"] for n in leads}
    still = [n for n, piece in enumerate(made[MIDDLE]) if piece["name"].startswith(tuple(getattr(look, "UNDER", ())))]               # asked for nothing and moved by nothing
    leads = [n for n in leads if n not in still]
    new, lines = {n: given[n] for n in leads}, []

    def push(outer: list, under: dict, under_faces, what: str) -> None:
        # ONLY A PIECE THAT WHAT LIES UNDER IT IS SEEN THROUGH IS PUSHED: a plate over mail that covers stays where its look has it.
        for n in [outer[k] for k in both.seen_through([(new[n], nets[n]) for n in outer], under, under_faces)]:
            plates = [np.arange(len(new[n][MIDDLE]))] if kinds[n] in PLATES else None
            told = both.ends_that_cover(new[n], nets[n], under, under_faces, plates=plates, apart=False, most_cm=getattr(look, "MOST_CM", MOST_CM)[plates is not None])
            if under is not skin and min(told.lacks) > WORTH * told.lacks[0]:
                print(f"##   {made[MIDDLE][n]['name']} stays as it is over {what}, it would only stand off: {told.lines[0]}", flush=True)
                continue
            new[n] = told.shapes
            lines.append((max(float(far.max()) for far in told.moved.values()), made[MIDDLE][n]["name"], what, told.lines[0]))

    def together(some: list) -> tuple:
        """The five shapes and the faces of several pieces as one net."""
        start = np.cumsum([0] + [len(new[n][MIDDLE]) for n in some])
        return {which: np.vstack([new[n][which] for n in some]) for which in made}, np.vstack([nets[n] + first for n, first in zip(some, start, strict=False)])

    gently = isinstance(getattr(look, "HIDES", None), dict)
    if not gently:
        push(leads, skin, faces, "skin")
    # THEN LAYER OVER LAYER, for the same sum of two ends lays mail before a breastplate. WHAT GIVES WAY (`look.PRESSED`: a cloth's name and how the
    # names begin of what lies over it) is pressed under what covers it, for the skin under it is never drawn; every other cloth has the plates pushed off it.
    names, gives = [piece["name"] for piece in made[MIDDLE]], getattr(look, "PRESSED", {})
    plates = [n for n in leads if kinds[n] in PLATES and not names[n].startswith(tuple(getattr(look, "STAYS", ())))]
    for below, above in [([n for n in leads if kinds[n] in CLOTHS and not (names[n] in gives and names[k].startswith(gives[names[n]]))], [k]) for k in plates]:
        if below:
            push(above, *together(below), "cloth and mail")
    for name, over in gives.items():
        for n in [n for n in leads if names[n] == name]:
            told = both.ends_that_lie_under(new[n], nets[n], *together([k for k in leads if k != n and names[k].startswith(over)]))
            new[n] = told.shapes
            print(f"##   {name} under what covers it: {told.lines[0]}", flush=True)
    for n, piece in enumerate(made[MIDDLE]):
        if given[n] is not None and n not in new and n not in still:        # a rim, a rivet, a buckle, a strap: with the piece it stands on
            far = [min(np.linalg.norm(given[k][MIDDLE] - point, axis=1).min() for point in given[n][MIDDLE][::5]) for k in leads if made[MIDDLE][k]["slot"] == piece["slot"]]
            lead = [k for k in leads if made[MIDDLE][k]["slot"] == piece["slot"]][int(np.argmin(far))] if far else None
            new[n] = given[n] if lead is None else both.riding(given[n], given[lead], new[lead])
    # A LOOK THAT SAYS OF EACH PIECE WHAT IT HIDES IS MOVED ONLY WHERE SKIN IS SEEN, and no further than that takes: every slot alone, for it is
    # worn with other looks' pieces too, then the whole set. (`ends_that_cover` lifts a glove off the whole thumb for the one fold where there is no room.)
    if gently:
        of = bodies[MIDDLE].of_body
        shut = {}                                           # {slot: the points of skin that lie under such a cloth of it}: with it on, what lies over it is not asked about them
        for n in still:
            far = np.array([np.linalg.norm(given[n][MIDDLE] - point, axis=1).min() for point in skin[MIDDLE]])
            shut[made[MIDDLE][n]["slot"]] = far < 0.15
        nets |= {n: triangles(made[MIDDLE][n])[0] for n in new if n not in nets}
        for slots in ([slot] for slot in SLOTS) if len({piece["slot"] for piece in made[MIDDLE]}) == 1 else (*([slot] for slot in SLOTS), list(SLOTS)):
            some = [n for n in new if made[MIDDLE][n]["slot"] in slots]
            gone = [place for slot in slots for place in look.HIDES.get(slot, ())]          # what is covered is asked too: its plain colour shows as well
            if not set(some) - kept:
                continue
            asked = drawn_skin(bodies[MIDDLE], gone)
            for slot in set(slots) & set(shut):
                asked = asked[~shut[slot][asked].all(1)]
            told = both.last_points_out(*together(some), skin, asked, np.arange(len(skin[MIDDLE])) >= of, out=0.03)
            if max(far.max() for far in told.moved.values()) > 0:
                print(f"##   {'+'.join(slots) if len(slots) < len(SLOTS) else 'the whole set'}, last points: {told.lines[0]}", flush=True)
            if len(slots) == len(SLOTS) and hasattr(look, "faces"):          # and the faces that have other ears, another chin or other ends
                shapes = told.shapes
                for face in look.faces(sex):
                    again = both.last_points_out(shapes, together(some)[1], face, asked[(asked >= of).all(1)], np.arange(len(skin[MIDDLE])) >= of, out=0.03, deepest=0.7)
                    shapes = again.shapes
                    print(f"##   a face more, last points: {again.lines[0]}", flush=True)
                told.shapes = shapes
            start = np.cumsum([0] + [len(new[n][MIDDLE]) for n in some])
            for k, n in enumerate(some):
                if n in kept:
                    continue
                moved = {which: p[start[k]:start[k + 1]] for which, p in told.shapes.items()}
                if made[MIDDLE][n]["kind"] in PLATES:           # a plate goes as one piece: by what it was moved most
                    moved = {which: new[n][which] + (step := p - new[n][which])[np.linalg.norm(step, axis=1).argmax()] for which, p in moved.items()}
                new[n] = moved
    # WHAT STANDS ON A PLATE AND IS STIFF (a thorn) goes as far as that plate went, whatever the steps above did to it (`look.GOES_WITH`).
    for n in new:
        under = next((lead for begins, lead in getattr(look, "GOES_WITH", {}).items() if names[n].startswith(begins)), None)
        if under is not None:
            k = names.index(f"{under}_{names[n].split('_')[-1]}")
            new[n] = {which: given[n][which] + (new[k][which] - given[k][which]).mean(0) for which in made}
    if hasattr(look, "at_last"):          # a look's own last word, once the skin is covered: {number: its five shapes}, changed in place
        look.at_last(made[MIDDLE], new, {n: nets[n] if n in nets else triangles(made[MIDDLE][n])[0] for n in new})
    for which in ENDS:
        for n, shapes in new.items():
            made[which][n]["corners"] = shapes[which]
    print(f"## {sex}: {len({name for _, name, _, _ in lines})} of {len(leads)} pieces moved for both sliders", flush=True)
    for _, name, what, line in sorted(lines, reverse=True)[:12]:
        print(f"##   {name} over {what}: {line}", flush=True)


def figure(look, work, sex: str) -> dict:
    """{body: its pieces}, laid over the skin wherever both sliders stand, the reliefs carried to the four ends; the same names with the same points on all five."""
    made = {which: look.pieces(work, sex, which) for which in (MIDDLE, *ENDS)}
    for which in ENDS:
        if [piece["name"] for piece in made[which]] != [piece["name"] for piece in made[MIDDLE]]:
            raise ValueError(f"{sex} {which} has other pieces than the middle body")
        for first, piece in zip(made[MIDDLE], made[which], strict=True):
            if piece.get("on") is None and len(piece["corners"]) != len(first["corners"]):
                raise ValueError(f"{sex} {which}: {piece['name']} has other points than on the middle body")
    if hasattr(look, "fitted_on"):
        come_along(look, sex, made)
    covering(look, sex, made)
    for which in ENDS:
        for n, piece in enumerate(made[which]):
            first = made[MIDDLE][n]
            if piece.get("on") is not None:
                plate = triangles(made[MIDDLE][piece["on"]])[0]
                piece["corners"] = carried(first["corners"], plate, made[MIDDLE][piece["on"]]["corners"], made[which][piece["on"]]["corners"])
            if len(piece["corners"]) != len(first["corners"]):
                raise ValueError(f"{sex} {which}: {piece['name']} has other points than on the middle body")
    return made


def joined(look, work, sex: str, made: dict, sets: dict, slot: str) -> dict:
    """One slot's pieces as one net: its points on each body, triangles with their places in the slot's picture sets, which
    material and whether smooth, and every point's weights."""
    middle = made[MIDDLE]
    out = {"points": {which: [] for which in made}, "corners": [], "uv": [], "material": [], "smooth": [], "weights": [], "places": []}
    count, bones = 0, None
    for material in MATERIALS:
        if (slot, material) not in sets:
            continue
        numbers, groups, side, _ = sets[slot, material]
        out["places"].append(material)
        own = [middle[n] for n in numbers]
        bones, held = look.weights(sex, [piece for piece in own if piece.get("weights") is None])
        held = iter(held)
        start = {}
        for k, n in enumerate(numbers):
            piece = middle[n]
            start[k] = count
            for which in made:
                out["points"][which].append(np.asarray(made[which][n]["corners"], dtype=float))
            w = piece["weights"] if piece.get("weights") is not None else next(held)
            wide = np.zeros((len(w), len(bones)))
            wide[:, :w.shape[1]] = w
            out["weights"].append(wide)
            count += len(piece["corners"])
        for group in groups:
            for k, corners, places in group["members"]:
                out["corners"].append(corners + start[k])
                out["uv"].append(in_set(group, places if places is not None else np.zeros((len(corners), 3, 2)), side))
                out["material"].append(np.full(len(corners), len(out["places"]) - 1))
                out["smooth"].append(np.full(len(corners), own[k]["kind"] in SMOOTH))
    out["points"] = {which: np.vstack(points) for which, points in out["points"].items()}
    out.update({key: np.concatenate(out[key]) for key in ("corners", "uv", "material", "smooth")}, weights=np.vstack(out["weights"]), bones=bones)
    if getattr(look, "OWN_CORNERS", False):                  # what no other diagonal helps, a rim's strip mostly, gets corners of its own, and with them its own direction
        for _ in range(4):
            bad = np.unique(np.concatenate([player_turned_faces.turned(points, out["corners"], 0.4) for points in out["points"].values()]))
            bad = bad[np.array([np.isin(out["corners"][t], np.delete(out["corners"], t, 0)).any() for t in bad], bool)]
            if not len(bad):
                break
            own, count = out["corners"][bad].ravel(), len(out["weights"])
            out["corners"][bad] = np.arange(count, count + len(own)).reshape(-1, 3)
            out["points"], out["weights"] = {which: np.vstack([points, points[own]]) for which, points in out["points"].items()}, np.vstack([out["weights"], out["weights"][own]])
    drop = np.argsort(-out["weights"], axis=1)[:, MOST_BONES:]
    np.put_along_axis(out["weights"], drop, 0.0, axis=1)
    out["weights"] /= np.maximum(out["weights"].sum(axis=1, keepdims=True), 1e-9)
    return out


def tables_of(path) -> dict:
    """The bones of a body's file: {name: (its place and directions in centimetres, its parent's name)}."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
    frame = next(t for t in bpy.data.objects if t.type == "ARMATURE")
    world, tables = np.array(frame.matrix_world), {}
    for bone in frame.data.bones:
        table = world @ np.array(bone.matrix_local)
        table[:3, 3] /= np.linalg.norm(world[:3, 0])
        table[:3, :3] /= np.linalg.norm(table[:3, :3], axis=0)
        tables[bone.name] = table, bone.parent.name if bone.parent else None
    return tables


def thing_of(name: str, net: dict):
    """The net as a mesh in the scene: places in the pictures, a material place for each of `places`, smooth where it says so."""
    import bpy

    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(net["points"][MIDDLE].tolist(), [], net["corners"].tolist())
    mesh.polygons.foreach_set("use_smooth", net["smooth"].tolist())
    mesh.polygons.foreach_set("material_index", net["material"].tolist())
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", net["uv"].astype(np.float32).ravel())
    for place in net["places"]:
        mesh.materials.append(bpy.data.materials.new(place))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def never_still(end, middle):
    """An end's points as they are written. One that moves nothing gets its first point 0.008 cm to the side."""
    if np.abs(end - middle).max() > 0.0005:
        return end
    # THE ENGINE THROWS A MORPH TARGET AWAY THAT MOVES NO POINT BY MORE THAN 0.004 cm; `read_back` allows 0.01
    end = np.array(middle, float)
    end[0, 0] += 0.008
    return end


def meshes(look, work: pathlib.Path, to: pathlib.Path) -> None:
    import bpy
    from mathutils import Matrix

    to.mkdir(parents=True, exist_ok=True)
    total = {}
    for sex in SEXES:
        nets, tables = nets_to_write(look, work, sex), tables_of(look.skeleton(sex))
        for slot, net in nets.items():
            bpy.ops.wm.read_factory_settings(use_empty=True)
            # THIS NAME ONLY: the engine leaves out a node called Armature and makes one more bone out of any other
            holder = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
            bpy.context.scene.collection.objects.link(holder)
            bpy.context.view_layer.objects.active = holder
            bpy.ops.object.mode_set(mode="EDIT")
            for bone, (table, _) in tables.items():
                one = holder.data.edit_bones.new(bone)
                one.head, one.tail = (0, 0, 0), (0, 4, 0)
                one.matrix = Matrix(table.tolist())
            for bone, (_, parent) in tables.items():
                if parent:
                    holder.data.edit_bones[bone].parent = holder.data.edit_bones[parent]
            bpy.ops.object.mode_set(mode="OBJECT")
            file = names(look, slot, sex)
            thing = thing_of(file, net)
            for k, bone in enumerate(net["bones"]):
                points = np.flatnonzero(net["weights"][:, k] > 0.001)
                if len(points):
                    if bone not in tables:
                        raise ValueError(f"{file}: the body's skeleton has no bone {bone}")
                    group = thing.vertex_groups.new(name=bone)
                    for i in points.tolist():
                        group.add((i,), float(net["weights"][i, k]), "REPLACE")
            thing.shape_key_add(name="Basis", from_mix=False)
            for which in ENDS:
                thing.shape_key_add(name=which, from_mix=False).data.foreach_set("co", never_still(net["points"][which], net["points"][MIDDLE]).astype(np.float32).ravel())
            thing.parent = holder
            thing.modifiers.new("Armature", "ARMATURE").object = holder
            for one in bpy.context.scene.objects:
                one.select_set(True)
            bpy.ops.export_scene.fbx(filepath=str(to / f"{file}.fbx"), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                                     mesh_smooth_type="FACE", use_tspace=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                                     axis_forward="-Z", axis_up="Y", use_mesh_modifiers=False, colors_type="NONE")
            total[file] = read_back(to / f"{file}.fbx", net, tables)
    print(f"## {look.NAME}: {len(total)} meshes; triangles a sex: " + ", ".join(f"{sex} {sum(found['triangles'] for file, found in total.items() if file.endswith(sex))}" for sex in SEXES), flush=True)
    path = to / f"{look.NAME}.json"
    if path.exists():                             # the pictures' run wrote it: the meshes are told there with their triangles
        told = json.loads(path.read_text(encoding="utf-8"))
        if set(told["meshes"]) != set(total):
            raise ValueError(f"{path.name} names other meshes than were written: {sorted(set(told['meshes']) ^ set(total))}")
        for file, found in total.items():
            told["meshes"][file].update(found)
        path.write_text(json.dumps(told, indent=1), encoding="utf-8")


def read_back(path, net: dict, tables: dict) -> dict:
    """The file as it was written, read again: bones, points, morph targets, places, and one to four bones a point. Answers
    what `<Look>.json` says of the mesh; the import refuses a mesh of which it does not say it."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), automatic_bone_orientation=False, ignore_leaf_bones=False, use_anim=False)
    thing, frame = (next(t for t in bpy.data.objects if t.type == kind) for kind in ("MESH", "ARMATURE"))
    world = np.array(thing.matrix_world)
    size, off = np.linalg.norm(world[:3, 0]), {}
    for key in thing.data.shape_keys.key_blocks:
        p = np.array([v.co for v in key.data]) @ world[:3, :3].T + world[:3, 3]
        off[key.name] = float(np.abs(p / size - net["points"][MIDDLE if key.name == "Basis" else key.name]).max())
    where = np.array(frame.matrix_world)
    joints = max(float(np.abs((where @ np.array(b.matrix_local))[:3, 3] / np.linalg.norm(where[:3, 0]) - tables[b.name][0][:3, 3]).max()) for b in frame.data.bones)
    most, least = max(len(v.groups) for v in thing.data.vertices), min(len(v.groups) for v in thing.data.vertices)
    count = len(thing.data.polygons)
    places = [material.name.split(".")[0] for material in thing.data.materials]
    moved = {which: round(float(np.abs(net["points"][which] - net["points"][MIDDLE]).max()), 2) for which in ENDS}
    print(f"## {path.name}: {count} triangles, {len(thing.data.vertices)} points, places {places}, {len(frame.data.bones)} bones (off by {joints:.4f} cm), "
          f"{least} to {most} bones a point, morph targets off by {max(off.values()):.4f} cm and moving up to {moved} cm", flush=True)
    if (set(off) != {"Basis", *ENDS} or max(off.values()) > 0.01 or joints > 0.01 or most > MOST_BONES or least < 1 or count > MOST or count != len(net["corners"])
            or len(frame.data.bones) != len(tables) or places != net["places"]):
        raise ValueError(f"{path.name} is not what was to be written")
    return {"triangles": count, "points": len(thing.data.vertices), "bones a point": [least, most], "morphs": [name for name in off if name != "Basis"]}


# ------------------------------------------------------------------------------------------------ a look at what was written
def stage(look, work: pathlib.Path, to: pathlib.Path, sex: str, slots: list, views: list) -> None:
    """The written pictures on the nets as they are written, on the stage every look is judged on, with the body of the
    middle figure in plain grey under them: `<out>/stage_<Sex>_<view>.png`. The views are `player_set_sheet.views`' names, and `legs`."""
    import blender_kit as kit
    import bpy
    import gear_stage
    import player_set_bodies
    import player_set_sheet

    kit.fresh_scene()
    kit.use_graphics_card(samples=64)
    made, sets = {MIDDLE: look.pieces(work, sex, MIDDLE)}, layout(look, work, sex)
    m = player_set_bodies.read_places(work / f"{sex}_{MIDDLE}")
    corners, faces, _ = player_set_bodies.skin_of_build(m)
    kit.new_mesh("skin", corners, faces).data.materials.append(kit.plain("skin", (0.2, 0.17, 0.15), 0.7))
    for slot in slots:
        net = joined(look, work, sex, made, sets, slot)
        thing = thing_of(f"{slot}", net)
        for n, place in enumerate(net["places"]):
            material = thing.data.materials[n]
            material.use_nodes, material.use_backface_culling = True, False
            nodes, links = material.node_tree.nodes, material.node_tree.links
            skin = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
            read = {}
            for kind in KINDS:
                node = nodes.new("ShaderNodeTexImage")
                node.image = bpy.data.images.load(str(to / f"{names(look, slot, sex, place, kind)}.png"))
                node.image.colorspace_settings.name = "sRGB" if kind == "Color" else "Non-Color"
                read[kind] = node
            links.new(read["Color"].outputs["Color"], skin.inputs["Base Color"])
            parts, turn, up = nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeCombineColor")
            links.new(read["Masks"].outputs["Color"], parts.inputs["Color"])
            links.new(parts.outputs["Green"], skin.inputs["Roughness"])
            links.new(parts.outputs["Blue"], skin.inputs["Metallic"])
            flip = nodes.new("ShaderNodeMath")                     # the engine's green looks down, Blender's up
            flip.operation, flip.inputs[0].default_value = "SUBTRACT", 1.0
            links.new(read["Normal"].outputs["Color"], turn.inputs["Color"])
            links.new(turn.outputs["Green"], flip.inputs[1])
            for name, socket in (("Red", turn.outputs["Red"]), ("Green", flip.outputs[0]), ("Blue", turn.outputs["Blue"])):
                links.new(socket, up.inputs[name])
            bent = nodes.new("ShaderNodeNormalMap")
            links.new(up.outputs["Color"], bent.inputs["Color"])
            links.new(bent.outputs["Normal"], skin.inputs["Normal"])
    aim = gear_stage.light()
    known = {**player_set_sheet.views(m), "legs": ((-45.0, -185.0, 72.0), (0.0, 0.0, 48.0), 32.0, (1500, 1500), 45.0)}       # hips to soles, near
    for name in views:
        if name.startswith("game"):
            player_set_sheet.game_view(aim, 800.0, player_set_sheet.TURNS.get(name.split("_")[-1], 0.0))
            kit.picture(to / f"stage_{sex}_{name}.png", (1920, 1080), part=(0.40, 0.28, 0.60, 0.82))
            continue
        place, at, wide, size, sun = known[name]
        aim(sun)
        kit.camera(place, at, wide)
        kit.picture(to / f"stage_{sex}_{name}.png", (round(size[0] * 0.6), round(size[1] * 0.6)))
        print("LOOK", to / f"stage_{sex}_{name}.png", flush=True)


if __name__ == "__main__":
    if "--" in sys.argv:
        words = sys.argv[sys.argv.index("--") + 1:]
        if words[0] == "stage":
            stage(look_of(words[1]), pathlib.Path(words[2]), pathlib.Path(words[3]), words[4], [word for word in words[5:] if word in SLOTS],
                  [word for word in words[5:] if word not in SLOTS] or ["front", "bust"])
        else:
            meshes(look_of(words[0]), pathlib.Path(words[1]), pathlib.Path(words[2]))
    else:
        pictures(look_of(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
