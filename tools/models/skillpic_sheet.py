"""The sheet for the project owner, and the checks on it: the pictures large, and the same on a bar as large as the game draws it.

    python tools/models/skillpic_sheet.py <folder with the pictures> <the sheet's file>

The bar's measures are those of `CataclysmSkillBar.h` and `CataclysmHUD.cpp`: boxes of 56 dots with 8 between them at 1080 lines, 1.333 times that at
1440, a dark edge of 2, the key in the top 30 percent, a dark sweep from the top while the skill waits with the seconds in the middle, the name
in up to two lines under the box. 2560x1080 has the boxes of 1920x1080, because the shorter side of the screen decides.
"""

from __future__ import annotations

import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

BARS = {
    "Dagger": (("emberpierce", "Emberpierce", "RMB"), ("echo", "Echo", "Q"), ("slipstream", "Slipstream", "W"), ("conflagration", "Conflagration", "E"), ("everywhere_at_once", "Everywhere at Once", "R"), ("ashwalk", "Ashwalk", "Space")),
    "Warhammer": (("molten_crush", "Molten Crush", "RMB"), ("upthrust", "Upthrust", "Q"), ("groundbreaker", "Groundbreaker", "W"), ("pall_of_ending", "Pall of Ending", "E"), ("break_the_world", "Break the World", "R"), ("crater", "Crater", "Space")),
}
FONTS = ("C:/Program Files/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/Roboto-Regular.ttf", "C:/Windows/Fonts/segoeui.ttf")
#: Which box waits in the bar that shows waiting: how long still, and of how long.
WAITING = {0: (0.9, 1.2), 3: (0, 1), 4: (8.4, 12.0), 5: (2.1, 3.8)}


def font(size):
    for path in FONTS:
        if pathlib.Path(path).exists():
            return ImageFont.truetype(path, round(size))
    return ImageFont.load_default(size)


def fitted(draw, text, high, wide):
    size = high
    while size > 5 and (draw.textlength(text, font(size)) > wide or font(size).getbbox("0")[3] - font(size).getbbox("0")[1] > high * 0.86):
        size -= 0.5
    return font(size)


def written(draw, at, text, letters, ink=(255, 255, 255), anchor="mm"):
    draw.text((at[0] + 1, at[1] + 1), text, (0, 0, 0), letters, anchor)
    draw.text(at, text, ink, letters, anchor)


def bar(folder, boxes, scale, waiting=False, grey=False):
    """One skill bar on the grey stone colour of a dungeon floor."""
    size, gap, edge = round(56 * scale), round(8 * scale), 2
    wide, high = len(boxes) * size + (len(boxes) - 1) * gap + 24, size + round(46 * scale)
    out = Image.new("RGBA", (wide, high), (58, 55, 52, 255))
    draw = ImageDraw.Draw(out)
    for k, (file, name, key) in enumerate(boxes):
        x, y = 12 + k * (size + gap), 8
        draw.rectangle((x - edge, y - edge, x + size + edge - 1, y + size + edge - 1), (10, 11, 14, 255))
        out.paste(Image.open(folder / f"{file}.png").convert("RGB").resize((size, size), Image.LANCZOS), (x, y))
        left, whole = WAITING.get(k, (0, 1)) if waiting else (0, 1)
        if left:
            sweep = Image.new("RGBA", (size, round(size * left / whole)), (10, 12, 16, 200))
            out.alpha_composite(sweep, (x, y))
            draw = ImageDraw.Draw(out)
            written(draw, (x + size / 2, y + size / 2), f"{left:.1f}", fitted(draw, "99.9", size * 0.4, size - 4))
        written(draw, (x + size / 2, y + 2 + size * 0.14), key, fitted(draw, "Space", size * 0.28, size - 4))
        lines, letters = [], fitted(draw, "Pyroclasm", 15 * scale, size + gap - 4)
        for word in name.split():
            if lines and draw.textlength(f"{lines[-1]} {word}", letters) <= size + gap - 4:
                lines[-1] += f" {word}"
            else:
                lines.append(word)
        for n, line in enumerate(lines[:3]):
            small = letters if draw.textlength(line, letters) <= size + gap - 2 else fitted(draw, line, 15 * scale, size + gap - 2)
            written(draw, (x + size / 2, y + size + (10 + 12 * n) * scale), line, small)
    return out.convert("L").convert("RGB") if grey else out.convert("RGB")


def sheet(folder, path):
    folder = pathlib.Path(folder)
    out = Image.new("RGB", (1720, 1310), (30, 31, 35))
    draw = ImageDraw.Draw(out)
    title, small = font(26), font(17)
    y = 16
    for weapon, boxes in BARS.items():
        aura = boxes[3][1]
        draw.text((20, y), f"Demonic {weapon}, and the aura {aura}", (235, 230, 222), title)
        y += 38
        for k, (file, name, _) in enumerate(boxes):
            out.paste(Image.open(folder / f"{file}.png").convert("RGB"), (20 + k * 282, y))
            draw.text((20 + k * 282 + 128, y + 268), name, (225, 220, 212), font(19), "mm")
        y += 300
    draw.text((20, y), "As large as the game draws them (this sheet at 100 percent)", (235, 230, 222), title)
    y += 40
    rows = (("1920x1080 and 2560x1080: 56 dots", 1.0, False, False), ("The same while three skills wait", 1.0, True, False), ("The same in grey", 1.0, False, True))
    for k, (words, scale, waiting, grey) in enumerate(rows):
        x = 20 + k * 562
        draw.text((x, y), words, (190, 186, 180), small)
        for n, boxes in enumerate(BARS.values()):
            out.paste(bar(folder, boxes, scale, waiting, grey), (x, y + 26 + n * 116))
    y += 268
    draw.text((20, y), "2560x1440: 75 dots", (190, 186, 180), small)
    for n, boxes in enumerate(BARS.values()):
        out.paste(bar(folder, boxes, 4 / 3), (20 + n * 562, y + 26))
    draw.text((1144, y), "At 48 dots, without words", (190, 186, 180), small)
    for n, boxes in enumerate(BARS.values()):
        for k, (file, _, _) in enumerate(boxes):
            out.paste(Image.open(folder / f"{file}.png").convert("RGB").resize((48, 48), Image.LANCZOS), (1144 + k * 56, y + 30 + n * 56))
    out.save(path, optimize=True)


if __name__ == "__main__":
    sheet(*sys.argv[1:3])
