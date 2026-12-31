"""Draws every surface of Death's village flat, once, and writes it as pictures that come again: colour, slopes, roughness and height.

    blender --background --factory-startup --python tools/models/village_bake.py -- <folder for the pictures> [only=boards,road]

The surfaces are the look sample's own formulas (`village_looks.py`, `village_scene.ground`); from here on a floor is drawn with the
pictures and no longer with the formulas, because pictures are what the game gets. For each surface `<name>_colour.png`,
`<name>_slopes.png` (red to the right, green up) and `<name>_rough_height.png` (red: roughness; green: height between the two numbers
`pictures.json` gives in cm; blue: where the road's own picture is shown, on the road only), and the masks `frost.png` and `which.png` (red: where the land's frost is thick; green: its torn rim). Nothing of it is
committed. What is NOT in a picture and is left to the game's own light: the dark in joints and corners, and frost on what looks up, which
a surface mixes in from `frost.png` by the direction a face looks.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import blender_kit as kit
import numpy as np
import village_looks as looks
import village_scene as scene
import village_surfaces as surfaces

bpy = kit.bpy

#: surface: how the look sample makes it, and the layers of the ground it is drawn with
MAKERS = {
    "boards": (lambda: looks.wood("old_boards", (0.034, 0.031, 0.029), (0.118, 0.110, 0.102)), {}),
    "shakes": (lambda: looks.wood("old_shakes", (0.026, 0.024, 0.023), (0.098, 0.093, 0.088)), {}),
    # NEW WOOD, of the coffins, their lids and the maker's planks: pale, as light as the frost beside it.
    "coffin": (lambda: looks.wood("coffin_boards", (0.130, 0.105, 0.074), (0.400, 0.335, 0.240)), {}),
    "field_stone": (lambda: looks.stone("village_stone", (0.115, 0.114, 0.108), (0.285, 0.283, 0.270), lines=True), {}),
    "chapel_stone": (lambda: looks.stone("old_lime", (0.088, 0.082, 0.070), (0.205, 0.194, 0.168), dirty=0.40, spots=0.35, reach=5.0, lines=True), {}),
    "grave_stone": (lambda: scene.lichen(looks.stone("grave_stone", (0.132, 0.127, 0.112), (0.300, 0.288, 0.257), lines=True)), {}),
    "bone": (lambda: looks.stone("old_bone", (0.205, 0.177, 0.124), (0.350, 0.315, 0.238), dirty=0.95, spots=0.2, reach=6.0), {}),
    "cloth": (lambda: looks.war_cloth("linen", dye=((0.155, 0.150, 0.139), (0.350, 0.341, 0.316))), {}),
    "bark": (looks.bark, {}),
    # THE LAND: frost, brown dead earth, earth that is walked on, earth that has been dug.
    "earth_a": (scene.ground, {"frost": 1.0}), "earth_b": (scene.ground, {"frost": 0.05}),
    "trodden": (scene.ground, {"way": 1.0, "frost": 0.22}), "dug": (scene.ground, {"fresh": 1.0}),
}
PASSES = {"colour": ("DIFFUSE", {"COLOR"}), "rough": ("ROUGHNESS", set()), "slopes": ("NORMAL", set())}


def flat(material, size, points, layers):
    """Draws a surface on a level sheet of `size` cm that looks up: its colour, its roughness and its slopes, each (points, points, 3)."""
    wide, high = size
    mesh = bpy.data.meshes.new("sheet")
    corners = np.array([(0, 0, 0), (wide, 0, 0), (wide, high, 0), (0, high, 0)], np.float32)
    mesh.from_pydata(corners.tolist(), [], [(0, 1, 2, 3)])
    mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", (corners[:, :2] / (wide, high)).astype(np.float32).ravel())
    # A PIECE'S OWN NUMBERS, as its heap would give them: a middle tone, no crack, the grain running up the sheet.
    mesh.attributes.new("tone", "FLOAT", "POINT").data.foreach_set("value", np.full(4, 0.5, np.float32))
    mesh.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", (corners * (1, 0.05, 1)).astype(np.float32).ravel())
    mesh.attributes.new("crack", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.tile(np.float32((1e3, -1, 1e3)), 4))
    for name in ("way", "fresh", "frost", "pit", "press", "water"):
        mesh.attributes.new(name, "FLOAT", "POINT").data.foreach_set("value", np.full(4, layers.get(name, 0.0), np.float32))
    mesh.materials.append(material)
    sheet = bpy.data.objects.new("sheet", mesh)
    bpy.context.scene.collection.objects.link(sheet)
    bpy.context.view_layer.objects.active = sheet
    sheet.select_set(True)
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    material.node_tree.nodes.active = node
    out = {}
    for name, (kind, part) in PASSES.items():
        image = bpy.data.images.new(f"drawn_{name}", points[0], points[1], alpha=False, float_buffer=True, is_data=name != "colour")
        node.image = image
        bpy.ops.object.bake(type=kind, pass_filter=part, margin=0, use_clear=True)
        got = np.empty(points[0] * points[1] * 4, np.float32)
        image.pixels.foreach_get(got)
        out[name] = got.reshape(points[1], points[0], 4)[..., :3].astype(np.float64)
        bpy.data.images.remove(image)
    bpy.data.objects.remove(sheet)
    return out["colour"], out["rough"][..., 0], out["slopes"]


def write(path, *layers, colour=False):
    """One to three grids, or one picture of three numbers, as a PNG of 8 bits; a colour is written the way a screen shows it."""
    a = np.clip(layers[0] if layers[0].ndim == 3 else np.stack([layers[k] if k < len(layers) else np.zeros_like(layers[0]) for k in range(3)], -1), 0, 1)
    if colour:
        a = np.where(a <= 0.0031308, 12.92 * a, 1.055 * a ** (1 / 2.4) - 0.055)
    high, wide = a.shape[:2]
    image = bpy.data.images.new("written", wide, high, alpha=False)
    image.pixels.foreach_set(np.concatenate((a, np.ones((high, wide, 1))), -1).astype(np.float32).ravel())
    image.filepath_raw, image.file_format = str(path), "PNG"
    image.save()
    bpy.data.images.remove(image)


def kept(folder, name, colour, rough, slopes, height, more=None):
    low, high = float(height.min()), float(height.max())
    write(folder / f"{name}_colour.png", colour, colour=True)
    write(folder / f"{name}_slopes.png", slopes)
    write(folder / f"{name}_rough_height.png", rough, (height - low) / max(high - low, 1e-6), *(() if more is None else (more,)))
    print(f"PICTURE {name:<13} {colour.shape[1]} x {colour.shape[0]} points, {surfaces.PICTURES[name][0][0] / 100:.2f} x {surfaces.PICTURES[name][0][1] / 100:.2f} m, height {low:+.1f} to {high:+.1f} cm, mean colour {colour.mean((0, 1)).round(3)}")
    return [round(low, 3), round(high, 3)]


def main():
    given = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(given[0])
    folder.mkdir(parents=True, exist_ok=True)
    options = dict(x.split("=", 1) for x in given[1:])
    only = set(options["only"].split(",")) if "only" in options else set(surfaces.PICTURES)
    kit.fresh_scene()
    kit.use_graphics_card(4)
    record = folder / "pictures.json"
    # A run that draws only some pictures keeps what the list says of the others.
    heights = json.loads(record.read_text())["height_cm"] if record.exists() else {}
    trodden = None
    for name, (make, layers) in MAKERS.items():
        if name not in only and not (name == "trodden" and "road" in only):
            continue
        size, points = surfaces.PICTURES[name]
        colour, rough, slopes = flat(make(), size, points, layers)
        colour, rough, slopes = surfaces.seamless(colour), surfaces.seamless(rough), surfaces.seamless(slopes, True)
        height = surfaces.height_of(slopes, size[0] / points[0])
        if name == "trodden":
            trodden = colour, rough, height
        if name in only:
            heights[name] = kept(folder, name, colour, rough, slopes, height)
    if "road" in only:
        colour, rough, height, shown = surfaces.road(*trodden)
        heights["road"] = kept(folder, "road", colour, rough, surfaces.slopes_of(height, 1.0), height, shown)
    frost, which, speck = surfaces.masks()
    write(folder / "frost.png", frost, frost, frost)
    # red: where the frost is thick; green: its torn rim
    write(folder / "which.png", which, speck, which)
    record.write_text(json.dumps({"height_cm": heights, "size_cm": {k: v[0] for k, v in surfaces.PICTURES.items()}}, indent=1))


if __name__ == "__main__":
    main()
