"""The first set on the six bodies as one sheet, joined from the pictures `player_set_sheet.py` took of each body's folder.

    python tools/models/player_set_bodies.py sheet <work> <the sheet to write>

One row of six figures from the front, one from behind, one from the game's camera (8 m, sixty degrees down, at twice the
game's size); below them the lean woman and the heavy man from the side, four near looks of one body, and the table
`player_set_bodies.py fit` measured: skin through a plate, the gap at each rim, the largest stretch of a plate, triangles.
Needs PIL, so it runs with the ordinary Python. The pictures show MetaHuman bodies: the sheet stays out of the repository.
"""

from __future__ import annotations

import json
import pathlib
import re

BUILDS = ("ManLean", "ManAthletic", "ManHeavy", "WomanLean", "WomanAthletic", "WomanHeavy")
SIDES, NEAR = ("WomanLean", "ManHeavy"), "ManAthletic"
CELL = (432, 640)                              # one figure's place in the sheet, points
FIGURE = (0.10, 0.145, 0.90, 0.855)            # where the figure stands in a picture from 2.5 m, as shares of it
LOOKS = (("helm", "the horn: one ring pattern to its tip, in its collar"), ("look_1", "neck, front: mail under the plate's edge"),
         ("look_2", "neck, back: mail to the backplate"), ("look_3", "the lame's end under the cup: plain iron"))


def font(size: int):
    from PIL import ImageFont

    try:
        return ImageFont.truetype("arial.ttf", size)
    except OSError:
        return ImageFont.load_default()


def figure(path: pathlib.Path, game: bool = False):
    from PIL import Image

    seen = Image.open(path).convert("RGB")
    wide, tall = seen.size
    if game:                                   # the game's picture is larger than the cell: its middle, unscaled
        left, top = (wide - CELL[0]) // 2, (tall - CELL[1]) // 2
        return seen.crop((left, top, left + CELL[0], top + CELL[1]))
    return seen.crop((round(FIGURE[0] * wide), round(FIGURE[1] * tall), round(FIGURE[2] * wide), round(FIGURE[3] * tall))).resize(CELL, Image.LANCZOS)


HEAD = ("body", "through\na plate", "through\nmail", "neck rim\ncm", "armhole\ncm", "waist rim\ncm", "wrist rim\ncm",
        "largest\nstretch", "smith:\nplates", "largest\ngrowth", "triangles\nthe set", "triangles\ndressed")


def rows(work: pathlib.Path) -> tuple:
    """The table: one row a body, as words; and under it what the rows do not say."""
    table, worst = [], ("", 0.0, 0.0)
    for build in BUILDS:
        said = json.loads((work / build / "fit.json").read_text())
        log = work / build / "render.log"
        dressed = re.search(r"dressed (\d+)", log.read_text(errors="replace")) if log.exists() else None
        grown = max((work_[0] for work_ in said["forge"].values()), default=1.0)
        if said["stretch"] >= worst[1]:
            worst = (f"{said['stretched most']} on {build}", said["stretch"], max(worst[2], said["bend"]))
        table.append((build, str(said["through"]), str(said["under mail"]), *(f"{low:.1f} - {high:.1f}" for low, high in said["rims"].values()),
                      f"{100 * said['stretch']:.1f} %", str(len(said["forge"])), f"{100 * (grown - 1):.1f} %", f"{said['triangles']:,}",
                      f"{int(dressed.group(1)):,}" if dressed else "?"))
    notes = ("Through: points of the skin that stand out through a plate, or through mail, at rest.",
             f"Largest stretch: {worst[0]}; the three directions of a plate differ by {100 * worst[1]:.1f} % at most (allowed: 12 %).",
             f"No plate is bent: after scaling, the largest distance left to its master is {worst[2]:.2f} cm (the helm's neck lames,",
             "which were made longer at the throat for all six).",
             "A rim's gap is from its nearest corner to its furthest; the brief asks 0.5 to 3 cm.",
             "Skin through mail: body points under which the mail net lies; the cloth there is pressed under the mail.",
             "Smith: plates he moved off the skin, and the most he enlarged one. Every net has the same points on all six.",
             "Dressed: the set, the plain clothes and the body's own faces that stay (the head's alone are about 22,000).")
    return table, notes


WHOLE = (("front", "front"), ("side", "side"), ("back", "back"), ("quarter", "three quarters"))
NEAR_HEAD = (("head_front", "front"), ("head_side", "side"), ("head_back", "back"), ("head_quarter", "three quarters"))


def helm(work: pathlib.Path, out: pathlib.Path, measures: dict, shown) -> pathlib.Path:
    """Helm and collar in plain grey, judged on the whole figure first. For each body in `shown`: a row of whole figures
    (front, side, back, three quarters, the game's camera) and a row of head and shoulders (the same four, and the side
    view with the head drawn through the helm). Then every measured body from the side at the head's size, and the table."""
    from PIL import Image, ImageDraw

    cell, near, label = (380, 640), (470, 470), 30
    builds = list(measures)
    small = (5 * near[0]) // len(builds)
    wide = max(4 * cell[0] + 492, 5 * near[0])
    band = label + cell[1] + label + near[1]
    page = Image.new("RGB", (wide, len(shown) * band + label + small + 30 + 27 * 12 + 60), (18, 18, 18))
    draw = ImageDraw.Draw(page)
    for row, build in enumerate(shown):
        top = row * band
        for column, (view, words) in enumerate(WHOLE):
            whole = Image.open(work / build / f"grey_{view}.png").convert("RGB")
            whole = whole.crop((round(0.22 * whole.width), round(0.14 * whole.height), round(0.78 * whole.width), round(0.86 * whole.height)))
            page.paste(whole.resize(cell, Image.LANCZOS), (column * cell[0], top + label))
            draw.text((column * cell[0] + 8, top + 6), f"{build}: {words}", fill=(225, 225, 225), font=font(16))
        game = Image.open(work / build / "grey_game.png").convert("RGB")
        game = game.crop((round(0.15 * game.width), round(0.3 * game.height), round(0.85 * game.width), round(0.95 * game.height)))
        game = game.resize((round(game.width * cell[1] / game.height), cell[1]), Image.LANCZOS)
        page.paste(game, (4 * cell[0], top + label))
        draw.text((4 * cell[0] + 8, top + 6), f"{build}: the game's camera, 8 m", fill=(225, 225, 225), font=font(16))
        top += label + cell[1]
        pictures = [Image.open(work / build / f"grey_{view}.png").convert("RGB") for view, _ in NEAR_HEAD]
        pictures.append(Image.blend(pictures[1], Image.open(work / build / "grey_head_bare.png").convert("RGB"), 0.6))
        for column, picture in enumerate(pictures):
            page.paste(picture.crop((130, 40, 670, 580)).resize(near, Image.LANCZOS), (column * near[0], top + label))
            words = NEAR_HEAD[column][1] if column < len(NEAR_HEAD) else "side, the head drawn through helm and collar"
            draw.text((column * near[0] + 8, top + 6), f"{build}: {words}", fill=(225, 225, 225), font=font(16))
    top = len(shown) * band
    for column, build in enumerate(builds):
        side = Image.open(work / build / "grey_head_side.png").convert("RGB").crop((150, 30, 650, 530))
        page.paste(side.resize((small, small), Image.LANCZOS), (column * small, top + label))
        draw.text((column * small + 8, top + 6), f"{build}: side", fill=(225, 225, 225), font=font(16))
    top += label + small + 16
    lines = [("cm", *builds, "ordered")]
    for words, value, ordered in (
            ("skin through a plate, points", lambda one: one["through"], "0"),
            ("helm / head at the temples (with ears)", lambda one: f"{one['widths']['temples'][0]} / {one['widths']['temples'][1]}", "accepted"),
            ("helm / head at the chin", lambda one: f"{one['widths']['chin'][0]} / {one['widths']['chin'][1]}", "13 to 14 on ManAthletic"),
            ("sight's middle / the eyes' height", lambda one: f"{0.5 * (one['sight'][0] + one['sight'][1]):.1f} / {one['eyes']}", "within 0.5"),
            ("comb over the brow / the crown / at the nape", lambda one: " / ".join(str(part) for part in one["comb"]), "2.5 / 4 / nothing"),
            ("comb's foot / its top edge, wide", lambda one: " / ".join(str(part) for part in one["comb wide"]), "1.5 / 0.6"),
            ("comb's top over the horns' roots / their top", lambda one: " / ".join(str(part) for part in one["comb over the horns"]), "lower than the roots (*)"),
            ("back plates / the seam's height under the eyes", lambda one: f"{one['back plates']} / {one['seam under the eyes']}", "2 or 3 / the ears' height"),
            ("collar: furthest from the body", lambda one: one["collar off the body"], "at most 3"),
            ("tail: furthest from the body", lambda one: one["tail off the body"], "follows the neck"),
            ("triangles: helm / collar / the set", lambda one: f"{one['triangles']['helm']} / {one['triangles']['collar']} / {one['set']}", "60,000 dressed")):
        lines.append((words, *[str(value(measures[build])) for build in builds], ordered))
    lefts = [12] + [400 + 250 * n for n in range(len(builds) + 1)]
    for line, row in enumerate(lines):
        for n, words in enumerate(row):
            draw.text((lefts[n], top + 27 * line), words, fill=(235, 200, 120) if line == 0 else (225, 225, 225), font=font(15))
    notes = ("(*) A comb 4 cm over the crown cannot be lower than the horns' roots, which lie 4.4 cm under the crown: it is 4 cm as ordered. Plain grey, no ornament, the visor's pivots left out.",
             "Helm and collar are made to each head's own measure, with the same points on all six. WomanHeavy's body file changed at 20:51 and is measured anew.")
    for line, words in enumerate(notes):
        draw.text((lefts[0], top + 27 * len(lines) + 8 + 22 * line), words, fill=(190, 190, 190), font=font(14))
    out.parent.mkdir(parents=True, exist_ok=True)
    page.save(out, quality=90)
    return out


def join(work: pathlib.Path, out: pathlib.Path) -> pathlib.Path:
    from PIL import Image, ImageDraw

    wide, label = CELL[0] * len(BUILDS), 34
    low = 2 * 400 + 2 * label                  # the lowest band: sides, near looks, the table
    page = Image.new("RGB", (wide, 3 * (CELL[1] + label) + max(low, CELL[1] + label)), (18, 18, 18))
    draw = ImageDraw.Draw(page)
    for row, (view, words) in enumerate((("front", "from the front, 2.5 m"), ("back", "from behind, 2.5 m"), ("game_towards", "the game's camera, 8 m, twice its size"))):
        top = row * (CELL[1] + label)
        for column, build in enumerate(BUILDS):
            page.paste(figure(work / build / f"set_{view}.png", view.startswith("game")), (column * CELL[0], top + label))
            draw.text((column * CELL[0] + 8, top + 6), f"{build}: {words}", fill=(225, 225, 225), font=font(17))
    top = 3 * (CELL[1] + label)
    for column, build in enumerate(SIDES):
        page.paste(figure(work / build / "set_side.png"), (column * CELL[0], top + label))
        draw.text((column * CELL[0] + 8, top + 6), f"{build}: from the side, 2.5 m", fill=(225, 225, 225), font=font(17))
    left = len(SIDES) * CELL[0]
    for n, (name, words) in enumerate(LOOKS):
        path = work / NEAR / f"set_{name}.png"
        at = (left + (n % 2) * 400, top + (n // 2) * (400 + label))
        if path.exists():
            page.paste(Image.open(path).convert("RGB").resize((400, 400), Image.LANCZOS), (at[0], at[1] + label))
        draw.text((at[0] + 6, at[1] + 8), f"{NEAR}: {words}"[:58], fill=(225, 225, 225), font=font(13))
    left += 800 + 14
    table, notes = rows(work)
    widths = [112] + [(wide - left - 112) // (len(HEAD) - 1)] * (len(HEAD) - 1)
    for n, name in enumerate(HEAD):
        draw.multiline_text((left + sum(widths[:n]), top + 10), name, fill=(235, 200, 120), font=font(13), spacing=2)
    for line, row in enumerate(table):
        for n, words in enumerate(row):
            draw.text((left + sum(widths[:n]), top + 56 + 30 * line), words, fill=(225, 225, 225), font=font(14))
    for line, words in enumerate(notes):
        draw.text((left, top + 56 + 30 * len(table) + 24 + 24 * line), words, fill=(190, 190, 190), font=font(14))
    out.parent.mkdir(parents=True, exist_ok=True)
    page.save(out, quality=90)
    return out
