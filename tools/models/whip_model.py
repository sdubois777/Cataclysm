"""The whip a player holds: a handle of 28 cm with an iron ring, and a braided lash of 3.5 m on a row of 28 bones, which the game moves as a rope.

    python whip_model.py paint <pictures>                                       its three pictures, 1024 by 1024
    blender ... --python whip_model.py -- look <pictures> <folder>              lying behind a figure in the dungeon's light, from the game's camera, and from near
    blender ... --python whip_model.py -- export <pictures> <folder>            Weapon_Whip.fbx

THE GAME READS TWO THINGS OF IT (`CataclysmWhipRope.cpp`): the bone `handle` and after it one bone at the beginning of each piece of 12.5 cm, up along z
from the end of the handle, and two material slots, the handle's first and the lash's second. `test_the_whip_is_a_rope.py` holds both files together.
Lengths are centimetres; the hand holds it at nought.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

PIECES, PIECE_CM = 28, 12.5
LENGTH = PIECES * PIECE_CM
#: The handle, and where the lash begins at its upper end.
LOW, HIGH = -11.0, 17.0
#: The thin tail's length, and how thick the lash is at its thickest, a hand's breadth from the ring, and where the tail begins. IT WAS 4.5 AND 1.2 cm:
#: as thin as the joints between the game's floor stones, and lost among them (film of 2026-12-25).
TAIL = 25.0
THICK, THIN = 7.0, 3.0
#: At the ring, and how far from it the lash is at its thickest.
BEGINS, SWELLS = 4.6, 22.0
BONES = ["handle", *(f"lash_{k + 1:02d}" for k in range(PIECES))]
HANDLE, LASH = 0, 1
MOST = 4000

#: Where each surface lies, from the picture's lower edge. The braid goes once round the lash, the straps once round the handle.
STRIPS = {"braid": (0.0, 0.5), "strap": (0.5, 0.75), "iron": (0.75, 0.875), "tail": (0.875, 1.0)}
SIZE = 1024
#: So many centimetres of the lash at its thickest are one length of the picture: with eight strands across it the braid's stitches are as long as wide.
ROUND_CM = np.pi * THICK
STRANDS, ALONG = 4, 8
PICTURE_CM = ROUND_CM * ALONG / STRANDS


def half_thick(cm):
    return np.interp(cm, (0, SWELLS, LENGTH - TAIL), (BEGINS / 2, THICK / 2, THIN / 2))


class Skin:
    """Corners, faces, the place of each face's corner in the picture, the bones that hold each corner, and which material a face has."""

    def __init__(self):
        self.at, self.faces, self.places, self.bones, self.slots, self.sharp = [], [], [], [], [], []

    def tube(self, ways, sides, along, strip, slot, turn=0.0, sharp=False):
        """`ways` is a list of (z, half as thick). `along` says how far along the picture each of them is. Closed at both ends."""
        low, high = STRIPS[strip]
        edge = 0.006
        low, high = low + edge, high - edge
        # THE BRAID AND THE STRAPS ARE PAINTED TO MEET THEMSELVES, so once round is the whole strip.
        if strip in ("braid", "strap"):
            low, high = STRIPS[strip]
        first = len(self.at)
        for z, r in ways:
            around = np.arange(sides) / sides * 2 * np.pi + turn
            for a in around:
                self.at.append((r * np.cos(a), r * np.sin(a), z))
                self.bones.append(held(z))
        for k in range(len(ways) - 1):
            for j in range(sides):
                a, b = first + k * sides + j, first + k * sides + (j + 1) % sides
                self.faces.append((a, b, b + sides, a + sides))
                v0, v1 = low + (high - low) * j / sides, low + (high - low) * (j + 1) / sides
                self.places.append(((along[k], v0), (along[k], v1), (along[k + 1], v1), (along[k + 1], v0)))
                self.slots.append(slot)
                self.sharp.append(sharp)
        for ring, turned in ((0, True), (len(ways) - 1, False)):
            loop = [first + ring * sides + j for j in range(sides)]
            loop = loop[::-1] if turned else loop
            self.faces.append(tuple(loop))
            middle = (low + high) / 2
            self.places.append(tuple((along[ring] + 0.02 * np.cos(2 * np.pi * j / sides), middle + 0.02 * np.sin(2 * np.pi * j / sides)) for j in range(sides)))
            self.slots.append(slot)
            self.sharp.append(sharp)

    def triangles(self):
        return sum(len(one) - 2 for one in self.faces)


def held(z):
    """Which bones hold what is so high, and how firmly. The handle is one stiff thing; along the lash one piece passes over into the next."""
    if z <= HIGH:
        return {0: 1.0}
    x = (z - HIGH) / PIECE_CM - 0.5
    k = int(np.floor(x))
    if k < 0:
        return {1: 1.0}
    if k >= PIECES - 1:
        return {PIECES: 1.0}
    share = x - k
    return {k + 1: 1 - share, k + 2: share}


def whip():
    s = Skin()
    # THE HANDLE: a knob at its foot, wound with a strap, thicker in the middle.
    foot = [(LOW, 1.1), (LOW + 0.35, 1.95), (LOW + 1.2, 2.35), (LOW + 2.2, 2.3), (LOW + 3.0, 1.85), (LOW + 3.5, 1.5)]
    s.tube(foot, 12, [z / 26 for z, _ in foot], "strap", HANDLE)
    grip = [(z, 1.5 + 0.28 * np.sin(np.pi * (z - LOW - 3.3) / (HIGH - LOW - 5.0))) for z in np.linspace(LOW + 3.3, HIGH - 1.7, 6)]
    s.tube(grip, 12, [z / 13 for z, _ in grip], "strap", HANDLE)
    # THE IRON RING holds the lash: two raised edges with a groove between them.
    ring = [(HIGH - 2.1, 1.9), (HIGH - 1.9, 2.65), (HIGH - 1.2, 2.75), (HIGH - 0.9, 2.45), (HIGH - 0.3, 2.45), (HIGH, 2.8), (HIGH + 0.7, 2.7), (HIGH + 0.9, 1.9)]
    s.tube([(min(z, HIGH) if z > HIGH else z, r) for z, r in ring[:6]] + ring[6:], 16, [k * 0.05 for k in range(8)], "iron", HANDLE, sharp=True)
    for k, one in enumerate(s.at):
        if one[2] > HIGH:
            s.bones[k] = {0: 1.0}
    # THE LASH, four rings to each piece, so that it bends round and not in corners.
    cm = np.linspace(0, LENGTH - TAIL, int((LENGTH - TAIL) / PIECE_CM * 4) + 1)
    r = half_thick(cm)
    # THE STITCHES GROW SMALLER as the lash grows thinner.
    grown = np.concatenate(([0], np.cumsum(np.diff(cm) / PICTURE_CM * (THICK / 2 / r[1:]) ** 0.7)))
    s.tube(list(zip(HIGH + cm, r, strict=True)), 10, grown, "braid", LASH)
    # A KNOT, and after it the tail: one thin strand of leather, frayed at its end.
    knot = [(-2.6, 1.5), (-1.7, 2.1), (0.0, 2.4), (1.7, 2.0), (2.8, 1.2)]
    at = HIGH + LENGTH - TAIL
    s.tube([(at + z, one) for z, one in knot], 8, [0.1 * k for k in range(5)], "tail", LASH)
    tail = np.linspace(0.5, TAIL, 9)
    s.tube([(at + z, one) for z, one in zip(tail, np.interp(tail, (0, 15, TAIL), (1.15, 1.0, 0.6)), strict=True)], 5, list(tail / 30), "tail", LASH)
    if s.triangles() > MOST:
        raise SystemExit(f"{s.triangles()} triangles and at most {MOST} are allowed")
    return s


# ---------------------------------------------------------------- its pictures


def step(a, low, high):
    t = np.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    return np.asarray(a) * (1 - share[..., None]) + np.asarray(b) * share[..., None]


def cloud(rows, seed, size, stretch=1.0):
    """Soft noise that meets itself at every edge of the strip, between about -1 and 1."""
    luck = np.random.default_rng(seed)
    out = np.zeros((rows, SIZE))
    u, v = np.arange(SIZE) / SIZE, np.arange(rows) / rows
    for layer in range(4):
        many = max(2, round(SIZE / size * 2**layer / stretch)), max(2, round(rows / size * 2**layer))
        grid = luck.uniform(-1, 1, (many[1], many[0]))
        x, y = u * many[0], v * many[1]
        i, j = np.floor(x).astype(int), np.floor(y).astype(int)
        fx, fy = step(x - i, 0, 1), step(y - j, 0, 1)
        a, b = grid[j][:, i], grid[j][:, (i + 1) % many[0]]
        c, d = grid[(j + 1) % many[1]][:, i], grid[(j + 1) % many[1]][:, (i + 1) % many[0]]
        out += 0.55**layer * ((a * (1 - fx) + b * fx) * (1 - fy[:, None]) + (c * (1 - fx) + d * fx) * fy[:, None])
    return out


def leather(worn, deep, grain, dark=(0.026, 0.015, 0.009), light=(0.28, 0.165, 0.088)):
    """Dark in the depth, rubbed light where it stands out: on the game's dark floor the lash is seen by its rubbed strands. The handle has a darker one."""
    return mix(mix(dark, light, np.clip(worn, 0, 1)), (0.004, 0.003, 0.002), np.clip(deep, 0, 1)) * (1 + 0.18 * grain[..., None])


def braid(rows):
    """Flat strands, two families of `STRANDS`, each over two of the other and then under two, as a whip is braided: long slanting stitches."""
    u, v = np.meshgrid(np.arange(SIZE) / SIZE, np.arange(rows) / rows)
    a, b = STRANDS * v + ALONG * u, STRANDS * v - ALONG * u
    top = (np.floor(a) + np.floor(b)) % 4 < 2
    across = np.where(top, a % 1, b % 1)
    along = np.where(top, (np.floor(a) + b) % 4, (np.floor(b) + a) % 4 - 2) / 2
    # A STRAND IS FLAT with rounded edges, and dips where it goes under the next.
    edge, end = np.abs(2 * across - 1), np.abs(2 * along - 1)
    high = 0.62 * np.sqrt(np.clip(1 - edge**2, 0, 1)) + 0.38 * (1 - end**3)
    which = np.where(top, np.floor(a), 31 + np.floor(b)).astype(int) % 61
    luck = np.random.default_rng(5).uniform(-1, 1, 61)[which]
    # ITS GRAIN runs along the strand.
    grain, dirt = cloud(rows, 11, 14), cloud(rows, 12, 150)
    lines = np.sin(across * 2 * np.pi * 3 + 2 * grain)
    worn = step(high + 0.10 * grain + 0.05 * lines + 0.1 * luck, 0.55, 1.12) * (0.8 + 0.3 * dirt)
    deep = step(edge, 0.82, 1.0) + 0.6 * step(end, 0.86, 1.0)
    return leather(worn, deep, 0.7 * grain + 0.3 * lines + 0.4 * luck), 0.30 * high + 0.01 * grain, 0.58 - 0.16 * worn + 0.06 * grain, 0 * high


def strap(rows):
    """A strap wound round the handle, its turns a finger wide, each lying over the one before."""
    u, v = np.meshgrid(np.arange(SIZE) / SIZE, np.arange(rows) / rows)
    turn = 5 * u + v
    t = turn % 1
    grain, dirt = cloud(rows, 21, 12), cloud(rows, 22, 120)
    high = 0.35 + 0.65 * step(t, 0.0, 0.12) * (1 - 0.45 * t)
    worn = step(high + 0.15 * grain + 0.25 * dirt, 0.35, 1.2)
    # SWEAT AND HANDS have made its middle dark and smooth.
    return leather(worn, 1 - step(t, 0.0, 0.07), grain, (0.016, 0.010, 0.007), (0.085, 0.047, 0.026)), 0.16 * high + 0.01 * grain, 0.52 + 0.08 * grain, 0 * high


def iron(rows):
    grain, spots = cloud(rows, 31, 10), cloud(rows, 32, 70)
    rust = step(spots + 0.35 * grain, 0.15, 0.75)
    colour = mix((0.085, 0.082, 0.080), (0.080, 0.036, 0.017), rust) * (1 + 0.2 * grain[..., None])
    return colour, 0.03 * grain, 0.42 + 0.35 * rust, 1 - 0.8 * rust


def tail(rows):
    grain, long = cloud(rows, 41, 9), cloud(rows, 42, 12, stretch=9)
    return leather(step(long + 0.3 * grain, -0.7, 0.9), 0 * grain, grain), 0.03 * long, 0.62 + 0.08 * grain, 0 * grain


def pictures():
    colour, normal, orm = (np.zeros((SIZE, SIZE, 3)) for _ in range(3))
    for name, make in {"braid": braid, "strap": strap, "iron": iron, "tail": tail}.items():
        rows = slice(round(STRIPS[name][0] * SIZE), round(STRIPS[name][1] * SIZE))
        paint, high, rough, metal = make(rows.stop - rows.start)
        cm_u = PICTURE_CM / SIZE if name == "braid" else 26 / SIZE
        cm_v = ROUND_CM / (rows.stop - rows.start) if name == "braid" else 10.5 / (rows.stop - rows.start)
        across = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * cm_u)
        up = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) / (2 * cm_v)
        n = np.stack((-across, -up, np.ones_like(high)), -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        around = sum(np.roll(high, by, k) for by in (-10, 10) for k in (0, 1)) / 4
        linear = np.clip(paint, 0, 1)
        colour[rows] = np.where(linear <= 0.0031308, 12.92 * linear, 1.055 * linear ** (1 / 2.4) - 0.055)
        normal[rows] = n * (0.5, -0.5, 0.5) + 0.5
        orm[rows] = np.stack((1 - np.clip((around - high) / 0.25, 0, 0.7), np.clip(rough, 0.05, 1), np.clip(metal, 0, 1)), -1)
    return {"colour": colour, "normal": normal, "orm": orm}


def paint(folder):
    from PIL import Image  # Blender has no Pillow.

    folder.mkdir(parents=True, exist_ok=True)
    for name, made in pictures().items():
        Image.fromarray((np.clip(made[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"whip_{name}.png")
        print("WHIP wrote", folder / f"whip_{name}.png")


# ---------------------------------------------------------------- in Blender


def built(kit, skin, corners=None, name="Weapon_Whip", looks=()):
    bpy = kit.bpy
    thing = kit.new_mesh(name, skin.at if corners is None else corners, skin.faces)
    mesh = thing.data
    row = mesh.uv_layers.new(name="UVMap")
    for face, places, slot in zip(mesh.polygons, skin.places, skin.slots, strict=True):
        face.material_index = slot
        for k, place in zip(face.loop_indices, places, strict=True):
            row.data[k].uv = place
    for look in looks or [bpy.data.materials.new(word) for word in ("handle", "lash")]:
        mesh.materials.append(look)
    # THE IRON'S EDGES AND THE CUT ENDS are corners; leather is round.
    sharp = {edge for face, one in zip(mesh.polygons, skin.sharp, strict=True) if one or len(face.vertices) > 4 for edge in face.edge_keys}
    folded = mesh.attributes.new("sharp_edge", "BOOLEAN", "EDGE")
    ways = {}
    for face in mesh.polygons:
        for edge in face.edge_keys:
            ways.setdefault(edge, []).append(face.normal.copy())
    for edge in mesh.edges:
        beside = ways.get(edge.key, [])
        folded.data[edge.index].value = bool(edge.key in sharp and len(beside) == 2 and beside[0].angle(beside[1]) > np.radians(33))
    return thing


def worn(kit, folder):
    """The three pictures as the game's material will use them."""
    n = kit.Nodes("whip")
    tree = n.material.node_tree

    def picture(kind):
        one = tree.nodes.new("ShaderNodeTexImage")
        one.image = kit.bpy.data.images.load(str(folder / f"whip_{kind}.png"), check_existing=True)
        if kind != "colour":
            one.image.colorspace_settings.name = "Non-Color"
        return one.outputs["Color"]

    split = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(picture("orm"), split.inputs[0])
    # UNREAL'S NORMAL has its green the other way round.
    parts, joined = tree.nodes.new("ShaderNodeSeparateColor"), tree.nodes.new("ShaderNodeCombineColor")
    tree.links.new(picture("normal"), parts.inputs[0])
    for k in (0, 2):
        tree.links.new(parts.outputs[k], joined.inputs[k])
    tree.links.new(n.math("SUBTRACT", 1.0, parts.outputs[1]), joined.inputs[1])
    turned = tree.nodes.new("ShaderNodeNormalMap")
    tree.links.new(joined.outputs[0], turned.inputs["Color"])
    n.set(Base_Color=picture("colour"), Roughness=split.outputs[1], Metallic=split.outputs[2], Normal=turned.outputs[0])
    return n.material


def posed(skin, points, handle):
    """The corners with the lash along `points` and the handle as `handle` turns and moves it: what the game does with the bones."""
    turns, places = [handle[:3, :3]], [handle[:3, 3]]
    turn, way = handle[:3, :3].copy(), handle[:3, 2].copy()
    for k in range(PIECES):
        to = points[k + 1] - points[k]
        to /= np.linalg.norm(to)
        axis, c = np.cross(way, to), way @ to
        x = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
        turn, way = (np.eye(3) + x + x @ x / (1 + c)) @ turn, to
        turns.append(turn)
        places.append(points[k])
    rest = [np.zeros(3), *(np.array((0, 0, HIGH + k * PIECE_CM)) for k in range(PIECES))]
    out = []
    for at, bones in zip(np.array(skin.at), skin.bones, strict=True):
        out.append(sum(share * (turns[b] @ (at - rest[b]) + places[b]) for b, share in bones.items()))
    return np.array(out)


def lying(hand, way, bends=1.0):
    """A lash as the game's rope lies, near enough to judge the model by: from the hand to the floor in a curve, and away behind in a slow bend."""
    points, to, at = [np.array(hand, float)], np.array(way, float), np.array(hand, float)
    for k in range(PIECES):
        floor = (half_thick(k * PIECE_CM) if k < PIECES - 2 else 0.5) + 0.1
        if at[2] > floor + 0.5:
            to = to * 0.72 + np.array((0.42, 0.0, -1.0)) * 0.28 * (1 if at[2] > 40 else 0.8)
        else:
            a = np.radians(24 * np.sin(k * 0.42) * bends)
            to = np.array((np.cos(a), np.sin(a), 0.0))
        to = to / np.linalg.norm(to)
        at = at + to * PIECE_CM
        if at[2] < floor:
            at[2] = floor
            flat = at[:2] - points[-1][:2]
            at[:2] = points[-1][:2] + flat / np.linalg.norm(flat) * np.sqrt(PIECE_CM**2 - (points[-1][2] - floor) ** 2)
        points.append(at.copy())
    return np.array(points)


def look(folder, out):
    import blender_kit as kit
    import object_models as shown

    bpy, skin = kit.bpy, whip()
    out.mkdir(parents=True, exist_ok=True)
    way = np.array((0.42, -0.1, -0.9))
    way /= np.linalg.norm(way)
    side = np.cross((0, 1, 0), way)
    side /= np.linalg.norm(side)
    handle = np.eye(4)
    handle[:3, 0], handle[:3, 1], handle[:3, 2], handle[:3, 3] = side, np.cross(way, side), way, (26, -8, 88)
    points = lying(handle[:3, 3] + way * HIGH, way)
    corners = posed(skin, points, handle)
    bpy.ops.wm.open_mainfile(filepath=str(shown.ROOM))
    for one in [o for o in bpy.data.objects if o.name.startswith("Grey ball")]:
        bpy.data.objects.remove(one)
    before = set(bpy.data.objects)
    thing = built(kit, skin, corners + (-120, shown.SUNNY, 0), looks=[worn(kit, folder)] * 2)
    shown.figure((-120, shown.SUNNY, 0))
    bpy.context.view_layer.update()
    for one in [o for o in bpy.data.objects if o not in before and o.parent is None]:
        one.matrix_world = kit.Matrix.Scale(0.01, 4) @ one.matrix_world
    bpy.context.view_layer.update()
    kit.use_graphics_card(64)
    scene, path, wide, high = bpy.context.scene, out / "whip_room.png", 2560, 1080
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = wide, high, 100
    scene.render.image_settings.file_format, scene.render.filepath = "PNG", str(path)
    bpy.ops.render.render(write_still=True)
    picture = bpy.data.images.load(str(path))
    picture.colorspace_settings.name = "Non-Color"
    light = np.array(picture.pixels[:]).reshape(high, wide, -1)[::-1, :, :3] @ (0.299, 0.587, 0.114) * 255
    which = shown.seen_in([[thing]], wide, high, 2)
    seen = light[1::2, 1::2][: which.shape[0], : which.shape[1]][which == 0]
    print(f"WHIP seen: {len(seen) * 4} dots, half below {np.median(seen):.0f}, a tenth below {np.percentile(seen, 10):.0f}, a tenth above {np.percentile(seen, 90):.0f}; the floor in the sun {shown.SUNLIT}")
    # FROM NEAR: the handle with the ring, and the lash with its knot and tail.
    straight = np.array(skin.at)
    for name, spot, seen_from, moved in (("handle", (0, 0, 8), (0.3, -1, 0.15), straight), ("braid", (0, 0, HIGH + 60), (0.3, -1, 0.1), straight),
                                         ("tail", (0, 0, HIGH + LENGTH - TAIL), (0.3, -1, 0.1), straight)):
        shown.stage(False)
        for one in [o for o in bpy.data.objects if o.name.startswith("floor")]:
            one.location = (0, 0, -60)
        built(kit, skin, moved, looks=[worn(kit, folder)] * 2)
        at, seen_from = kit.Vector(spot), kit.Vector(seen_from).normalized()
        kit.lamp(at + seen_from * 120 + kit.Vector((-90, 0, 110)), at, 60, 45, (1.0, 0.93, 0.85)).data.shape = "DISK"
        kit.camera(at + seen_from * 75, at, 50)
        kit.picture(out / f"whip_near_{name}.png", (900, 900))


def export(out):
    import blender_kit as kit
    import voidling_export

    bpy, skin = kit.bpy, whip()
    out.mkdir(parents=True, exist_ok=True)
    kit.fresh_scene()
    thing = built(kit, skin)
    # THIS NAME ONLY: Unreal leaves out a node called Armature, and makes one more bone out of any other.
    bones = bpy.data.objects.new("Armature", bpy.data.armatures.new("Armature"))
    bpy.context.scene.collection.objects.link(bones)
    bpy.context.view_layer.objects.active = bones
    bpy.ops.object.mode_set(mode="EDIT")
    before = None
    for k, name in enumerate(BONES):
        bone = bones.data.edit_bones.new(name)
        z = 0.0 if k == 0 else HIGH + (k - 1) * PIECE_CM
        bone.head, bone.tail, bone.roll, bone.parent = (0, 0, z), (0, 5, z), 0, before
        before = bone
    bpy.ops.object.mode_set(mode="OBJECT")
    groups = [thing.vertex_groups.new(name=name) for name in BONES]
    for k, held_by in enumerate(skin.bones):
        for bone, share in held_by.items():
            groups[bone].add([k], share, "REPLACE")
    voidling_export.hang(thing, bones)
    voidling_export.write_fbx(out / "Weapon_Whip.fbx")
    print("WHIP written: triangles", skin.triangles(), "corners", len(skin.at), "bones", len(BONES))


if __name__ == "__main__":
    asked = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    if asked[0] == "paint":
        paint(pathlib.Path(asked[1]))
    elif asked[0] == "look":
        look(pathlib.Path(asked[1]), pathlib.Path(asked[2]))
    else:
        export(pathlib.Path(asked[2]))
