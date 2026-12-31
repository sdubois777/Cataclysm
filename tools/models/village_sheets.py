"""Joins the drawings of `village_draw.py` into sheets.

    python tools/models/village_sheets.py floors <folder of the drawings> <sheet> <name of a floor> ...

Every named floor from straight above (`<name>_top.png`), three in a row, each with its name: `end_11_1` is the outline "end" of seed 11, floor 1.

    python tools/models/village_sheets.py views <folder of the drawings> <sheet> <name of a floor> [words for each view ...]

The pictures from the game's camera of one floor (`<name>_view_<k>.png`), two in a row, in the order they were chosen.

    python tools/models/village_sheets.py pair <left picture> <its name> <right picture> <its name> <sheet>

Two pictures of the same view beside each other, and below them four parts of both enlarged to the size they were drawn at.

    python tools/models/village_sheets.py judged <sheet> <picture 2> <its .npz> <picture 4> <its .npz> <folder of the drawings> <name of a floor>

The owner's second and fourth picture, and beside them the two views of the floor with the largest share of standing things, holes and
shadows and the two with the smallest, each with its two numbers of `village_measure.py`. It also prints the numbers of every view.
"""

from __future__ import annotations

import pathlib
import statistics
import sys

from PIL import Image, ImageDraw, ImageFont

WIDE = 1600


def drawing(path, wide):
    picture = Image.open(path).convert("RGB")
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


def judged(out, second, second_read, fourth, fourth_read, folder, name):
    import village_measure as vm

    def told(m):
        return f"{100 * m['share']:.0f}% thing, hole or shadow; ground {m['ground']:.0f} of 255, spread {m['spread']:.1f}"

    owners = [(second, vm.both(second, second_read), "the owner's picture 2"), (fourth, vm.both(fourth, fourth_read), "the owner's picture 4")]
    views = sorted(pathlib.Path(folder).glob(f"{name}_view_*.png"), key=lambda path: int(path.stem.rsplit("_", 1)[1]))
    mine = [(path, vm.both(path, path.with_suffix(".npz")), f"view {k + 1}") for k, path in enumerate(views)]
    for _, m, word in owners + mine:
        print(vm.words(word, m))
    order = sorted(mine, key=lambda view: view[1]["share"])
    print(f"of {len(mine)} views: the share's middle {100 * statistics.median(v[1]['share'] for v in mine):.1f}%, least {100 * order[0][1]['share']:.1f}%; the spread's least {min(v[1]['spread'] for v in mine):.1f}")
    rows = [[owners[0], order[-1], order[-2]], [owners[1], order[0], order[1]]]
    high = 540
    sheet = Image.new("RGB", (960 + 2 * 1280 + 8, 2 * high + 4), (16, 18, 20))
    for r, row in enumerate(rows):
        x = 0
        for k, (path, m, word) in enumerate(row):
            picture = Image.open(path).convert("RGB")
            picture = picture.resize((round(picture.width * high / picture.height), high), Image.LANCZOS)
            rank = "" if k == 0 else (" (one of the two fullest)" if r == 0 else " (one of the two emptiest)")
            sheet.paste(named(picture, f"{word}{rank}: {told(m)}"), (x, r * (high + 4)))
            x += picture.width + 4
    sheet.save(out, quality=90)
    print("sheet", out, sheet.size)


def laid_out(pictures, each, out):
    high = max(p.height for p in pictures)
    wide = pictures[0].width
    rows = (len(pictures) + each - 1) // each
    sheet = Image.new("RGB", (each * wide + 4 * (each - 1), rows * high + 4 * (rows - 1)), (16, 18, 20))
    for k, picture in enumerate(pictures):
        sheet.paste(picture, (k % each * (wide + 4), k // each * (high + 4)))
    sheet.save(out, quality=90)
    print("sheet", out, sheet.size)


def main():
    if sys.argv[1] == "pair":
        return pair(*sys.argv[2:7])
    if sys.argv[1] == "judged":
        return judged(*sys.argv[2:9])
    kind, folder, out, *names = sys.argv[1:]
    folder = pathlib.Path(folder)
    if kind == "floors":
        return laid_out([named(drawing(folder / f"{name}_top.png", 800), "{0}, seed {1}, floor {2}: from straight above, not the game's camera".format(*name.split("_"))) for name in names], 3, out)
    name, words = names[0], names[1:]
    views = sorted(folder.glob(f"{name}_view_*.png"), key=lambda path: int(path.stem.rsplit("_", 1)[1]))
    return laid_out([named(drawing(path, 1200), f"{name} view {k + 1}" + (f": {words[k]}" if k < len(words) else "")) for k, path in enumerate(views)], 2, out)


if __name__ == "__main__":
    main()
