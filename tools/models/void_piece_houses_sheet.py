"""All houses of the town on one sheet, and a street of six of them as the game's plan sets houses down.

    blender --background --factory-startup --python void_piece_houses_sheet.py -- <folder of the pictures> [samples=48] [views=tiles,row,near]
    python void_piece_houses_sheet.py <folder> <sheet.jpg>
"""

from __future__ import annotations

import json
import pathlib
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_houses as houses  # noqa: E402

TILE = (950, 760)
#: The street: which piece, its plot's first cell of 4 m, how many cells back it stands, how far it is turned (degrees) and moved (cm): at most 6 and 60, as `FTownAttempt::BuildHouses` does.
STREET = (("house_1", 0, 2, -2, 20), ("house_4", 3, 2, 4, -30), ("house_3", 5, 3, -3, 25), ("house_7", 7, 2, 2, -20), ("house_5", 10, 2, -5, 10), ("house_8", 12, 3, 3, -15))
BESIDE = (("heap_1", 4.95, 30, 8), ("heap_3", 9.9, 60, 70), ("heap_2", 12.0, 10, 20))


def scene(folder, samples=48, views=("tiles", "row", "near")):
    import blender_kit as kit
    import void_piece_house_sheet as one
    import void_piece_house as light
    import void_town as town
    import void_town_looks as looks
    import void_town_parts as parts

    bpy = kit.bpy
    kit.fresh_scene()
    kit.use_graphics_card(samples)
    bpy.context.scene.render.threads_mode, bpy.context.scene.render.threads = "FIXED", 4
    look, all_looks, told, made = one.wears(folder), looks.all_looks(), {}, {}
    for name in houses.CATALOGUE:
        corners, faces, tone, laid = houses.piece(name)
        thing = town.fast_mesh(name, corners, faces, look, light.SHARP, tone=tone, void=np.zeros(len(corners)))
        thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", (laid / light.atlas.SIZE).astype(np.float32).ravel())
        told[name], made[name] = 2 * len(faces), thing
        thing.hide_render = True
    (folder / "houses.json").write_text(json.dumps(told, indent=1))
    before = set(bpy.data.objects)
    town.wanderer((0, 0), 2.6, all_looks, False)
    figure = [o for o in set(bpy.data.objects) - before]

    def put(thing, x, y, turn, z=0.0):
        new = bpy.data.objects.new(thing.name, thing.data)
        new.matrix_world = kit.Matrix.Translation((x, y, z)) @ kit.Matrix.Rotation(np.radians(turn), 4, "Z") @ (thing.matrix_world if thing in figure else kit.Matrix())
        bpy.context.scene.collection.objects.link(new)

    def level(at, wide, deep):
        c = np.array([(-wide, -deep, 0), (wide, -deep, 0), (wide, deep, 0), (-wide, deep, 0)], float) + (*at, -1.5)
        town.fast_mesh("level", c, [(0, 1, 2, 3)], all_looks["earth"], 0, tone=np.full(4, 0.5), void=np.zeros(4))

    far = 20000.0
    for k, name in enumerate(houses.CATALOGUE):
        x = k * 4000.0
        level((x, far), 1999, 2500)
        put(made[name], x, far, 32)
        for part in figure:
            put(part, x - (520 if name not in (*houses.HEAPS, *houses.LOW) else 330), far - (430 if name not in (*houses.HEAPS, *houses.LOW) else 380), 0)
    # THE STREET: the plots' front line is y = 0, the paving lies before it.
    level((2800, 0), 6000, 3500)
    rng = np.random.default_rng(6)
    paving = parts.Heap()
    cells = parts.rows(rng, (-470, 470), (-500, 6100))
    from field import noise
    parts.paving(paving, "sett", rng, cells, lambda q: np.c_[q[:, 1], q[:, 0] - 480], lambda p: noise(np.c_[p, 0 * p[:, :1]], 290, 41) + 0.45 * noise(np.c_[p, 0 * p[:, :1]], 85, 42) + 0.25 * rng.random(len(p)) < 0.62, around=12)
    c, q, tone = paving.all()
    town.fast_mesh("sett", c, q, all_looks["sett"], 48, tone=tone, void=np.zeros(len(c)))
    for name, cell, deep, turn, move in STREET:
        across = houses.CELLS[name][0]
        put(made[name], (cell + across / 2) * 400 + move, deep * 200 + move / 2, turn)
    for name, cell, y, turn in BESIDE:
        put(made[name], cell * 400, y, turn)
    for part in figure:
        put(part, 1750, -430, 0)
        put(part, 4200, -430, 0)
        part.hide_render = True
    town.light(SimpleNamespace(focus=np.array((2800.0, 0.0))), False)
    shots = [(name, (k * 4000.0, far, 120), 900, TILE) for k, name in enumerate(houses.CATALOGUE)] if "tiles" in views else []
    shots += [("row", (2800, 120, 0), 2850, (1900, 720))] if "row" in views else []
    shots += [("near", (1750, -330, 90), 800, (1280, 720))] if "near" in views else []
    for name, at, distance, size in shots:
        kit.game_camera(distance, at)
        bpy.context.scene.camera.data.clip_end = 90000
        kit.picture(folder / f"s1_{name}.png", size)
        print("PICTURE", name, flush=True)


def sheet(folder, out):
    from PIL import Image, ImageDraw, ImageFont

    told, font = json.loads((folder / "houses.json").read_text()), ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 20)
    w, h = 475, 380
    whole = Image.new("RGB", (1900, 4 * h + 720 + 720), (16, 16, 18))
    draw = ImageDraw.Draw(whole)

    def lay(p, at, word):
        whole.paste(p, at)
        draw.text((at[0] + 8, at[1] + 5), word, (255, 255, 255), font, stroke_width=2, stroke_fill=(0, 0, 0))

    for k, name in enumerate(houses.CATALOGUE):
        tile = Image.open(folder / f"s1_{name}.png").convert("RGB").resize((w, h), Image.LANCZOS)
        # THE LAST SIX stand in one row: the same scale, the sides cut off.
        at = (k % 4 * w, k // 4 * h) if k < 12 else ((k - 12) * 317, 3 * h)
        lay(tile if k < 12 else tile.crop((40, 0, 355, h)), at, f"{name}: {told[name]:,}")
    lay(Image.open(folder / "s1_row.png").convert("RGB"), (0, 4 * h), "six in a row, from far: " + ", ".join(row[0] for row in STREET))
    lay(Image.open(folder / "s1_near.png").convert("RGB").crop((0, 0, 1240, 720)), (0, 4 * h + 720), "the same street from the game's camera")
    lay(Image.open("C:/ws1_shots/void_town_1_street.png").convert("RGB").resize((1280, 720), Image.LANCZOS).crop((0, 0, 655, 720)), (1245, 4 * h + 720), "approved picture 1, same scale")
    whole.save(out, quality=88)
    print("SHEET", out, whole.size)


if __name__ == "__main__":
    if "--" in sys.argv:
        where, *more = sys.argv[sys.argv.index("--") + 1 :]
        options = dict(x.split("=", 1) for x in more)
        scene(pathlib.Path(where), int(options.get("samples", 48)), options.get("views", "tiles,row,near").split(","))
    else:
        sheet(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
