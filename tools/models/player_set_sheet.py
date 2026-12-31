"""The player's whole plate set with its ornament, in colour and in the game's light, as pictures.

    python tools/models/cuirass_ornament.py <folder>          (the breast's and the back's pictures; no Blender)
    python tools/models/set_ornament.py <folder>              (every other piece's pictures; no Blender)
    python blender_slot.py --background --factory-startup --python tools/models/player_set_sheet.py -- <folder> [views ...]
    python tools/models/player_set_sheet.py <folder> <the sheet to write>                              (joins them)

The folder lies outside the repository and holds `places.json` (`player_cuirass_sheet.py -- <folder> places`). Without
names every view of the sheet is photographed: front, left side and back from 2.5 m; helm, left shoulder and hand near;
the game's camera at 8 m with the figure turned four ways, and once at 5 m. The light is the dungeon's
(`player_cuirass_sheet.game_light`). A name of the form `x,y,z,x,y,z,degrees,points` is a camera of one's own, for looking;
a ninth number is where the sun's light goes (45 without it: onto the front, from the body's right).

    python tools/models/player_set_sheet.py looks <the sheet to write> <columns> <picture>=<words> ...       (any pictures as one sheet)

THE SHEET OF WHOLE FIGURES (`men`): for each named body one row: front, side and back, the game's camera towards and
away at twice the game's size, head and shoulders near, a hand from the front over the helm and collar from behind;
under them what was measured in the game's picture: the share of gold and the brightness of gold, iron and floor
(`measured`). `size=0.778` makes the near views as high as the game's picture at twice its size.

    python blender_slot.py --background --factory-startup --python tools/models/player_set_sheet.py -- <work>/<Build> front side back bust hand_front nape game_towards game_away game_mask game_mask_away size=0.778 game=2
    python tools/models/player_set_sheet.py men <work> <the sheet to write> <Build> ...
"""

from __future__ import annotations

import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import dungeon_light  # noqa: E402
import gear_stage  # noqa: E402
import player_armour_sheet  # noqa: E402
import player_cuirass_sheet as cuirass_sheet  # noqa: E402
from cuirass_ornament import CREST  # noqa: E402

TURNS = {"towards": 0.0, "left": 90.0, "away": 180.0, "right": 270.0}      # which way the figure looks, seen from the game's camera


def views(m) -> dict:
    """name: (the camera's place, what it looks at, degrees wide, points, where the sun's light goes or None for the near light)."""
    tall, middle = m["tall"], 0.5 * m["tall"] + 4.0
    head = np.array((0.0, 0.5 * (m["head_low"][1] + m["head_high"][1]), m["head_high"][2] - 9.0))
    shoulder, wrist = np.asarray(m["shoulder"]), np.asarray(m["wrist"])
    hand = wrist + 0.45 * (np.asarray(m["finger_tip"]) - wrist)
    return {
        "front": ((0, -250, middle + 10), (0, 0, middle), 40.0, (900, 1500), 45.0),
        "side": ((250, 0, middle + 10), (0, 0, middle), 40.0, (900, 1500), 135.0),
        "back": ((0, 250, middle + 10), (0, 0, middle), 40.0, (900, 1500), 215.0),
        "helm": (head + (-38, -62, 34), head + (0, 0, -2), 28.0, (1500, 1500), 45.0),
        "helm_front": (head + (0, -105, 6), head + (0, 0, -1), 28.0, (1500, 1500), 45.0),
        "shoulder": (shoulder + (48, -52, 50), shoulder + (2, 0, 1), 30.0, (1500, 1500), 45.0),        # from the front left, above
        "hand": (hand + (36, 20, 14), hand + (0, 0, 3), 30.0, (1500, 1500), 250.0),                    # onto the back of the hand
        "top": ((0, -1, tall + 150), (0, 0, tall - 30), 30.0, (1000, 1000), 45.0),
        "bust": ((-34, -150, m["shoulder_top"] + 16), (0, 0, m["shoulder_top"] + 9), 30.0, (1500, 1500), 45.0),      # head and shoulders, near
        "hand_front": ((hand[0] - 6, -120, hand[2] + 4), hand, 14.0, (900, 900), 45.0),                               # the left hand as the front view sees it
        "nape": ((34, 150, m["shoulder_top"] + 24), (0, 0, m["shoulder_top"] + 11), 30.0, (900, 600), 215.0),         # helm and collar from behind, near
    }


def game_view(aim, distance: float, turn: float):
    """The game's camera, sixty degrees down, with the figure turned: the camera and the sun go round it instead."""
    import blender_kit as kit

    angle = math.radians(turn)
    back = np.array((math.sin(angle) * math.cos(math.radians(60)), -math.cos(angle) * math.cos(math.radians(60)), math.sin(math.radians(60)))) * distance
    kit.camera(np.array((0.0, 0.0, 90.0)) + back, (0, 0, 90))
    aim(dungeon_light.SUN_YAW - turn)


def main() -> None:
    import blender_kit as kit

    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder, wanted = pathlib.Path(arguments[0]), [word for word in arguments[1:] if "=" not in word]
    scale = {word.split("=")[0]: float(word.split("=")[1]) for word in arguments[1:] if "=" in word}      # size=0.7: smaller pictures; game=2: the game's twice as large
    kit.fresh_scene()
    kit.use_graphics_card(samples=64)
    m = player_armour_sheet.build("male", folder)
    stage = gear_stage.OLD if scale.pop("stage", 1.0) == 0.0 else None       # stage=0: the stage as it was until 2026-12-31, to lay old beside new
    word = "old_" if stage else ""
    aim = cuirass_sheet.game_light(stage=stage)
    cuirass_sheet.dress(folder, CREST)
    known = views(m)
    import bpy
    from mathutils import Vector

    data = bpy.data.lights.new("key", "SUN")                 # the inventory's key light: from the upper left, in front
    data.color, data.angle = (1.0, 0.95, 0.88), math.radians(14.0)
    key = bpy.data.objects.new("key", data)
    bpy.context.scene.collection.objects.link(key)
    key.rotation_euler = Vector((0.5, 0.72, -0.48)).to_track_quat("-Z", "Y").to_euler()
    for name in wanted or [*known, *(f"game_{turn}" for turn in TURNS), "game_5m"]:
        if name.startswith("game"):
            near = name == "game_5m"
            game_view(aim, 500.0 if near else 800.0, TURNS.get(name.split("_")[-1], 0.0))
            data.energy = 0.0
            if name.startswith("game_mask"):                # the figure alone on nothing, to count its points; the last views of a run
                import bpy

                bpy.data.objects["floor"].hide_render = bpy.context.scene.render.film_transparent = True
                bpy.context.scene.render.image_settings.color_mode = "RGBA"
            kit.picture(folder / f"set_{word}{name}.png", (round(1920 * scale.get("game", 1.0)), round(1080 * scale.get("game", 1.0))), part=(0.355, 0.17, 0.645, 0.87) if near else (0.40, 0.28, 0.60, 0.82))
            continue
        if name in known:
            place, at, wide, size, sun = known[name]
            size = (round(size[0] * scale.get("size", 1.0)), round(size[1] * scale.get("size", 1.0)))
        else:
            numbers = [float(word) for word in name.split(",")]
            place, at, wide, size, sun = numbers[0:3], numbers[3:6], numbers[6], (int(numbers[7]), int(numbers[7])), (numbers[8] if len(numbers) > 8 else 45.0)
            name = f"look_{len([word for word in wanted[:wanted.index(name) + 1] if word not in known and not word.startswith('game')])}"
        aim(sun)
        data.energy = 0.8 * max((stage or {"sun": gear_stage.SUN})["sun"]) if name in ("front", "helm_front", "bust", "hand_front") else 0.0
        kit.camera(place, at, wide)
        kit.picture(folder / f"set_{word}{name}.png", size)
        print("LOOK", name, folder / f"set_{word}{name}.png")


def gold_share(folder) -> float:
    """How much of the dressed figure is gold from the game's camera at 8 m, the figure towards it: the gold is read by
    its colour in the picture (yellow, and not as dark as leather), the figure from the same view on nothing; the figure's
    outermost points are not read, where its colour is mixed with the floor's. An estimate by colour."""
    from PIL import Image

    seen = np.asarray(Image.open(folder / "set_game_towards.png").convert("RGB"), dtype=float)
    figure = np.asarray(Image.open(folder / "set_game_mask.png").convert("RGBA"))[..., 3] > 127
    red, green, blue = seen[..., 0], seen[..., 1], seen[..., 2]
    inner = figure.copy()
    for axis in (0, 1):
        for step in (1, -1):
            inner &= np.roll(figure, step, axis)
    gold = inner & (red > 55) & (green > 0.6 * red) & (green < 0.92 * red) & (blue < 0.72 * red)
    return float(gold.sum() / figure.sum())


def measured(folder, turn: str = "towards", word: str = "") -> dict:
    """What the game's camera shows of the dressed figure at 8 m, in numbers read off the picture (`set_game_<turn>.png`
    and the figure alone, `set_game_mask[_away].png`): the share of the figure that is gold, the gold's mean colour and
    brightness, the iron's brightness and the floor's in the sun, all of 255 as the screen shows them. BRIGHTNESS IS A
    POINT'S BRIGHTEST COLOUR: by that the floor in the sun reads the 72 the light is set to (`player_cuirass_sheet`),
    and the wanted 95 to 150 of gold and 30 to 60 of iron are stated beside that 72. Gold and iron are told by their
    colour, as `gold_share` does: gold is yellow and not as dark as leather, iron has no colour of its own and is not
    black; the figure's outermost points are left out. An estimate by colour: iron in deep shade, mail and leather
    are neither, and the figure is the whole dressed person, clothes and boots as well."""
    from PIL import Image

    seen = np.asarray(Image.open(folder / f"set_{word}game_{turn}.png").convert("RGB"), dtype=float)        # `word` "old_": the stage as it was
    figure = np.asarray(Image.open(folder / (f"set_{word}game_mask.png" if turn == "towards" else f"set_{word}game_mask_{turn}.png")).convert("RGBA"))[..., 3] > 127
    red, green, blue = seen[..., 0], seen[..., 1], seen[..., 2]
    bright = seen.max(axis=-1)
    inner = figure.copy()
    for axis in (0, 1):
        for step in (1, -1):
            inner &= np.roll(figure, step, axis)
    gold = inner & (red > 55) & (green > 0.6 * red) & (green < 0.92 * red) & (blue < 0.72 * red)
    iron = inner & ~gold & (bright - seen.min(axis=-1) < 0.14 * bright + 5.0) & (bright > 16.0)
    return {"gold share": float(gold.sum() / figure.sum()), "iron share": float(iron.sum() / figure.sum()),
            "gold colour": [round(float(seen[gold][:, k].mean())) for k in range(3)] if gold.any() else [0, 0, 0],
            "gold": float(bright[gold].mean()) if gold.any() else 0.0, "gold lit": float(np.percentile(bright[gold], 75)) if gold.any() else 0.0,
            "iron": float(bright[iron].mean()) if iron.any() else 0.0, "floor": float(np.median(bright[~figure]))}


#: the coordinator, 2026-12-30 22:19: trousers and boots "are to be told in every picture's line 'not yet made'"
NOT_YET_MADE = "trousers, boots: stand-ins, not yet made"


def men(work, out, builds) -> None:
    """The sheet of whole figures: one row a body (see the module's first lines), and under each row what `measured` read.
    The game's two pictures are shown as they were made; every near view is brought to their height."""
    import json

    from PIL import Image, ImageDraw, ImageFont

    font, small = ImageFont.truetype("arial.ttf", 30), ImageFont.truetype("arial.ttf", 27)
    columns = (("front", "front, 2.5 m"), ("side", "left side"), ("back", "back"), ("game_towards", "the game's camera, 8 m, 60° down, twice its size"),
               ("game_away", "the same, walking away"), ("bust", "head and shoulders, near"))
    label, notes, top = 46, 176, 0
    rows = []
    for build in builds:
        folder = work / build
        views = {name: Image.open(folder / f"set_{name}.png").convert("RGB") for name in (*(name for name, _ in columns), "hand_front", "nape")}
        tall = views["game_towards"].height
        for name, view in views.items():
            if not name.startswith("game") and name not in ("hand_front", "nape") and view.height != tall:
                views[name] = view.resize((round(view.width * tall / view.height), tall), Image.LANCZOS)
        last = round(0.6 * tall)                                                  # the last column: the hand over the nape
        views["hand_front"] = views["hand_front"].resize((last, last), Image.LANCZOS)
        views["nape"] = views["nape"].resize((last, tall - last), Image.LANCZOS)
        rows.append((build, folder, views, tall, last))
    wide = max(sum(views[name].width for name, _ in columns) + last for _, _, views, _, last in rows)
    page = Image.new("RGB", (wide, sum(tall + label + notes for _, _, _, tall, _ in rows)), (24, 22, 20))
    pen = ImageDraw.Draw(page)
    for build, folder, views, tall, last in rows:
        x = 0
        for n, (name, words) in enumerate(columns):
            page.paste(views[name], (x, top + label))
            pen.text((x + 12, top + 6), f"{build}: {words}" if n == 0 else words, (235, 225, 205), font)
            if name in ("front", "side", "back") and not (folder / "widths.json").exists():      # a figure without the legs' pieces says what its legs are
                pen.text((x + 12, top + label + tall - 40), NOT_YET_MADE, (190, 182, 165), small)
            x += views[name].width
        page.paste(views["hand_front"], (x, top + label))
        page.paste(views["nape"], (x, top + label + last))
        pen.text((x + 12, top + 6), "left hand from the front; helm and collar from behind", (235, 225, 205), font)
        fit = json.loads((folder / "fit.json").read_text()) if (folder / "fit.json").exists() else {}
        lines = []
        for turn in ("towards", "away"):
            said = measured(folder, turn)
            lines.append(f"The game's camera, {turn}: gold is {100 * said['gold share']:.0f} % of the whole dressed figure, bright iron {100 * said['iron share']:.0f} %.   "
                         f"Brightness of 255 (a point's brightest colour): gold {said['gold']:.0f} on average, {said['gold lit']:.0f} and more on its lit quarter, "
                         f"mean colour {tuple(said['gold colour'])};  iron {said['iron']:.0f};  the floor in the sun {said['floor']:.0f}.")
        lines.append("Wanted: gold 15 to 25 % of what is seen; beside a floor of 72: gold 95 to 150, iron 30 to 60.   Gold and iron are told by their colour in the picture: an estimate."
                     + (f"   Skin through a plate, hidden skin too: {fit['through']} points.   Triangles of the set: {fit['triangles']:,}." if fit else ""))
        for n, words in enumerate(lines):
            pen.text((12, top + label + tall + 12 + 38 * n), words, (235, 225, 205) if n < 2 else (190, 182, 165), small)
        top += tall + label + notes
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    page.save(out, quality=90)
    print("SHEET", out, page.size)


def join(folder, out) -> None:
    """The sheet to show: the three near views, the figure from three sides, and the game's camera five times."""
    from PIL import Image, ImageDraw, ImageFont

    def view(name):
        return Image.open(folder / f"set_{name}.png").convert("RGB")

    font = ImageFont.truetype("arial.ttf", 34)
    page = Image.new("RGB", (4500, 3000), (24, 22, 20))
    pen = ImageDraw.Draw(page)
    for n, (name, words) in enumerate((("helm", "helm"), ("shoulder", "left shoulder"), ("hand", "left hand"))):
        page.paste(view(name), (1500 * n, 0))
        pen.text((1500 * n + 20, 14), words, (235, 225, 205), font)
    for n, (name, words) in enumerate((("front", "front, 2.5 m"), ("side", "left side"), ("back", "back"))):
        page.paste(view(name), (900 * n, 1500))
        pen.text((900 * n + 20, 1514), words, (235, 225, 205), font)
    for n, turn in enumerate(TURNS):
        page.paste(view(f"game_{turn}"), (2740 + 440 * n, 1560))
        pen.text((2740 + 440 * n, 1515), f"8 m, {turn}", (235, 225, 205), font)
    page.paste(view("game_5m"), (2740, 2230))
    pen.text((2740, 2185), "5 m", (235, 225, 205), font)
    near = view("game_towards").crop((72, 215, 312, 455))
    page.paste(near.resize((756, 756), Image.LANCZOS), (3340, 2230))
    pen.text((3340, 2185), "8 m, enlarged", (235, 225, 205), font)
    pen.text((4120, 2240), f"gold from the\ngame's camera:\n{100 * gold_share(folder):.0f}% of the\nfigure (by colour)", (235, 225, 205), font)
    page.save(out, quality=90)
    print("SHEET", out, f"gold {100 * gold_share(folder):.1f}%")


def join_second(folder, out) -> None:
    """The sheet after the fourth judgement: the helm from the front and near, the hand, the set from three sides, and
    the game's camera towards and away."""
    from PIL import Image, ImageDraw, ImageFont

    font = ImageFont.truetype("arial.ttf", 34)
    page = Image.new("RGB", (4640, 3000), (24, 22, 20))
    pen = ImageDraw.Draw(page)
    for name, words, place, size in (("helm_front", "helm from the front", (0, 0), None), ("helm", "helm near", (1500, 0), None), ("hand", "left hand", (3000, 0), None),
                                     ("front", "front, 2.5 m, the inventory's light", (0, 1500), None), ("side", "left side", (900, 1500), None), ("back", "back", (1800, 1500), None),
                                     ("game_towards", "8 m, towards (twice its size)", (2760, 1560), 2), ("game_away", "8 m, away (twice its size)", (3600, 1560), 2)):
        seen = Image.open(folder / f"set_{name}.png").convert("RGB")
        page.paste(seen.resize((seen.width * size, seen.height * size), Image.LANCZOS) if size else seen, place)
        pen.text((place[0] + 20, place[1] + (14 if not size else -44)), words, (235, 225, 205), font)
    page.save(out, quality=90)
    print("SHEET", out, f"gold {100 * gold_share(folder):.1f}%")


def join_looks(out, columns: int, named) -> None:
    """Any pictures as one sheet, `columns` beside each other, each at the first one's height with its words on it."""
    from PIL import Image, ImageDraw, ImageFont

    seen = [(Image.open(path).convert("RGB"), words) for path, words in named]
    tall = seen[0][0].height
    seen = [(view.resize((view.width * tall // view.height, tall), Image.LANCZOS), words) for view, words in seen]
    rows = [seen[k:k + columns] for k in range(0, len(seen), columns)]
    page = Image.new("RGB", (max(sum(view.width for view, _ in row) for row in rows), tall * len(rows)), (24, 22, 20))
    pen, font = ImageDraw.Draw(page), ImageFont.truetype("arial.ttf", max(18, tall // 34))
    for r, row in enumerate(rows):
        x = 0
        for view, words in row:
            page.paste(view, (x, r * tall))
            pen.text((x + 14, r * tall + 10), words, (235, 225, 205), font)
            x += view.width
    pathlib.Path(out).parent.mkdir(parents=True, exist_ok=True)
    page.save(out, quality=90)
    print("SHEET", out, page.size)


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    elif sys.argv[1:2] == ["looks"]:
        join_looks(sys.argv[2], int(sys.argv[3]), [word.split("=", 1) for word in sys.argv[4:]])
    elif sys.argv[1:2] == ["join_second"]:
        join_second(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
    elif sys.argv[1:2] == ["join"]:
        join(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
    elif sys.argv[1:2] == ["men"]:
        men(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]), sys.argv[4:])
