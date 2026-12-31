"""Draws the neck of a face's colour picture to the body's colour of the same tone.

    python tools/player_face_neck.py <the work folder's looks folder>          # every face and tone of its skins.json, in place

It runs with the system's Python (it needs Pillow and numpy, which the editor's Python has not), AFTER `tools/metahuman_bodies.py
--looks skins` has drawn each face in every tone and BEFORE `tools/generate_player_looks.py` brings the pictures in.

WHY. Epic's tool draws a face's colour picture for a tone, and gives the head's and the body's material the same six numbers of
that tone. The picture's lower third is the neck, down to the shoulders' tops, and on Epic's men it is yellower than the cheeks
above it and than the body below it: on a man without a collar the throat and the shoulders' slope were olive beside a pink brown
chest (the owner's coordinator, 2026-12-31, on every man of the sliders' film). The women's pictures hardly have it.

WHAT IT DOES. Below the chin (NECK_FROM of the picture's height) the picture's colour AS A WHOLE is drawn to the body's, over a
soft edge as wide as a hand (NECK_SOFT): each pixel is multiplied by what its surroundings (a blur BLUR of the picture wide) lack
of the body's colour, so pores and folds stay and the hue and brightness under them become the body's. THE BODY'S COLOUR is the
tone's own: the three numbers `rbias`, `gbias`, `bbias` are its skin's colour, linear and of 255 (as sRGB they are the cheeks'
colour of the picture Epic's tool draws: 171/116/95 against 165..169/111..115/91..93 for the third tone, measured 2026-12-31; a
measurement, not something Epic's documents say). The lowest rows Epic's material covers with the chest's picture anyway.

DOING IT TWICE CHANGES HARDLY ANYTHING MORE: a neck that has the body's colour is multiplied by about one (a pixel moved by at
most 9 of 255 the second time, on three faces in four tones, 2026-12-31).
"""
from __future__ import annotations

import json
import pathlib
import sys

#: Where the neck begins in a face's picture, as a part of its height (the chin's lower edge lies at about 0.68), and over how much
#: of the height the change comes in: a hand's width on the neck.
NECK_FROM, NECK_SOFT = 0.68, 0.10
#: How wide the surroundings of a pixel are, as a part of the picture's width.
BLUR = 0.04
BIAS = ("rbias", "gbias", "bbias")


def as_srgb(linear: float) -> float:
    """A linear value of 0..1 as the picture holds it, 0..255."""
    linear = min(max(linear, 0.0), 1.0)
    return 255.0 * (12.92 * linear if linear <= 0.0031308 else 1.055 * linear ** (1 / 2.4) - 0.055)


def bodys_colour(tone: dict, first: dict) -> tuple:
    """The body's colour of a tone as a picture holds it. A tone of `skins.json` holds the numbers that differ from the first's."""
    return tuple(as_srgb(float(tone["head"].get(value, first["head"][value])) / 255.0) for value in BIAS)


def how_much(high: int):
    """For each row of a picture `high` rows high, how much of the body's colour it takes: 0 above the chin, 1 on the neck."""
    import numpy as np

    along = np.clip((np.arange(high) / high - NECK_FROM) / NECK_SOFT, 0.0, 1.0)
    return along * along * (3.0 - 2.0 * along)


def drawn(picture, colour: tuple):
    """`picture` (Pillow, RGB or RGBA) with its neck drawn to `colour`; what else it holds stays."""
    import numpy as np
    from PIL import Image, ImageFilter

    seen = picture.convert("RGB")
    around = np.asarray(seen.filter(ImageFilter.GaussianBlur(BLUR * seen.width)), float)
    lacks = np.asarray(colour, float)[None, None, :] / np.maximum(around, 1.0)
    much = how_much(seen.height)[:, None, None]
    made = Image.fromarray(np.clip(np.asarray(seen, float) * (1.0 + much * (lacks - 1.0)), 0.0, 255.0).round().astype("uint8"))
    if picture.mode == "RGBA":
        made.putalpha(picture.getchannel("A"))
    return made


def main(words: list[str]) -> int:
    from PIL import Image

    if len(words) != 1 or not (pathlib.Path(words[0]) / "skins.json").is_file():
        print(__doc__)
        return 2
    folder = pathlib.Path(words[0])
    skins, count = json.loads((folder / "skins.json").read_text(encoding="utf-8")), 0
    for face, here in skins.items():
        first = next(one for one in here["tones"].values() if one["first"])
        for name, tone in here["tones"].items():
            file = folder / "skins" / tone["file"]
            with Image.open(file) as picture:
                made = drawn(picture, bodys_colour(tone, first))
            made.save(file)
            count += 1
            print(f"{face} {name}: the neck drawn to {[round(one) for one in bodys_colour(tone, first)]}")
    print(f"{count} pictures of {len(skins)} faces.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
