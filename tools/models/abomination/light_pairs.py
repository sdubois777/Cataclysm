"""python light_pairs.py <fine prefix> <light prefix> <out folder>   the fine giant and the light one side by side.

Writes pair_game.jpg (the fight's camera: both enlarged above, both whole below), pair_front.jpg, pair_back.jpg,
pair_zoom.jpg and pair_head.jpg where both pictures exist, and prints how bright and what colour each body is in the
fight's picture (the middle values of the part of the picture the body covers).
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

BODY = (940, 250, 1620, 770)                       # where the giant stands in the fight's picture of 2560 x 1080


def named(picture, text):
    draw = ImageDraw.Draw(picture)
    try:
        font = ImageFont.truetype("arial.ttf", 34)
    except OSError:
        font = ImageFont.load_default()
    draw.rectangle((0, 0, 24 + 19 * len(text), 50), fill=(0, 0, 0))
    draw.text((12, 6), text, fill=(255, 255, 255), font=font)
    return picture


def main():
    fine, light, out = sys.argv[1:4]
    out = Path(out)
    for view in ("game", "front", "back", "zoom", "head"):
        a, b = Path(f"{fine}{view}.png"), Path(f"{light}{view}.png")
        if not (a.exists() and b.exists()):
            continue
        a, b = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
        if view == "game":
            sheet = Image.new("RGB", (2720, 1040 + 574))
            for k, (p, name) in enumerate(((a, "fine, 6.08 million triangles"), (b, "light"))):
                sheet.paste(named(p.crop(BODY).resize((1360, 1040), Image.LANCZOS), name), (k * 1360, 0))
                sheet.paste(p.resize((1360, 574), Image.LANCZOS), (k * 1360, 1040))
            for name, p in (("fine", a), ("light", b)):
                part = np.asarray(p.crop(BODY)).astype(float)
                floor = np.median(np.asarray(p.crop((200, 250, 800, 770))).reshape(-1, 3), 0)
                print(f"{name}: middle of the body's part {np.median(part.reshape(-1, 3), 0).round(1)}, mean {part.reshape(-1, 3).mean(0).round(1)}, brightest tenth from {np.quantile(part.mean(2), .9):.0f}, darkest tenth to {np.quantile(part.mean(2), .1):.0f}; floor {floor.round(0)}")
        else:
            sheet = Image.new("RGB", (2400, 1200))
            sheet.paste(named(a, "fine"), (0, 0))
            sheet.paste(named(b, "light"), (1200, 0))
        sheet.save(out / f"pair_{view}.jpg", quality=90)
        print("written", out / f"pair_{view}.jpg")


if __name__ == "__main__":
    main()
