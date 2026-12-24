"""One sheet for a group of things: what `object_models.py look` rendered, put together with a grey copy, for a person to judge.

    python object_sheet.py <folder of pictures> <sheet.png or .jpg> <title> <thing>[=<words>] [<thing> ...] [--owner]
    python object_sheet.py <folder of pictures> <sheet.jpg> <title> <thing>:<state>[=<words>] [...] --phone

For each thing: its states from the game's camera on the dark and on the light floor, both again in grey, and each state from near.
With `--owner` the sheet is for the project's owner: each state large from near, then all of them from the game's camera on the dark floor over the whole width.
With `--phone` each `<thing>:<state>` is one row to be read on a phone: that state from near, and beside it the same one as the player sees it.
"""

from __future__ import annotations

import json
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont, ImageOps

WIDE, PHONE, GAP, INK, GROUND = 2400, 1500, 14, (225, 222, 215), (22, 22, 24)


def written(size):
    try:
        return ImageFont.truetype("arial.ttf", size)
    except OSError:
        return ImageFont.load_default(size)


def row(pictures, words):
    """Pictures side by side over the sheet's whole width, each with its words above it."""
    each = (WIDE - GAP * (len(pictures) + 1)) // len(pictures)
    small = [p.resize((each, round(p.height * each / p.width)), Image.LANCZOS) for p in pictures]
    out = Image.new("RGB", (WIDE, max(p.height for p in small) + 40), GROUND)
    draw = ImageDraw.Draw(out)
    for k, (one, word) in enumerate(zip(small, words, strict=True)):
        out.paste(one, (GAP + k * (each + GAP), 34))
        draw.text((GAP + k * (each + GAP), 6), word, INK, written(21))
    return out


def rows_of(folder, thing):
    dark, light = (Image.open(folder / f"{thing}_game_{floor}.png").convert("RGB") for floor in ("dark", "light"))
    near = sorted(folder.glob(f"{thing}_near_*.png"), key=lambda p: p.stat().st_mtime)
    yield row([dark, light], [f"{thing}: from the game's camera, 8 m away, dark floor", "light floor"])
    yield row([ImageOps.grayscale(p).convert("RGB") for p in (dark, light)], ["the same in grey", "the same in grey"])
    yield row([Image.open(p).convert("RGB") for p in near], [p.stem.split("_near_")[1] for p in near])


def owners_rows(folder, thing):
    thing, _, words = thing.partition("=")
    words = words or thing
    near = [Image.open(p).convert("RGB") for p in sorted(folder.glob(f"{thing}_near_*.png"), key=lambda p: p.stat().st_mtime)]
    states = [p.stem.split("_near_")[1] for p in sorted(folder.glob(f"{thing}_near_*.png"), key=lambda p: p.stat().st_mtime)]
    yield row(near, [f"{words}: {state}" for state in states])
    seen = Image.open(folder / f"{thing}_game_dark.png").convert("RGB")
    # ONLY THE PART WITH THINGS IN IT, so that they are as large as the sheet allows.
    yield row([seen.crop((round(0.03 * seen.width), round(0.10 * seen.height), round(0.97 * seen.width), round(0.90 * seen.height)))], ["the same as the player sees it, 8 m away"])


#: The picture from the game's camera is so many times as wide as one centimetre on the floor in its middle.
ONE_CM = 1 / 1610


def phone_row(folder, one):
    """One state, twice: from near and cut out of the row that stands before the game's camera."""
    one, _, words = one.partition("=")
    thing, state = one.split(":")
    states, apart = json.loads((folder / f"{thing}_game.json").read_text(encoding="utf-8"))
    near, seen = Image.open(folder / f"{thing}_near_{state}.png").convert("RGB"), Image.open(folder / f"{thing}_game_dark.png").convert("RGB")
    middle = 0.5 + (states.index(state) - (len(states) - 1) / 2) * apart * ONE_CM - 0.02
    half, high = 0.155, 0.155 * seen.width / near.width * near.height
    top = 0.50 * seen.height - high
    seen = seen.crop((round((middle - half) * seen.width), round(top), round((middle + half) * seen.width), round(top + 2 * high)))
    each = (PHONE - 3 * GAP) // 2
    out = Image.new("RGB", (PHONE, 64 + round(each * near.height / near.width) + GAP), GROUND)
    ImageDraw.Draw(out).text((GAP, 14), words or f"{thing}: {state}", INK, written(38))
    for k, picture in enumerate((near, seen)):
        out.paste(picture.resize((each, round(each * near.height / near.width)), Image.LANCZOS), (GAP + k * (each + GAP), 64))
    return out


def main():
    how = next((a for a in sys.argv if a in ("--owner", "--phone")), None)
    folder, target, title, *things = [a for a in sys.argv[1:] if a != how]
    wide = PHONE if how == "--phone" else WIDE
    head = Image.new("RGB", (wide, 74 if how == "--phone" else 62), GROUND)
    ImageDraw.Draw(head).text((GAP, 14), title, INK, written(44 if how == "--phone" else 30))
    if how == "--phone":
        rows = [head] + [phone_row(pathlib.Path(folder), one) for one in things]
    else:
        rows = [head] + [one for thing in things for one in (owners_rows if how else rows_of)(pathlib.Path(folder), thing)]
    sheet = Image.new("RGB", (wide, sum(r.height for r in rows)), GROUND)
    y = 0
    for one in rows:
        sheet.paste(one, (0, y))
        y += one.height
    sheet.save(target, quality=93)
    print("wrote", target, sheet.size)


if __name__ == "__main__":
    main()
