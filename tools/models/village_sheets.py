"""Joins the drawings of `village_floor.py` into sheets 1600 dots wide. Each drawing is turned over first: see there why.

    python tools/models/village_sheets.py <folder of the drawings> <folder for the sheets> <name of a floor> [another] [plan drawings ...]

One sheet for each floor, `village_<name>.jpg`: the six places the game's camera stands at. And `village_whole.jpg`: every floor from high above, the lit
window, and the plans that are named after the floors.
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


def main():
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
