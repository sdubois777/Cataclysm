"""One sheet for a group of things: what `object_models.py look` rendered, put together with a grey copy, for a person to judge.

    python object_sheet.py <folder of pictures> <sheet.png or .jpg> <title> <thing>[=<words>] [<thing> ...] [--owner]
    python object_sheet.py <folder of pictures> <sheet.jpg> <title> <thing>:<state>[=<words>] [...] --phone
    python object_sheet.py <folder of pictures> <sheet.jpg> <title> <thing>:<state>=<words> <two more states with words> --screen

For each thing: its states from the game's camera on the dark and on the light floor, both again in grey, each state from near, its form without colours, and what it is made of from 1.5 m.
With `--owner` the sheet is for the project's owner: each state large from near, then all of them from the game's camera on the dark floor over the whole width.
With `--phone` each `<thing>:<state>` is one row to be read on a phone: that state from near, and beside it the same one as the player sees it.
With `--screen` the sheet is one picture of 1920 x 1080 for the owner: the first state large, the other two beside it, below it all of them from the game's camera.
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


def in_play(folder, thing, floor, state=None):
    """The thing before the game's camera: one picture of all its states, or, for a wide thing, one of each state (`state`), cut to where it stands."""
    states, apart = json.loads((folder / f"{thing}_game.json").read_text(encoding="utf-8"))
    if apart:
        return Image.open(folder / f"{thing}_game_{floor}.png").convert("RGB")
    each = [Image.open(folder / f"{thing}_game_{floor}_{one}.png").convert("RGB") for one in ([state] if state else states)]
    if state:
        return each[0]
    each = [p.crop((round(0.18 * p.width), 0, round(0.82 * p.width), p.height)) for p in each]
    out = Image.new("RGB", (sum(p.width for p in each) + GAP * (len(each) - 1), each[0].height), GROUND)
    for k, p in enumerate(each):
        out.paste(p, (k * (p.width + GAP), 0))
    return out


def by_age(folder, name):
    return sorted(folder.glob(name), key=lambda p: p.stat().st_mtime)


def rows_of(folder, thing):
    dark, light = (in_play(folder, thing, floor) for floor in ("dark", "light"))
    near = by_age(folder, f"{thing}_near_*.png")
    # THE GAME'S OWN LIGHT comes first: it decides.
    for one in by_age(folder, f"{thing}_room*.png"):
        words = "without colours" if "_grey" in one.stem else "in colour"
        yield row([Image.open(one).convert("RGB")], [f"{thing}: in the dungeon's light, from the game's camera, 8 m away, {words}"])
    yield row([dark, light], [f"{thing}: from the game's camera, 8 m away, dark floor", "light floor"])
    yield row([ImageOps.grayscale(p).convert("RGB") for p in (dark, light)], ["the same in grey", "the same in grey"])
    yield row([Image.open(p).convert("RGB") for p in near], [p.stem.split("_near_")[1] for p in near])
    # THE FORM ALONE, without its colours; then what it is made of from 1.5 m, in colour and without.
    plain = by_age(folder, f"{thing}_grey_*.png")
    if plain:
        yield row([Image.open(p).convert("RGB") for p in plain], [p.stem.split("_grey_")[1] + ": the form without colours" for p in plain])
    parts = [one for p in by_age(folder, f"{thing}_close[0-9]_*.png") for one in (p, p.with_name(p.name.replace("_close", "_grey")))]
    if parts:
        yield row([Image.open(p).convert("RGB") for p in parts], ["from 1.5 m", "without colours"] * (len(parts) // 2))
    for kind, words in (("five_dark", "from 5 m"), ("five_grey_dark", "from 5 m, without colours")):
        five = by_age(folder, f"{thing}_{kind}_*.png")
        if five:
            yield row([Image.open(p).convert("RGB") for p in five], [f"{p.stem.split(kind + '_')[1]}: {words}" for p in five])
    # EACH PIECE BY ITSELF from 1.5 m, four pictures in a row: in its colours and beside it in grey.
    alone = [one for p in by_age(folder, f"{thing}_piece_*_colour.png") for one in (p, p.with_name(p.name.replace("_colour", "_grey")))]
    for k in range(0, len(alone), 4):
        some = alone[k : k + 4]
        yield row([Image.open(p).convert("RGB") for p in some], [p.stem.split("_piece_")[1].replace("_colour", ": alone from 1.5 m").replace("_grey", ": in grey") for p in some])


def owners_rows(folder, thing):
    thing, _, words = thing.partition("=")
    words = words or thing
    near = [Image.open(p).convert("RGB") for p in sorted(folder.glob(f"{thing}_near_*.png"), key=lambda p: p.stat().st_mtime)]
    states = [p.stem.split("_near_")[1] for p in sorted(folder.glob(f"{thing}_near_*.png"), key=lambda p: p.stat().st_mtime)]
    yield row(near, [f"{words}: {state}" for state in states])
    seen = in_play(folder, thing, "dark")
    # ONLY THE PART WITH THINGS IN IT, so that they are as large as the sheet allows.
    yield row([seen.crop((round(0.03 * seen.width), round(0.10 * seen.height), round(0.97 * seen.width), round(0.90 * seen.height)))], ["the same as the player sees it, 8 m away"])


#: The picture from the game's camera is so many times as wide as one centimetre on the floor in its middle.
ONE_CM = 1 / 1610


def phone_row(folder, one):
    """One state, twice: from near and cut out of the row that stands before the game's camera."""
    one, _, words = one.partition("=")
    thing, state = one.split(":")
    states, apart = json.loads((folder / f"{thing}_game.json").read_text(encoding="utf-8"))
    near, seen = Image.open(folder / f"{thing}_near_{state}.png").convert("RGB"), in_play(folder, thing, "dark", state)
    middle = 0.5 + (states.index(state) - (len(states) - 1) / 2) * apart * ONE_CM - 0.02
    # A THING THAT STANDS ALONE is wide: more of the picture is shown.
    half = 0.155 if apart else 0.30
    high = half * seen.width / near.width * near.height
    top = max(0, 0.50 * seen.height - high)
    seen = seen.crop((round((middle - half) * seen.width), round(top), round((middle + half) * seen.width), round(top + 2 * high)))
    each = (PHONE - 3 * GAP) // 2
    out = Image.new("RGB", (PHONE, 64 + round(each * near.height / near.width) + GAP), GROUND)
    ImageDraw.Draw(out).text((GAP, 14), words or f"{thing}: {state}", INK, written(38))
    for k, picture in enumerate((near, seen)):
        out.paste(picture.resize((each, round(each * near.height / near.width)), Image.LANCZOS), (GAP + k * (each + GAP), 64))
    return out


def fitted(picture, wide, high, words, low=0.5):
    """As much of a picture as the frame's form allows, with words in its lower left corner: its middle, or with `low` 1 its lower part."""
    out = ImageOps.fit(picture, (wide, high), Image.LANCZOS, centering=(0.5, low))
    draw = ImageDraw.Draw(out)
    draw.text((16, high - 44), words, INK, written(28), stroke_width=2, stroke_fill=(0, 0, 0))
    return out


def screen(folder, things):
    """Three states of one thing on 1920 x 1080."""
    named = [one.partition("=")[::2] for one in things]
    thing = named[0][0].split(":")[0]
    near = [Image.open(folder / f"{thing}_near_{one.split(':')[1]}.png").convert("RGB") for one, _ in named]
    out = Image.new("RGB", (1920, 1080), GROUND)
    gap, wide, high = 6, 1190, 694
    small = (1080 - gap) // 2
    out.paste(fitted(near[0], wide, high, named[0][1]), (0, 0))
    for k in (1, 2):
        out.paste(fitted(near[k], 1920 - wide - gap, small, named[k][1]), (wide + gap, (k - 1) * (small + gap)))
    room = folder / f"{thing}_room.png"
    seen = Image.open(room).convert("RGB") if room.is_file() else in_play(folder, thing, "dark")
    out.paste(fitted(seen, wide, 1080 - high - gap, "As the player sees them, 8 m away", 1.0), (0, high + gap))
    return out


def main():
    how = next((a for a in sys.argv if a in ("--owner", "--phone", "--screen")), None)
    folder, target, title, *things = [a for a in sys.argv[1:] if a != how]
    if how == "--screen":
        screen(pathlib.Path(folder), things).save(target, quality=94)
        print("wrote", target)
        return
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
