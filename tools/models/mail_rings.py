"""One tile of riveted mail, modelled ring by ring, and what is left of it at every distance.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/mail_rings.py --
    B <folder>            writes rings.npz (the tile) and rings.png (to look at)

THE RING: 8 mm outside, wire 1.2 mm hammered flat (1.5 wide, 0.95 thick), a rivet where its ends overlap; every second row is of closed
rings, as real mail was made. Each ring goes through four others: rows lean left and right in turn (a photograph of the riveted hauberk
in the naval museum of Horten shows them as rows of ")))" and "((("), so mail has rows, and no knitted loops.

WHY IT DOES NOT FLICKER (looked up 2026-12-31, nothing here is invented): where a dot of the screen is larger than a ring, the relief must
not be read at one point of it. Games shrink the picture of the relief beforehand (mip levels), and what the shorter average normal says
about the lost relief goes into ROUGHNESS: Toksvig, "Mipmapping Normal Maps" (NVIDIA). The engine has it built in: a texture's
"Composite Texture" with "Add Normal Roughness To Green" (`ECompositeTextureMode`, `TextureCompressorModule.cpp`,
`CompositeNormalLengthToRoughness`). `levels` and `roughened` do the same sum, so a picture made here shows what the game will.

Lengths in this file are millimetres; the tile is `TILE` cm wide and high.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

OUT, WIDE, THICK = 8.0, 1.5, 0.95       # a ring's outer width, its wire's width in the ring's plane and across it
COLUMNS, ROWS = 10, 14                  # rings in a tile
SIDE = 52.8                             # the tile's width and height
TILE = SIDE / 10.0
ACROSS, DOWN = SIDE / COLUMNS, SIDE / ROWS
LEAN, TIP = 38.0, 7.0                   # how far a ring leans to its side, and forward at its lower end, degrees
PIXELS = 1024
RAISED = 4.4                            # what the whole range of the height stands for


def ring(rng=None, riveted=True, around=40, across=10):
    """One ring lying in the plane of x and y: points and faces. Hand-made: not quite round, its rivet anywhere."""
    rng = rng or np.random.default_rng(0)
    turn = np.arange(around) / around * 2 * np.pi
    mid = 0.5 * (OUT - WIDE)
    egg = 1 + rng.normal(0, 0.012) * np.cos(2 * turn + rng.uniform(0, 6)) + rng.normal(0, 0.008) * np.cos(3 * turn + rng.uniform(0, 6))
    near = np.abs((turn - rng.uniform(0, 2 * np.pi) + np.pi) % (2 * np.pi) - np.pi)
    lap = np.exp(-(near / 0.30) ** 4) if riveted else 0 * near          # the overlap is broader and thicker, the rivet stands on it
    head = np.exp(-(near / 0.13) ** 2) if riveted else 0 * near
    round_ = np.arange(across) / across * 2 * np.pi
    c, s = np.cos(round_), np.sin(round_)
    c, s = np.sign(c) * np.abs(c) ** 0.8, np.sign(s) * np.abs(s) ** 0.7         # a hammered wire: flat faces, round edges
    far = (mid * egg)[:, None] + 0.5 * WIDE * (1 + 0.35 * lap)[:, None] * c
    high = 0.5 * THICK * (1 + 0.25 * lap)[:, None] * s + 0.45 * head[:, None] * np.clip(s, 0, 1) * (np.abs(c) < 0.75)
    p = np.stack([far * np.cos(turn)[:, None], far * np.sin(turn)[:, None], high], -1)
    k = np.arange(around * across).reshape(around, across)
    o = np.roll(k, -1, 0)
    return p.reshape(-1, 3), np.stack([k, o, np.roll(o, -1, 1), np.roll(k, -1, 1)], -1).reshape(-1, 4)


def turned(p, lean, tip, spin=0.0):
    """Leaned about the way down (y), tipped about the row (x), spun in its own plane."""
    a, b, c = np.radians([lean, tip, spin])
    own = np.array([[np.cos(c), -np.sin(c), 0], [np.sin(c), np.cos(c), 0], [0, 0, 1]])
    side = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
    fore = np.array([[1, 0, 0], [0, np.cos(b), -np.sin(b)], [0, np.sin(b), np.cos(b)]])
    return p @ (fore @ side @ own).T


def cloth(seed=5):
    """The tile's rings and those that reach into it: points, faces, and for every face its ring's own chance (0 to 1)."""
    rng = np.random.default_rng(seed)
    points, faces, own, n = [], [], [], 0
    for row in range(ROWS):
        for column in range(COLUMNS):
            p, f = ring(rng, riveted=row % 2 == 0)
            way = 1 if row % 2 == 0 else -1
            p = turned(p, way * (LEAN + rng.normal(0, 3.0)), -TIP + rng.normal(0, 3.0), rng.uniform(-20, 20))
            at = np.array([(column + 0.5 * (row % 2) + 0.25) * ACROSS, (row + 0.5) * DOWN, 0.0]) + rng.normal(0, 0.13, 3)
            chance = rng.uniform()
            for i in (-1, 0, 1):
                for j in (-1, 0, 1):
                    q = p + at + (i * SIDE, j * SIDE, 0)
                    if q[:, 0].max() < -1 or q[:, 0].min() > SIDE + 1 or q[:, 1].max() < -1 or q[:, 1].min() > SIDE + 1:
                        continue
                    points.append(q)
                    faces.append(f + n)
                    own.append(np.full(len(f), chance))
                    n += len(q)
    return np.vstack(points), np.vstack(faces), np.concatenate(own)


def halved(a):
    return 0.25 * (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2])


def levels(tile):
    """The tile at full size, at half of it, and so on to one dot. The normal is averaged and never made one long again: how
    short it has become says how much relief is lost."""
    out = [np.asarray(tile, np.float32)]
    while out[-1].shape[0] > 1:
        out.append(halved(out[-1]))
    return out


def roughened(rough, length, power=1.0):
    """The engine's sum (`CompositeNormalLengthToRoughness`): roughness under an average normal of this length."""
    lost = (1.0 / np.maximum(length, 1e-4) - 1.0) * power
    r4 = np.asarray(rough) ** 4
    b = 2 * lost * (1 - r4)
    return ((r4 + b) / (1 + b)) ** 0.25


def level_for(dot):
    """Which level the engine reads where a dot of the screen covers `dot` cm of the mail."""
    return float(np.clip(np.log2(max(dot / TILE * PIXELS, 1.0)), 0, np.log2(PIXELS)))


def made(folder):
    """Photographs the modelled tile straight from above: normal, height, how open each place is, each ring's chance."""
    import blender_kit as kit
    import bpy

    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    kit.fresh_scene()
    kit.use_graphics_card(32)
    p, f, chance = cloth()
    thing = kit.new_mesh("rings", p, f)
    kept = thing.data.attributes.new("chance", "FLOAT", "FACE")
    kept.data.foreach_set("value", chance.astype(np.float32))
    ground = kit.new_mesh("under", [(-20, -20, -3), (SIDE + 20, -20, -3), (SIDE + 20, SIDE + 20, -3), (-20, SIDE + 20, -3)], [(0, 1, 2, 3)], False)
    scene, render = bpy.context.scene, bpy.context.scene.render
    data = bpy.data.cameras.new("above")
    data.type, data.ortho_scale = "ORTHO", SIDE
    eye = bpy.data.objects.new("above", data)
    eye.location = (SIDE / 2, SIDE / 2, 100)
    scene.collection.objects.link(eye)
    scene.camera = eye
    scene.cycles.use_denoising = False
    scene.view_settings.view_transform = "Raw"
    render.resolution_x = render.resolution_y = PIXELS
    render.image_settings.file_format, render.image_settings.color_depth = "OPEN_EXR", "32"
    kit.background((0, 0, 0), 0.0)
    n = kit.Nodes("told")
    new = n.tree.nodes.new
    glow = new("ShaderNodeEmission")
    n.tree.links.new(glow.outputs[0], n.end.inputs["Surface"])
    shape, closed = new("ShaderNodeNewGeometry"), new("ShaderNodeAmbientOcclusion")
    closed.inputs["Distance"].default_value, closed.samples = 6.0, 32
    parts, both = new("ShaderNodeSeparateXYZ"), new("ShaderNodeCombineXYZ")
    n.tree.links.new(shape.outputs["Position"], parts.inputs[0])
    n.tree.links.new(parts.outputs[2], both.inputs[0])
    n.tree.links.new(closed.outputs["AO"], both.inputs[1])
    n.tree.links.new(n.layer("chance"), both.inputs[2])
    for t in (thing, ground):
        t.data.materials.append(n.material)
    told = {}
    for word, socket in (("normal", shape.outputs["Normal"]), ("rest", both.outputs[0])):
        n.tree.links.new(socket, glow.inputs[0])
        render.filepath = str(folder / f"tile_{word}.exr")
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(render.filepath, check_existing=False)
        told[word] = np.array(image.pixels[:], np.float32).reshape(PIXELS, PIXELS, -1)[:, :, :3]
    normal = told["normal"] / np.maximum(np.linalg.norm(told["normal"], axis=2, keepdims=True), 1e-6)
    high, open_, chance = np.moveaxis(told["rest"], 2, 0)
    cover = np.clip((high + 2.95) / 0.1, 0, 1)
    height = np.clip((high + 0.5 * RAISED) / RAISED, 0, 1)
    light = cover * np.clip(0.15 + 1.0 * open_, 0, 1)
    normal = normal * cover[..., None] + np.array([0, 0, 1]) * (1 - cover[..., None])
    np.savez_compressed(folder / "rings.npz", tile=np.dstack([normal, height, light, chance * cover, cover]).astype(np.float32))
    for i, own in enumerate(levels(np.load(folder / "rings.npz")["tile"])):
        length = np.linalg.norm(own[..., :3], axis=2)
        print(f"## level {i}: {own.shape[0]} dots, normal's length {length.mean():.3f}, roughness 0.45 becomes {roughened(0.45, length).mean():.3f}, cover {own[..., 6].mean():.2f}, light {own[..., 4].mean():.2f}")


if __name__ == "__main__" and "--" in sys.argv:
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    made(sys.argv[sys.argv.index("--") + 1])
