"""Draw the clips that `tools/generate_player_movements.py` made as figures of lines, the pack's above and ours below.

    python tools/draw_player_movements.py <the folder the pictures go into, outside the repository>

It reads `game/Saved/PlayerMovements/readings.json` and needs no Unreal. One picture for each clip: nine moments from left to right,
seen from the side and from above. The right arm is red, the left arm blue; the moment nearest to the strike has a dark ground.

IT SHOWS WHETHER A MOVEMENT CAME OVER, not how it looks in the game: a figure of lines has no weapon and no body.
"""
from __future__ import annotations

import json
import pathlib
import sys

from PIL import Image, ImageDraw

READINGS = pathlib.Path(__file__).resolve().parents[1] / "game" / "Saved" / "PlayerMovements" / "readings.json"
#: Our own clips, which `tools/generate_own_movements.py` made.
OWN = READINGS.with_name("own.json")
#: Which bones a line joins, and its colour.
LINES = [("pelvis", "spine_01", "white"), ("spine_01", "spine_03", "white"), ("spine_03", "neck_01", "white"),
         ("neck_01", "head", "white")]
for _side, _arm, _leg in (("r", "#ff5040", "#ffb070"), ("l", "#50a0ff", "#90d0c0")):
    LINES += [("neck_01", f"clavicle_{_side}", _arm), (f"clavicle_{_side}", f"upperarm_{_side}", _arm),
              (f"upperarm_{_side}", f"lowerarm_{_side}", _arm), (f"lowerarm_{_side}", f"hand_{_side}", _arm),
              ("pelvis", f"thigh_{_side}", _leg), (f"thigh_{_side}", f"calf_{_side}", _leg),
              (f"calf_{_side}", f"foot_{_side}", _leg), (f"foot_{_side}", f"ball_{_side}", _leg)]
CELL, PIXELS_PER_CM = 230, 0.95


def spot(where, middle, view):
    """Where a bone is in its cell. Side: forward to the right, up is up. Above: forward to the right."""
    x, y, z = where
    across = CELL / 2 + (y - middle[1]) * PIXELS_PER_CM
    down = CELL - 20 - z * PIXELS_PER_CM if view == "side" else CELL / 2 + (x - middle[0]) * PIXELS_PER_CM
    return across, down


def picture(name, reading):
    rows = [(who, view) for view in ("side", "above") for who in ("pack", "ours") if who == "ours" or "packs" in reading]
    count = len(reading["ours"]["bones"]["pelvis"])
    image = Image.new("RGB", (CELL * count, CELL * len(rows) + 24), "#404040")
    pen = ImageDraw.Draw(image)
    says = "no strike" if reading["strike"] is None else f"strikes at {reading['strike']:.2f} s"
    pen.text((6, 6), f"{name}: {reading['ours']['seconds']:.2f} s, {says}. "
                     "Rows: " + ", ".join(f"{who} from {'the side' if view == 'side' else view}" for who, view in rows) + ".", fill="white")
    near = -1 if reading["strike"] is None else round(reading["strike"] / reading["ours"]["seconds"] * (count - 1))
    for row, (who, view) in enumerate(rows):
        bones = reading["packs" if who == "pack" else "ours"]["bones"]
        for column in range(count):
            left, top = column * CELL, 24 + row * CELL
            pen.rectangle((left, top, left + CELL - 2, top + CELL - 2), fill="#101010" if column == near else "#303030")
            middle = bones["pelvis"][column]
            for first, second, colour in LINES:
                if first in bones and second in bones:
                    a, b = (spot(bones[bone][column], middle, view) for bone in (first, second))
                    pen.line((left + a[0], top + a[1], left + b[0], top + b[1]), fill=colour, width=3)
    return image


def main(words):
    if len(words) != 1:
        raise SystemExit(__doc__)
    folder = pathlib.Path(words[0])
    folder.mkdir(parents=True, exist_ok=True)
    readings = json.loads(READINGS.read_text(encoding="utf-8")) if READINGS.is_file() else {}
    if OWN.is_file():
        for name, clip in json.loads(OWN.read_text(encoding="utf-8")).items():
            readings[name] = {"strike": clip["strike"], "ours": {"seconds": clip["seconds"], "bones": clip["bones"]}}
    for name, reading in readings.items():
        picture(name, reading).save(folder / f"{name}.png")
    print(f"{len(readings)} pictures in {folder}")


if __name__ == "__main__":
    main(sys.argv[1:])
