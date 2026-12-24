"""Cut the pictures of Death's signs into one card for each: the same body without the sign, with it, and that once enlarged.

    python tools/death_sign_cards.py <a folder that model_look_shots.py filled> [--floor today]

A card has one row for each body the sign is shown on, and four pictures in a row: the place before anything is shown, the sign as it comes, the sign
in full, these three as large as they are in the game at 1920 by 1080, and the third enlarged two and a half times.

TWO SETS COME OUT, in `<folder>/cards`: `named` for whoever knows the list, and `unnamed` with the same cards under numbers in no order, for somebody
who is asked what they see and what they think has happened. `unnamed/key.txt` says which is which: DO NOT SHOW IT TO THEM.
"""
from __future__ import annotations

import argparse
import pathlib
import random
import sys

from model_look_shots import KINDS, boxes, file_at
from PIL import Image, ImageDraw

LARGER = 2.5
#: So large is what is cut out, or larger where the sign itself is.
SIDE = 230
#: Each sign: when it comes and when it is there in full, in seconds of the scene, and the places the game names for it.
CARDS = {
    "bones": (0.6, 1.2, ("bones_pale", "bones_dark")),
    "bones before a warning": (0.6, 1.2, ("bones_dissolved",)),
    "rime": (2.3, 3.2, ("rime_pale", "rime_dark")),
    "rime to the ankles": (2.3, 3.2, ("rime_ankles",)),
    "linen": (4.8, 5.6, ("linen_pale", "linen_dark")),
    "rot": (7.0, 7.8, ("rot_pale", "rot_dark")),
    "poison": (9.5, 10.2, ("poison_pale", "poison_dark")),
    "blood": (12.0, 12.7, ("blood_pale", "blood_dark")),
    "breath": (14.2, 14.4, ("breath_pale", "breath_dark")),
    "grave": (15.2, 16.0, ("grave",)),
    "burst": (15.1, 15.3, ("burst",)),
    "soul half out": (17.3, 18.2, ("soul_out_pale", "soul_out_dark")),
    "soul": (19.5, 19.8, ("soul_pale", "soul_dark")),
    "chain and hook": (21.0, 21.6, ("chain_pale",)),
    "rope and hook": (21.0, 21.6, ("rope_dark",)),
    "cloth that drops": (22.9, 23.2, ("cloth_drops",)),
    "cloth that rises": (22.9, 23.2, ("cloth_rises",)),
}
BEFORE = KINDS["Death"].before


def square(box: tuple[int, int, int, int], size: tuple[int, int]) -> tuple[int, int, int, int]:
    """Round the middle of the box, as large as it and at least `SIDE`, inside the picture."""
    side = min(max(box[2] - box[0], box[3] - box[1], SIDE), *size)
    left = min(max((box[0] + box[2] - side) // 2, 0), size[0] - side)
    top = min(max((box[1] + box[3] - side) // 2, 0), size[1] - side)
    return left, top, left + side, top + side


def card(folder: pathlib.Path, floor: str, where: dict, comes: float, full: float, places: tuple[str, ...]) -> Image.Image:
    rows = []
    for place in places:
        pictures = [Image.open(file_at(folder, floor, at)).convert("RGB") for at in (BEFORE, comes, full)]
        cut = square(where[floor, place], pictures[0].size)
        parts = [one.crop(cut) for one in pictures]
        side = round(parts[0].width * LARGER)
        row = Image.new("RGB", (3 * (parts[0].width + 6) + side, side), "black")
        for at, one in enumerate(parts):
            row.paste(one, (at * (one.width + 6), (side - one.height) // 2))
        row.paste(parts[2].resize((side, side), Image.Resampling.LANCZOS), (3 * (parts[0].width + 6), 0))
        rows.append(row)
    whole = Image.new("RGB", (max(row.width for row in rows), sum(row.height + 6 for row in rows) - 6), "black")
    top = 0
    for row in rows:
        whole.paste(row, (0, top))
        top += row.height + 6
    return whole


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--floor", default="today")
    asked = parser.parse_args(argv)
    where = boxes((asked.folder / "looks.log").read_text(encoding="utf-8", errors="replace"))
    lost = sorted({place for *_, places in CARDS.values() for place in places if (asked.floor, place) not in where})
    if lost:
        print(f"The game did not say where these stand: {lost}")
        return 1
    made = {name: card(asked.folder, asked.floor, where, *of) for name, of in CARDS.items()}
    named, unnamed = (asked.folder / "cards" / kind for kind in ("named", "unnamed"))
    for folder in (named, unnamed):
        folder.mkdir(parents=True, exist_ok=True)
    order = sorted(made)
    random.Random(7).shuffle(order)
    for number, name in enumerate(order, 1):
        made[name].save(unnamed / f"{number:02d}.png")
        told = Image.new("RGB", (made[name].width, made[name].height + 30), "black")
        told.paste(made[name], (0, 30))
        ImageDraw.Draw(told).text((8, 8), f"{name} ({asked.floor} floor): without it, as it comes, in full, enlarged", fill="white")
        told.save(named / f"{name.replace(' ', '_')}.png")
    (unnamed / "key.txt").write_text("".join(f"{number:02d} {name}\n" for number, name in enumerate(order, 1)), encoding="utf-8")
    print(f"{len(made)} cards in {asked.folder / 'cards'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
