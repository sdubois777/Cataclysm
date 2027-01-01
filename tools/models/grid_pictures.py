"""The upright pictures of weapons, each in the shape of the cells it takes in the bag.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/grid_pictures.py --
    B <folder with the models> <out> [row names]        one `Up_<row name>.png` for each, 96 dots a cell, with a transparent ground

THE MODELS, THE LAMPS AND THE WAY FROM LIGHT TO PICTURE ARE `weapon_models.py items`'s, so a weapon looks the same in the bag and at the merchant.
Only the pose differs: point up. A weapon that is square in the bag (a fist weapon, a whip) keeps its square picture and gets none here.
`tools/inventory_pictures.py grid` makes the game's pictures of them.
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

DOTS = 96                           # for each cell; the game's picture is made smaller from it


def upright(folder, out, name, wide, high_cells):
    import blender_kit as kit
    import bpy
    import weapon_models

    kit.fresh_scene()
    kit.use_graphics_card(128)
    scene = bpy.context.scene
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "ACES 1.3"
    thing = weapon_models.worn(folder, name)
    low, high = weapon_models.span(thing)
    at = np.array([v.co for v in thing.data.vertices]) - (low + high) / 2
    shape = wide / high_cells
    # A THIN THING LEANS AWAY with its far end until it fills its cells' width, so that its head or hilt is large enough to be known
    lean = math.acos(np.clip((high[0] - low[0]) / (high[2] - low[2]) / (0.85 * shape), 0.72, 1.0))
    pose = np.array(((1, 0, 0), (0, math.cos(lean), math.sin(lean)), (0, -math.sin(lean), math.cos(lean))))
    if "Shield" in name:            # it stands, a little turned, so that its curve shows
        side = math.radians(-24)
        pose = np.array(((math.cos(side), -math.sin(side), 0), (math.sin(side), math.cos(side), 0), (0, 0, 1)))
    at = at @ pose.T
    far = 2.3 * (high[2] - low[2])
    size = far / (far + at[:, 1])                                 # as the lens sees it
    x, z = at[:, 0] * size, at[:, 2] * size
    half = 0.5 * max(np.ptp(z), np.ptp(x) / shape) / 0.95         # half the picture's height
    shift = ((x.min() + x.max()) / 2, (z.min() + z.max()) / 2)
    k = half / 50.0
    thing.data.vertices.foreach_set("co", at.astype(np.float32).ravel())
    thing.data.update()
    kit.background((0.30, 0.33, 0.40), 0.5)
    kit.lamp((-70 * k, -90 * k, 95 * k), (0, 0, 0), 55 * k, 60 * k * k, (1.0, 0.80, 0.55))
    kit.lamp((95 * k, 40 * k, -40 * k), (0, 0, 0), 60 * k, 42 * k * k, (0.50, 0.66, 1.0))
    kit.lamp((0, -160 * k, 10 * k), (0, 0, 0), 120 * k, 26 * k * k, (1.0, 0.92, 0.82))
    # BARE METAL SHOWS WHAT STANDS OPPOSITE: the pale sheet of `weapon_models.items`, where the eye sees it in the flat of the blade
    flat = pose @ np.array((0.0, -1.0, 0.0))
    seen = 2 * -flat[1] * flat - np.array((0.0, -1.0, 0.0)) + np.array((-0.16, 0.0, 0.10))
    kit.lamp(tuple(170 * k * seen / np.linalg.norm(seen)), (0, 0, 0), 95 * k, 22 * k * k, (1.0, 0.93, 0.84))
    view = kit.camera((0, -far, 0), (0, 0, 0), 2 * math.degrees(math.atan(half / far)))
    view.data.sensor_fit = "VERTICAL"
    view.data.angle_y = 2 * math.atan(half / far)
    view.data.shift_x, view.data.shift_y = shift[0] / (2 * half), shift[1] / (2 * half)
    scene.render.image_settings.color_mode = "RGBA"
    kit.picture(out / f"Up_{name}.png", (DOTS * wide, DOTS * high_cells), look="None")
    print("UPRIGHT", name, flush=True)


def main():
    import item_pictures

    folder, out, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder, out = pathlib.Path(folder).resolve(), pathlib.Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    rows = item_pictures.rows()
    for name in names or [file.stem for file in sorted(folder.glob("Weapon_*.fbx")) if file.stem in rows]:
        wide, high = int(rows[name]["CellsWide"]), int(rows[name]["CellsHigh"])
        if wide != high:
            upright(folder, out, name, wide, high)


if __name__ == "__main__":
    main()
