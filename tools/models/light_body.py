"""One light body with one set of pictures, or several, made from fine parts: for creatures that are built whole and not from a kit of pieces.

A part is a fine shape with its painted layers and its material, and either a number of triangles to be made lighter to, or a light shape
of its own. `make` unfolds all light parts into one picture, photographs the fine ones onto them and writes `<name>_colour.png`,
`<name>_normal.png` (Unreal's way round), `<name>_rough_shade_glow.png` and `<name>.npz` with the corners, faces, places in the picture
and the share of every bone.

A PART NAMES ITS SHEET. Parts with the same `sheet` share one set of pictures, `<name>_<sheet>_colour.png` and so on; the faces of each
sheet are unfolded by themselves and fill their own picture. A body of 7 m whose mouth the player looks into for a whole fight gets the
mouth's inside, its teeth and its eyes in a set of their own. With no sheet named there is one set, called as before.
"""

from __future__ import annotations

import time
from dataclasses import dataclass, field

import blender_kit as kit
import numpy as np
from field import tube_mesh
from hard_parts import SOFT, on_its_own_limb, one_skin, rooted, without_unused

bpy = kit.bpy


@dataclass
class Part:
    name: str
    corners: np.ndarray
    faces: list
    layers: dict
    material: object
    shares: object                       # called with the light corners, answers one row of bone shares for each
    most: int = 0                        # triangles, when it is to be made lighter
    light: tuple | None = None           # or its own light corners and triangles
    reach: float = 2.0                   # how far the light shape may lie from the fine one, in centimetres
    larger: float = 1.0                  # how much more room it gets in the picture than its size gives it
    shaded_by: tuple = field(default_factory=tuple)
    rough: float | None = None           # one roughness for the whole part, in place of the photographed one
    things: list | None = None           # fine objects that already stand in the scene, in place of `corners`
    wound: bool = False                  # the light faces already look outward: for a skin with holes, whose loose pieces have no inside
    alone: bool = False                  # it keeps its own shares and does not move with the skin it comes out of
    beside: list = field(default_factory=list)      # more objects of the scene that only throw shade on it
    sheet: str = ""                      # which set of pictures it lies in; parts with the same name here share one


def joined(pieces):
    """Several (corners, faces) as one."""
    corners, faces, first = [], [], 0
    for c, f in pieces:
        corners.append(np.asarray(c, float))
        faces += [tuple(int(k) + first for k in face) for face in f]
        first += len(c)
    return np.vstack(corners), faces


def outward(corners, faces):
    """The same shape with every separate piece's faces turned outward. `tube_mesh` winds them inward: unseen in Blender, which draws both
    sides, but such a piece is photographed from its inside, without light, and the game would draw only its far wall."""
    corners = np.asarray(corners, float)
    first = np.array([f[0] for f in faces])
    piece = np.arange(len(corners))
    ends = np.array([(f[0], k) for f in faces for k in f[1:]])
    while True:
        before = piece.copy()
        low = np.minimum(piece[ends[:, 0]], piece[ends[:, 1]])
        np.minimum.at(piece, ends[:, 0], low)
        np.minimum.at(piece, ends[:, 1], low)
        piece = piece[piece]
        if (before == piece).all():
            break
    count = np.bincount(piece, minlength=len(corners))
    middle = np.stack([np.bincount(piece, corners[:, k], len(corners)) for k in range(3)], 1) / np.maximum(count, 1)[:, None]
    away = corners - middle[piece]
    full = np.zeros(len(corners))
    cut = np.array([(n, f[0], f[k], f[k + 1]) for n, f in enumerate(faces) for k in range(1, len(f) - 1)])
    np.add.at(full, piece[first[cut[:, 0]]], np.einsum("ij,ij->i", away[cut[:, 1]], np.cross(away[cut[:, 2]], away[cut[:, 3]])))
    wrong = full[piece[first]] < 0
    return corners, [tuple(f[::-1]) if w else tuple(f) for f, w in zip(faces, wrong, strict=True)]


def turn_outward(mesh, most=200_000):
    """The same for a mesh that already stands in the scene; answers whether anything was turned. A skin of more than `most` faces comes from
    `quads_of`, which winds its faces outward."""
    if mesh.get("outward") or len(mesh.polygons) > most:
        return False
    corners = np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", corners)
    before = [tuple(p.vertices) for p in mesh.polygons]
    after = outward(corners.reshape(-1, 3), before)[1]
    wrong = [k for k, (a, b) in enumerate(zip(before, after, strict=True)) if a != b]
    for k in wrong:
        mesh.polygons[k].flip()
    mesh.update()
    mesh["outward"] = True
    return bool(wrong)


def light_round(path, thick, rings=5, sides=5, wider=1.08, root=True):
    """A tooth or a claw with few faces: corners and triangles. Without `root` it is open where it stands in the flesh."""
    path, thick = np.asarray(path, float), np.asarray(thick, float)
    s = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))))
    at = np.linspace(0, s[-1], rings)
    line = np.stack([np.interp(at, s, path[:, k]) for k in range(3)], 1)
    c, f, _ = tube_mesh(line, np.interp(at, s, np.interp(np.linspace(0, 1, len(path)), np.linspace(0, 1, len(thick)), thick)) * wider, sides)
    return np.asarray(c), [q for q in triangles(f) if root or rings * sides not in q]


def triangles(faces):
    return [(f[0], f[k], f[k + 1]) for f in faces for k in range(1, len(f) - 1)]


def lighter(part: Part, calm=0.5):
    """The same shape with at most `part.most` triangles; `calm` is how much its small bumps are smoothed first."""
    thing = kit.new_mesh("light_" + part.name, part.corners, part.faces)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    count = sum(len(p.vertices) - 2 for p in thing.data.polygons)
    for kind, values in (*([("SMOOTH", {"factor": calm, "iterations": 3})] if calm else []), ("DECIMATE", {"ratio": min(1.0, part.most / count), "use_collapse_triangulate": True})):
        change = thing.modifiers.new(kind, kind)
        for name, value in values.items():
            setattr(change, name, value)
        bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    out = np.array([p.co[:] for p in thing.data.vertices]), [tuple(p.vertices) for p in thing.data.polygons if len(p.vertices) == 3]
    bpy.data.objects.remove(thing)
    return out


def unfold(parts, light):
    """Every light face's place in the picture; islands of one part all get the same scale, `larger` times that of the others."""
    corners, faces = joined([light[p.name] for p in parts])
    thing = kit.new_mesh("all", corners, faces)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    edit = lambda: (bpy.ops.object.mode_set(mode="EDIT"), bpy.ops.mesh.select_all(action="SELECT"))
    edit()
    bpy.ops.uv.smart_project(angle_limit=np.radians(72), island_margin=0.001, margin_method="FRACTION", rotate_method="AXIS_ALIGNED")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    layer = thing.data.uv_layers.active.uv
    uv = np.empty(len(thing.data.loops) * 2, np.float32)
    layer.foreach_get("vector", uv)
    uv, at = uv.reshape(-1, 3, 2), 0
    assert len(uv) == len(faces), (len(uv), len(faces))
    for p in parts:
        n = len(light[p.name][1])
        uv[at:at + n] *= p.larger
        at += n
    layer.foreach_set("vector", uv.ravel())
    edit()
    bpy.ops.uv.pack_islands(rotate=True, margin=0.0015, margin_method="FRACTION", shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    uv = uv.ravel()
    thing.data.uv_layers.active.uv.foreach_get("vector", uv)
    bpy.data.objects.remove(thing)
    uv = uv.reshape(-1, 3, 2)
    cut = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])).sum() / 2
    print(f"OM1 light body: {len(faces)} triangles, {len(corners)} corners, the picture is {cut * 100:.0f} % used", flush=True)
    return corners, np.array(faces), np.clip(uv, 0, 1)


def spread(p, rounds=12):
    """Points beside a filled one take its colour, so that no black edge shows between two islands."""
    full = p[..., 3] > 0.5
    for _ in range(rounds):
        total, count = np.zeros_like(p), np.zeros(full.shape, np.float32)
        for a, b in ((0, 1), (0, -1), (1, 1), (1, -1)):
            m = np.roll(full, b, a)
            total += np.roll(p, b, a) * m[..., None]
            count += m
        new = ~full & (count > 0)
        p[new] = total[new] / count[new][:, None]
        full |= new
    return p


def make(parts, out, name, bones, parents, places, size=2048, skins=("skin",), bake=True, limbs=False, **foot):
    """`skins`: the first parts, those that are skin. `foot`: what `hard_parts.rooted` is to be called with. `limbs`: the skin of a part with
    bones of its own goes back to them where the rooting drew it onto others (`hard_parts.on_its_own_limb`). Without `bake` the pictures of an
    earlier run stay as they are and only the shapes, their places in the pictures and their shares are made again: the same shapes get the
    same places, and the pictures take most of an hour."""
    began = time.time()
    kit.use_graphics_card(8)
    light = {p.name: ((np.asarray(p.light[0], float), [tuple(f) for f in p.light[1]]) if p.wound else outward(*p.light)) if p.light else lighter(p) for p in parts}
    for p in parts:
        if p.light and p.things is None:
            p.corners, p.faces = outward(p.corners, p.faces)
    turned = {t.data.name for p in parts for t in p.things or () if turn_outward(t.data)}
    print("OM1 fine shapes whose faces were turned outward:", len(turned), flush=True)
    print("OM1 triangles", {k: len(f) for k, (_, f) in light.items()}, flush=True)
    sheets = list(dict.fromkeys(p.sheet for p in parts))
    corners, faces = joined([light[p.name] for p in parts])
    faces = np.array(faces)
    uv, starts = np.zeros((len(faces), 3, 2), np.float32), np.cumsum([0] + [len(light[p.name][1]) for p in parts])
    for sheet in sheets:                                             # each set of pictures is filled by its own parts only
        some, at = [p for p in parts if p.sheet == sheet], 0
        got = unfold(some, light)[2]
        for p in some:
            k, n = parts.index(p), len(light[p.name][1])
            uv[starts[k]:starts[k] + n], at = got[at:at + n], at + n
    fine, low, first_c, first_f = {}, {}, 0, 0
    target = kit.plain("target", (1, 1, 1))
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    for p in parts:
        c, f = light[p.name]
        fine[p.name] = p.things
        if p.things is None:
            thing = kit.new_mesh("fine_" + p.name, p.corners, p.faces)
            for layer, values in p.layers.items():
                kit.paint(thing, layer, values)
            thing.data.materials.append(p.material)
            fine[p.name] = [thing]
        low[p.name] = kit.new_mesh("low_" + p.name, corners[first_c:first_c + len(c)], [tuple(q) for q in (faces[first_f:first_f + len(f)] - first_c).tolist()])
        low[p.name].data.uv_layers.new(name="UVMap").uv.foreach_set("vector", uv[first_f:first_f + len(f)].ravel())
        low[p.name].data.materials.append(target)
        first_c, first_f = first_c + len(c), first_f + len(f)
    for sheet in sheets if bake else ():
        data, size_ = {}, size[sheet] if isinstance(size, dict) else size
        for what in ("DIFFUSE", "NORMAL", "ROUGHNESS", "EMIT", "AO"):
            image = bpy.data.images.new(what, size_, size_, alpha=True, float_buffer=what == "NORMAL", is_data=what != "DIFFUSE")
            image.generated_color = (0, 0, 0, 0)
            node.image = image
            bpy.context.scene.cycles.samples = 64 if what == "AO" else 6
            had = np.zeros(size_ * size_, bool)
            for p in (p for p in parts if p.sheet == sheet):
                seen = {*fine[p.name], low[p.name]} | ({t for k in p.shaded_by for t in fine[k]} | set(p.beside) if what == "AO" else set())
                for thing in (*(t for some in fine.values() for t in some), *low.values(), *(t for q in parts for t in q.beside)):
                    thing.hide_render = thing not in seen
                bpy.ops.object.select_all(action="DESELECT")
                for thing in fine[p.name]:
                    thing.select_set(True)
                low[p.name].select_set(True)
                bpy.context.view_layer.objects.active = low[p.name]
                bpy.ops.object.bake(type=what, pass_filter={"COLOR"} if what == "DIFFUSE" else set(), use_selected_to_active=True, cage_extrusion=p.reach, max_ray_distance=p.reach * 2.6,
                                    use_clear=False, margin=0, normal_g="NEG_Y", normal_space="TANGENT")
                if what == "ROUGHNESS" and p.rough is not None:
                    done = np.empty(size_ * size_ * 4, np.float32)
                    image.pixels.foreach_get(done)
                    done = done.reshape(-1, 4)
                    new = (done[:, 3] > 0.5) & ~had
                    done[new, :3] = p.rough
                    image.pixels.foreach_set(done.ravel())
                if what == "ROUGHNESS":
                    done = np.empty(size_ * size_ * 4, np.float32)
                    image.pixels.foreach_get(done)
                    had = done[3::4] > 0.5
            flat = np.empty(size_ * size_ * 4, np.float32)
            image.pixels.foreach_get(flat)
            data[what] = spread(flat.reshape(size_, size_, 4))
        packed = np.ones((size_, size_, 4), np.float32)
        packed[..., 0], packed[..., 1], packed[..., 2] = data["ROUGHNESS"][..., 0], data["AO"][..., 0], data["EMIT"][..., 0]
        data["NORMAL"][np.abs(data["NORMAL"][..., :3]).sum(-1) < 0.05] = (0.5, 0.5, 1, 1)
        data["NORMAL"][..., 3] = data["DIFFUSE"][..., 3] = 1
        for what, pixels, plain in (("colour", data["DIFFUSE"], False), ("normal", data["NORMAL"], True), ("rough_shade_glow", packed, True)):
            image = bpy.data.images.new(what, size_, size_, is_data=plain)
            image.pixels.foreach_set(pixels.ravel())
            image.filepath_raw = str(out / f"{name}{'_' + sheet if sheet else ''}_{what}.png")
            image.file_format = "PNG"
            image.save()
    shares = np.vstack([p.shares(light[p.name][0]) for p in parts])
    assert np.allclose(shares.sum(1), 1, atol=1e-3), "a corner hangs on no bone"
    # BEFORE THE HARD PARTS ARE ROOTED, everything that step reads: it is plain arithmetic, and what goes wrong in it can be found without Blender.
    # WITHOUT THE CORNERS NO FACE USES, before the hard parts are rooted: a corner alone counts as the middle of an open root and is added to
    # the piece before it, so the Nexus's teeth, nine corners in ten of them unused, were rooted by corners from all over him (2027-01-01).
    corners, faces, shares, counted = without_unused(corners, faces, shares, [(p.name, len(light[p.name][0]), len(light[p.name][1])) for p in parts])
    # What the rooting reads, kept: it is plain arithmetic, and how it is best called (`foot`) can be tried on this file without Blender.
    np.savez_compressed(out / f"{name}_unrooted.npz", corners=corners, faces=faces, weights=shares.astype(np.float32), parts=np.array(counted),
                        skins=np.array(skins), soft=np.array([*SOFT, *(p.name for p in parts if p.alone and p.name not in skins)]))
    if skins[0] in light:                                             # teeth, claws and spines move with the skin they come out of
        had = shares.copy()
        shares = rooted(corners, faces, shares, one_skin(counted, skins), soft=(*SOFT, *(p.name for p in parts if p.alone and p.name not in skins)), **foot)
        if limbs:
            shares, back = on_its_own_limb(shares, had, [row for row in counted if row[0] in skins], bones)
            print(f"OM1 {name}: {back} corners of its limbs' skin given back to their own bones", flush=True)
    np.savez_compressed(out / f"{name}.npz", corners=corners, faces=faces, uv=uv, weights=shares.astype(np.float32), bones=np.array(bones), parents=np.array(parents), at=np.asarray(places, float),
                        parts=np.array(counted), sheets=np.array(sheets),
                        sheet_of=np.repeat([sheets.index(p.sheet) for p in parts], [len(light[p.name][1]) for p in parts]))
    print(f"OM1 {name}: written in {time.time() - began:.0f} s", flush=True)
