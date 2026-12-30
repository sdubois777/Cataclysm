"""Joins the drawings of `village_floor.py` into sheets 1600 dots wide. Each drawing is turned over first: see there why.

    python tools/models/village_sheets.py <folder of the drawings> <folder for the sheets> <name of a floor> [another] [plan drawings ...]

One sheet for each floor, `village_<name>.jpg`: the six places the game's camera stands at. And `village_whole.jpg`: every floor from high above, the lit
window, and the plans that are named after the floors.

    python tools/models/village_sheets.py pair <left picture> <its name> <right picture> <its name> <sheet>

Two pictures of the same view beside each other, and below them four parts of both enlarged to the size they were drawn at.
"""

from __future__ import annotations

import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont, ImageOps

PLACES = ("road", "yard", "shed", "graves", "chapel", "border")
WIDE = 1600


def drawing(path, wide):
    picture = ImageOps.mirror(Image.open(path).convert("RGB"))
    return picture.resize((wide, round(picture.height * wide / picture.width)), Image.LANCZOS)


def named(picture, text):
    draw = ImageDraw.Draw(picture)
    font = ImageFont.load_default(size=17)
    draw.rectangle((0, 0, draw.textlength(text, font) + 14, 25), (0, 0, 0))
    draw.text((7, 3), text, (225, 225, 225), font)
    return picture


#: The parts a pair sheet enlarges, as shares of the picture: left, top, right, bottom
PARTS = {"road": (0.34, 0.12, 0.83, 0.62), "graves and fence": (0.0, 0.44, 0.49, 0.94), "house, table, bones": (0.0, 0.0, 0.49, 0.5), "shed and coffins": (0.51, 0.3, 1.0, 0.8)}


def pair(left, left_name, right, right_name, out):
    both = [Image.open(path).convert("RGB") for path in (left, right)]
    both = [picture.resize((WIDE, round(picture.height * WIDE / picture.width)), Image.LANCZOS) for picture in both]
    half, high = WIDE // 2, both[0].height
    rows = [[named(picture.resize((half, high // 2), Image.LANCZOS), name) for picture, name in zip(both, (left_name, right_name), strict=True)]]
    for part, (x0, y0, x1, y1) in PARTS.items():
        box = (round(x0 * WIDE), round(y0 * high), round(x1 * WIDE), round(y1 * high))
        rows.append([named(picture.crop(box).resize((half, round((box[3] - box[1]) * half / (box[2] - box[0]))), Image.LANCZOS), f"{part}: {name}") for picture, name in zip(both, (left_name, right_name), strict=True)])
    sheet = Image.new("RGB", (WIDE, sum(row[0].height + 4 for row in rows)), (16, 18, 20))
    y = 0
    for row in rows:
        for k, picture in enumerate(row):
            sheet.paste(picture, (k * half + 2 * k, y))
        y += row[0].height + 4
    sheet.save(out, quality=90)
    print("sheet", out, sheet.size)


def main():
    if sys.argv[1] == "pair":
        return pair(*sys.argv[2:7])
    folder, out, *names = sys.argv[1:]
    folder, out = pathlib.Path(folder), pathlib.Path(out)
    plans = [pathlib.Path(n) for n in names if n.endswith(".png")]
    floors = [n for n in names if not n.endswith(".png")]
    for floor in floors:
        parts = [named(drawing(folder / f"{floor}_{place}.png", WIDE // 2), f"{floor}: {place}") for place in PLACES]
        high = parts[0].height
        sheet = Image.new("RGB", (WIDE, 3 * high + 4))
        for k, part in enumerate(parts):
            sheet.paste(part, (k % 2 * WIDE // 2, k // 2 * (high + 2)))
        sheet.save(out / f"village_{floor}.jpg", quality=90)
        print("sheet", out / f"village_{floor}.jpg", sheet.size)
    parts = [named(drawing(folder / f"{floor}_whole.png", 520), f"{floor}: the whole floor, not the game's camera") for floor in floors]
    side = [named(drawing(folder / f"{floor}_lit.png", 556), f"{floor}: the one lit window") for floor in floors if (folder / f"{floor}_lit.png").exists()]
    for plan, floor in zip(plans, floors, strict=False):
        picture = Image.open(plan).convert("RGB")
        side.append(named(picture.resize((270, round(picture.height * 270 / picture.width)), Image.LANCZOS), f"{floor}: plan"))
    sheet = Image.new("RGB", (WIDE, max(p.height for p in parts)), (16, 18, 20))
    for k, part in enumerate(parts):
        sheet.paste(part, (k * 522, 0))
    x, y = 522 * len(parts), 0
    for part in side:
        if part.width < 400 and x + part.width > WIDE:
            continue
        sheet.paste(part, (x, y))
        if part.width < 400:
            x += part.width + 4
        else:
            y += part.height + 4
    sheet.save(out / "village_whole.jpg", quality=90)
    print("sheet", out / "village_whole.jpg", sheet.size)


if __name__ == "__main__":
    main()
