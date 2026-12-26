"""The fallen statue as a model for the game, from the field of distances in `lava_statue.py`.

    blender --background --factory-startup --python tools/models/lava_statue_model.py -- <folder>
    python tools/models/lava_statue_model.py <folder>      # draws what the line above wrote, in grey, without Blender

Centimetres, up is up, 0 IS THE LAVA, and its front is -X as every thing's of the islands is (`lava_things.py`). It has two looks: "statue", its stone, and "iron", the
cuff and the chain. Every corner holds a colour as in `lava_road.py`: red how bright, green how much light reaches it, blue how much ash lies on it. SOOT lies in its
grooves and blackens its eyes and its mouth. NOTHING OF IT GLOWS: the light at its foot is the lava's, painted by the material as on the rocks beside it.

At most `MOST` triangles. What lies deeper in the lava than 7 cm is left out, and so are faces that only its back would show: the game's camera never turns.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from lava_road import IRON_CM, STONE_CM  # noqa: E402
from lava_statue import LOW, SCALE, noise, statue  # noqa: E402

MOST = 15000
STEP = 3.0
#: A link of the chain: so many places along its ring, and so many round its bar.
ALONG, ROUND = 14, 5
CAMERA = np.array((0.0, -0.5, 0.866))


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def into_game(p):
    """The statue is built as it is seen, x to the right and y up the picture. The game's camera looks along +X."""
    return np.stack([p[..., 1], -p[..., 0], p[..., 2]], -1)


def link(at, way, up, long, wide, r):
    """One link as a closed ring: corners, their normals and faces of three."""
    way = unit(np.array(way, float))
    up = np.array(up, float)
    up = unit(up - way * (up @ way))
    out = np.cross(way, up)
    a = np.arange(ALONG) * 2 * np.pi / ALONG
    line = np.stack([np.cos(a) * wide + np.sign(np.round(np.cos(a), 6)) * (long - wide), np.sin(a) * wide], 1)
    head = np.stack([np.cos(a), np.sin(a)], 1)
    b = np.arange(ROUND) * 2 * np.pi / ROUND
    n = (head[:, None, :1] * way + head[:, None, 1:] * up) * np.cos(b)[None, :, None] + out * np.sin(b)[None, :, None]
    p = np.array(at) + (line[:, None, :1] * way + line[:, None, 1:] * up) + r * n
    i, j = (k.ravel() for k in np.meshgrid(np.arange(ALONG), np.arange(ROUND), indexing="ij"))
    q = [i * ROUND + j, (i + 1) % ALONG * ROUND + j, (i + 1) % ALONG * ROUND + (j + 1) % ROUND, i * ROUND + (j + 1) % ROUND]
    faces = np.r_[np.stack([q[0], q[1], q[2]], 1), np.stack([q[0], q[2], q[3]], 1)]
    p, n = p.reshape(-1, 3), n.reshape(-1, 3)
    if (np.cross(p[faces[:, 1]] - p[faces[:, 0]], p[faces[:, 2]] - p[faces[:, 0]]) * n[faces[:, 0]]).sum() < 0:
        faces = faces[:, ::-1]
    return p, n, faces


def made():
    """Corners by face, their normals, places in the picture, colours, and the look of each face."""
    import bpy
    import openvdb

    s = statue(STEP, chain=False)
    grid = openvdb.FloatGrid(9.0 * STEP)
    grid.copyFromArray(np.clip(s.d, -9 * STEP, 9 * STEP).astype(np.float32))
    corners, quads = grid.convertToQuads(0.0)
    corners = corners * STEP + LOW
    faces = np.r_[quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]]
    slope = np.stack(np.gradient(s.d, STEP), -1)

    def at(field, p):
        i = np.clip(np.round((p - LOW) / STEP).astype(int), 0, np.array(s.d.shape) - 1)
        return field[i[..., 0], i[..., 1], i[..., 2]]

    def normals(p):
        return unit(at(slope, p))

    middle = corners[faces].mean(1)
    if (np.cross(corners[faces[:, 1]] - corners[faces[:, 0]], corners[faces[:, 2]] - corners[faces[:, 0]]) * normals(middle)).sum() < 0:
        faces = faces[:, ::-1]
    seen = (corners[faces][:, :, 2].max(1) > -14) & (normals(middle) @ CAMERA > -0.7)
    links = [link(*one) for one in s.links]
    left = MOST - 400 - sum(len(f) for _, _, f in links)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    mesh = bpy.data.meshes.new("whole")
    mesh.from_pydata(corners.tolist(), [], faces[seen].tolist())
    body = bpy.data.objects.new("whole", mesh)
    bpy.context.scene.collection.objects.link(body)
    fewer = body.modifiers.new("fewer", "DECIMATE")
    fewer.ratio, fewer.use_collapse_triangulate = left / seen.sum(), True
    few = body.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    p = np.empty(len(few.vertices) * 3, np.float32)
    few.vertices.foreach_get("co", p)
    few.calc_loop_triangles()
    f = np.empty(len(few.loop_triangles) * 3, np.int32)
    few.loop_triangles.foreach_get("vertices", f)
    p, f = p.reshape(-1, 3).astype(float), f.reshape(-1, 3)
    print(f"LAVA statue: {seen.sum()} triangles made {len(f)}")

    # EACH FACE HAS CORNERS OF ITS OWN. Faces that meet at a corner share the field's normal there, taken over a hand's breadth, so that a round part does not
    # look cut into triangles. WHERE A FACE TURNS FAR FROM IT there is an edge: it keeps its own, and the stone's broken edges stay sharp.
    here = p[f]
    middle = here.mean(1, keepdims=True)
    flat = unit(np.cross(here[:, 1] - here[:, 0], here[:, 2] - here[:, 0]))
    inside = here + (middle - here) / 3
    way = unit(sum(normals(here + 7 * np.array(off)) for off in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1), (0, 0, 0))))
    alike = np.clip(((way * flat[:, None]).sum(-1, keepdims=True) - 0.62) / 0.16, 0, 1)
    way = unit(alike * way + (1 - alike) * (0.55 * normals(inside) + 0.45 * flat[:, None]))
    tint = at(s.tint, middle[:, 0] - 1.5 * flat)

    # HOW OPEN each corner lies: along its normal, and slanting to four sides.
    side = unit(np.cross(way, (0.3, 0.9, 0.2)))
    over = np.cross(way, side)
    light = np.zeros(here.shape[:2])
    for v, w in ((way, 1.0), *((0.6 * way + 0.8 * u, 0.7) for u in (side, -side, over, -over))):
        for k in (15, 40, 90):
            q = inside + 5 * way + k * v
            light += np.where(((q > LOW) & (q < LOW + STEP * (np.array(s.d.shape) - 1))).all(-1), np.clip(np.minimum(at(s.d, q), 60.0) / (min(k, 60) * w), 0, 1), 1) / 15
    # SOOT where the surface lies deeper than what is round it.
    deep = s.d.astype(np.float32)
    for axis in range(3):
        d = np.cumsum(np.moveaxis(np.pad(deep, [(4, 4) if a == axis else (0, 0) for a in range(3)], mode="edge"), axis, 0), 0)
        deep = np.moveaxis(np.concatenate((d[8:9], d[9:] - d[:-9])) / 9, 0, axis)
    soot = np.clip(-at(deep, here) / 5.0, 0, 1)
    patch = noise(here.reshape(-1, 3), 170, 5).reshape(here.shape[:2])
    red = 0.5 * (1 + 0.35 * patch) * (1 - 0.72 * soot)
    red = np.where(tint[:, None] == 5, 0.035, np.where(tint[:, None] == 4, 0.22, np.where(tint[:, None] == 1, 0.42, red)))
    colour = np.stack([red, np.clip(light, 0.12, 1) ** 1.3, np.where(np.isin(tint, (1, 4, 5))[:, None], 0, np.clip(0.30 + 0.5 * patch, 0, 0.55) * light)], -1)

    axis = np.abs(flat).argmax(1)
    u = np.where((axis == 0)[:, None], here[..., 1], here[..., 0])
    v = np.where((axis == 2)[:, None], here[..., 1], here[..., 2])
    look = (tint == 1).astype(int)
    place = np.stack([u, v], -1) * SCALE / np.where(look, IRON_CM, STONE_CM)[:, None, None]
    out = [[here], [way], [place], [colour], [look]]
    for a, n, q in links:
        q = q[(a[q][:, :, 2].max(1) > -14) & (n[q].mean(1) @ CAMERA > -0.7)]
        p3, n3 = a[q], n[q]
        for one, new in zip(out, (p3, n3, np.stack([p3[..., 0], p3[..., 1] + p3[..., 2]], -1) * SCALE / IRON_CM, np.stack([np.full(p3.shape[:2], 0.40), np.clip(0.62 + 0.38 * n3[..., 2], 0.2, 1), np.zeros(p3.shape[:2])], -1),
                                  np.ones(len(q), int)), strict=True):
            one.append(new)
    p, n, place, colour, look = (np.concatenate(one) for one in out)
    return into_game(p) * SCALE, into_game(n), place, colour, look


def export(folder):
    import bpy

    folder.mkdir(parents=True, exist_ok=True)
    p, n, place, colour, look = made()
    if len(p) > MOST:
        raise SystemExit(f"{len(p)} triangles, and at most {MOST} are allowed")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    mesh = bpy.data.meshes.new("statue")
    mesh.from_pydata(p.reshape(-1, 3).tolist(), [], np.arange(len(p) * 3).reshape(-1, 3).tolist())
    for name in ("statue", "iron"):
        mesh.materials.append(bpy.data.materials.new(f"lava_{name}"))
    mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", place.astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", np.concatenate([colour, np.ones((*colour.shape[:2], 1))], -1).astype(np.float32).ravel())
    mesh.polygons.foreach_set("material_index", look)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(p), bool))
    mesh.normals_split_custom_set_from_vertices(n.reshape(-1, 3).tolist())
    body = bpy.data.objects.new("statue", mesh)
    bpy.context.scene.collection.objects.link(body)
    body.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(folder / "statue.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
    np.savez_compressed(folder / "statue_check.npz", p=p, n=n, colour=colour, look=look)
    print("LAVA file statue triangles", len(p), "from", p.reshape(-1, 3).min(0).round(), "to", p.reshape(-1, 3).max(0).round())


def draw(folder, wide=1400):
    """The model as the game's camera sees it, in grey with its painted colours, to compare with the picture of the field."""
    from PIL import Image

    told = np.load(folder / "statue_check.npz")
    p, n, colour, look = (told[k] for k in ("p", "n", "colour", "look"))
    right, over, down = np.array((0, -1.0, 0)), np.array((0.866, 0, 0.5)), np.array((0.5, 0, -0.866))
    eye = np.array((60.0, 0, 90.0)) - down * 900
    q = p - eye
    deep = q @ down
    x, y = (wide / 2 + (q @ right) / deep * wide * 0.8, wide * 0.27 - (q @ over) / deep * wide * 0.8)
    high = int(wide * 0.56)
    near, seen = np.full((high, wide), 1e9), np.full((high, wide), 26.0)
    sun = unit(np.array((0.55, 0.42, 0.72)))
    tone = np.where(look[:, None] == 1, 0.20, 0.42) * 2 * colour[..., 0] * colour[..., 1] * (0.95 * np.clip(n @ sun, 0, 1) + 0.30) + 0.05 * colour[..., 2]
    for k in range(len(p)):
        x0, x1, y0, y1 = int(max(x[k].min(), 0)), int(min(x[k].max() + 1, wide - 1)), int(max(y[k].min(), 0)), int(min(y[k].max() + 1, high - 1))
        size = (x[k, 1] - x[k, 0]) * (y[k, 2] - y[k, 0]) - (x[k, 2] - x[k, 0]) * (y[k, 1] - y[k, 0])
        if x1 < x0 or y1 < y0 or abs(size) < 1e-9:
            continue
        a, b = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
        w1 = ((a - x[k, 0]) * (y[k, 2] - y[k, 0]) - (x[k, 2] - x[k, 0]) * (b - y[k, 0])) / size
        w2 = ((x[k, 1] - x[k, 0]) * (b - y[k, 0]) - (a - x[k, 0]) * (y[k, 1] - y[k, 0])) / size
        z = deep[k, 0] + w1 * (deep[k, 1] - deep[k, 0]) + w2 * (deep[k, 2] - deep[k, 0])
        part = near[y0 : y1 + 1, x0 : x1 + 1]
        # ONLY FACES THAT TURN TO THE CAMERA, as the engine draws them: a face the wrong way round shows as a hole.
        good = (w1 >= 0) & (w2 >= 0) & (w1 + w2 <= 1) & (z < part) & (size < 0)
        part[good] = z[good]
        light = tone[k, 0] + w1 * (tone[k, 1] - tone[k, 0]) + w2 * (tone[k, 2] - tone[k, 0])
        seen[y0 : y1 + 1, x0 : x1 + 1][good] = 255 * np.clip(light[good], 0, 1) ** (1 / 2.2)
    Image.fromarray(seen.astype(np.uint8)).save(folder / "statue_check.png")


if __name__ == "__main__":
    if "--" in sys.argv:
        export(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
    elif len(sys.argv) > 1:
        draw(pathlib.Path(sys.argv[1]))
