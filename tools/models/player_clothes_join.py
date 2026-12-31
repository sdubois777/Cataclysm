"""Lays the grey pictures of `player_clothes_sheet.py` on one sheet: python tools/models/player_clothes_join.py <out.jpg> <columns> <picture>=<words> ..."""

import sys

from PIL import Image, ImageDraw, ImageFont


def main(out, columns, *pairs):
    font = ImageFont.truetype("arial.ttf", 22)
    cells = [(Image.open(path).convert("RGB"), words) for path, words in (p.split("=", 1) for p in pairs)]
    wide, high = max(i.width for i, _ in cells), max(i.height for i, _ in cells) + 30
    rows = -(-len(cells) // int(columns))
    sheet = Image.new("RGB", (wide * int(columns), high * rows), (40, 42, 45))
    draw = ImageDraw.Draw(sheet)
    for k, (picture, words) in enumerate(cells):
        x, y = k % int(columns) * wide, k // int(columns) * high
        sheet.paste(picture, (x, y + 30))
        draw.text((x + 8, y + 3), words, fill=(230, 230, 230), font=font)
    sheet.save(out, quality=90)


main(*sys.argv[1:])
