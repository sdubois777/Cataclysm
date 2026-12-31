"""The small scene of Death's village in the game, laid beside the drawing's small sheet, row for row.

    python tools/village_small.py <worktree root> <the bake's folder> <a new or empty folder> [--drawn <folder of the drawing's pictures>] [--no-make]

It needs a build and what `tools/models/village_small_bake.py` wrote (pictures, files, `small_scene.json`). It brings those into the
game (`tools/generate_village_small.py`, in one editor without a window), starts the game once on the sandbox with
`Cataclysm.VillageSmall`, which takes a picture of each row from near and one from the player's own camera IN EVERY NIGHT OF THE
LIST (the sum's, a quarter darker, a quarter lighter), and then:

- cuts out of every picture the part the drawing shows (the near picture's middle; of the player's view the drawing's own part);
- lays them beside the drawing's pictures in `<folder>/small_in_the_game_<night>.jpg`: the drawing near, the game near, the drawing
  from the player's distance, the game from the player's distance; and the nights beside each other in `<folder>/nights.jpg`;
- says for every night and row how light and what colour the game's picture is beside the drawing's, for the three colours the
  answer to the small sheet names (lit dry grass, earth, lit frost) what the game shows where they lie, and how light the floor is
  1 m and 2 m from the lantern.

Exit code 0: everything was made, the game ended by itself, every picture is there and no material failed.
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, broken, play

SAID = re.compile(r"VILLAGE SMALL(?: VIEW| NIGHT)?: .*")
#: The player's camera shows so many points a metre across the screen's middle, and so many up it (it looks 60 degrees down)
A_METRE = (160.0, 139.0)
#: The drawing's near picture, and the part of the player's screen its second picture shows: left, bottom, right, top of 1
DRAWN, PART = (870, 605), (0.33, 0.22, 0.67, 0.78)
#: Where on the player's picture a colour of the answer lies: row, part of the cut picture (left, top, right, bottom of 1), its aim
AIMS = {"lit dry grass": ("grass", (0.02, 0.05, 0.22, 0.95), (78, 72, 62)), "earth": ("road", (0.40, 0.05, 0.60, 0.95), (66, 62, 57)),
        "lit frost": ("grass", (0.78, 0.05, 0.98, 0.95), (92, 96, 100))}


def made(root: pathlib.Path, baked: pathlib.Path, folder: pathlib.Path) -> bool:
    """Brings the bake into the game in one editor. True when its list was written anew and no material failed."""
    told = baked / "small_in_game.json"
    told.unlink(missing_ok=True)
    # WHAT AN EARLIER RUN MADE goes first: a material that others still wear cannot be made anew over itself, and a form that is
    # no longer written would stay. It is made again from the bake and is not in git.
    shutil.rmtree(root / "game" / "Content" / "Models" / "Village" / "Small", ignore_errors=True)
    with (folder / "made.txt").open("w", encoding="utf-8") as out:
        done = subprocess.run([sys.executable, str(root / "tools" / "run_editor_python.py"), "--allow-rendering", str(root / "tools" / "generate_village_small.py")],
                              cwd=root, env=os.environ | {"CATACLYSM_VILLAGE_SMALL": str(baked)}, stdout=out, stderr=subprocess.STDOUT, check=False)
    log = root / "game" / "Saved" / "Logs" / "run_editor_python.log"
    if log.is_file():
        shutil.copyfile(log, folder / "made.log")
    text = "".join(path.read_text(encoding="utf-8", errors="replace") for path in (folder / "made.txt", folder / "made.log") if path.is_file())
    wrong = list(dict.fromkeys(line.strip()[:400] for line in re.findall(r"[^\n]*(?:Failed to compile Material|error X\d+|NOT MADE|LogPython: Error)[^\n]*", text)))
    print("\n".join(wrong[:40]))
    print(f"made: exit code {done.returncode}, the list {'is written' if told.is_file() else 'IS NOT WRITTEN'}, {len(wrong)} lines of what went wrong")
    return done.returncode == 0 and told.is_file() and not wrong


def cut(picture, near: bool):
    """The part of the game's picture that the drawing shows, at the drawing's size."""
    from PIL import Image

    wide, high = picture.size
    if near:
        # AS HIGH AS THE DRAWING'S, so its part is the middle.
        across = high * DRAWN[0] / DRAWN[1]
        box = ((wide - across) / 2, 0, (wide + across) / 2, high)
    else:
        box = (PART[0] * wide, (1 - PART[3]) * high, PART[2] * wide, (1 - PART[1]) * high)
    return picture.crop(tuple(round(value) for value in box)).resize(DRAWN, Image.LANCZOS)


def seen(picture, part=(0.0, 0.0, 1.0, 1.0)) -> dict:
    """How light a picture is: its mean, the colour three points in four are darker than, and its darkest twentieth."""
    import numpy as np

    wide, high = picture.size
    points = np.asarray(picture.crop((round(part[0] * wide), round(part[1] * high), round(part[2] * wide), round(part[3] * high))), float).reshape(-1, 3)
    order = np.argsort(points.mean(1))
    lit, dark = points[order[int(0.70 * len(order)) : int(0.80 * len(order))]].mean(0), points[order[int(0.03 * len(order)) : int(0.08 * len(order))]].mean(0)
    return {"mean": points.mean(0), "lit": lit, "dark": dark, "blue": dark[2] / max(dark[0], 1.0)}


def words(found: dict) -> str:
    def colour(value) -> str:
        return f"({value[0]:.0f}, {value[1]:.0f}, {value[2]:.0f})"

    return f"mean {colour(found['mean'])}, three in four darker than {colour(found['lit'])}, darkest twentieth {colour(found['dark'])} with blue {found['blue']:.2f} times its red"


def round_the_lamp(picture) -> list[str]:
    """How light the floor is 1 m and 2 m from the lantern, on the player's whole picture: between the bars' shades and in them."""
    import numpy as np

    points = np.asarray(picture.convert("RGB"), float)
    light = points.sum(2)
    # THE LANTERN is the lightest of the picture: the middle of its lightest points, and its foot a little below that.
    ys, xs = np.nonzero(light >= np.sort(light, axis=None)[-max(40, light.size // 5000)])
    at, said = (float(np.median(xs)), float(np.median(ys)) + 12.0), []
    for metres in (1.0, 2.0):
        found = []
        for angle in np.radians(np.arange(0, 360, 4)):
            x, y = at[0] + metres * A_METRE[0] * np.cos(angle), at[1] - metres * A_METRE[1] * np.sin(angle)
            if 8 <= x < points.shape[1] - 8 and 8 <= y < points.shape[0] - 8:
                found.append(points[int(y) - 6 : int(y) + 7, int(x) - 6 : int(x) + 7].reshape(-1, 3).mean(0))
        if len(found) < 20:
            said.append(f"the floor {metres:.0f} m from the lantern is not in the picture")
            continue
        found = np.array(found)[np.argsort(np.array(found).mean(1))]
        lit, shaded = found[int(0.6 * len(found)) : int(0.9 * len(found))].mean(0), found[int(0.05 * len(found)) : int(0.25 * len(found))].mean(0)
        said.append(f"the floor {metres:.0f} m from the lantern: ({lit[0]:.0f}, {lit[1]:.0f}, {lit[2]:.0f}), on average {lit.mean():.0f} of 255, where it is lightest; "
                    f"({shaded[0]:.0f}, {shaded[1]:.0f}, {shaded[2]:.0f}), on average {shaded.mean():.0f}, where it is darkest")
    return said


def beside(rows: list[str], nights: list[str], folder: pathlib.Path, drawn: pathlib.Path | None) -> None:
    from PIL import Image, ImageDraw, ImageFont

    font, shown, far = ImageFont.load_default(size=17), (640, 445), {}

    def stacked(strips: list, name: str) -> None:
        whole = Image.new("RGB", (strips[0].width, sum(strip.height + 4 for strip in strips)), (16, 18, 20))
        for k, strip in enumerate(strips):
            whole.paste(strip, (0, k * (strip.height + 4)))
        whole.save(folder / name, quality=92)
        print(f"beside the drawing: {folder / name} {whole.size}")

    def strip_of(pictures: list, title: str):
        strip = Image.new("RGB", (len(pictures) * (shown[0] + 4), shown[1] + 26), (16, 18, 20))
        for k, picture in enumerate(pictures):
            if picture:
                strip.paste(picture.resize(shown, Image.LANCZOS), (k * (shown[0] + 4), 26))
        ImageDraw.Draw(strip).text((7, 4), title, (225, 225, 225), font)
        return strip

    for night in nights:
        strips = []
        print(f"\nTHE NIGHT {night}:")
        for row in rows:
            pictures = []
            for kind in ("large", "game"):
                ours = cut(Image.open(folder / f"{row}_{kind}_{night}.png").convert("RGB"), kind == "large")
                ours.save(folder / f"{row}_{kind}_{night}_cut.png")
                theirs = Image.open(drawn / f"{row}_{kind}.png").convert("RGB") if drawn and (drawn / f"{row}_{kind}.png").is_file() else None
                pictures += [theirs, ours]
                if kind == "game":
                    far[row, night], far[row, "drawn"] = ours, theirs
                    print(f"{row}, from the player's distance, IN THE GAME: {words(seen(ours))}")
                    if theirs:
                        print(f"{row}, from the player's distance, as drawn:    {words(seen(theirs))}")
            strips.append(strip_of(pictures, f"{row} in the night {night}: drawn near, IN THE GAME near, drawn from the player's distance, IN THE GAME from the player's distance"))
        stacked(strips, f"small_in_the_game_{night}.jpg")
        for name, (row, part, aim) in AIMS.items():
            if row in rows:
                found = seen(far[row, night], part)
                print(f"{name}: aimed at {aim}; in the game three in four are darker than ({found['lit'][0]:.0f}, {found['lit'][1]:.0f}, {found['lit'][2]:.0f}), "
                      f"mean ({found['mean'][0]:.0f}, {found['mean'][1]:.0f}, {found['mean'][2]:.0f}), darkest twentieth ({found['dark'][0]:.0f}, {found['dark'][1]:.0f}, {found['dark'][2]:.0f})")
        if "lantern" in rows:
            print("\n".join(round_the_lamp(Image.open(folder / f"lantern_game_{night}.png"))))
    stacked([strip_of([far[row, "drawn"]] + [far[row, night] for night in nights], f"{row} from the player's distance: drawn, then IN THE GAME in the nights {', '.join(nights)}")
             for row in rows], "nights.jpg")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("baked", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--drawn", type=pathlib.Path, help="the folder of the drawing's pictures, <row>_large.png and <row>_game.png")
    parser.add_argument("--no-make", action="store_true", help="the bake is already in the game: only the pictures")
    asked = parser.parse_args(argv)
    root, baked, folder = asked.root.resolve(), asked.baked.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder) or not outside_the_repository(baked):
        parser.error("both folders must lie outside the repository")
    if not (baked / "small_scene.json").is_file():
        parser.error(f"{baked / 'small_scene.json'} is not there: tools/models/village_small_bake.py writes it")
    folder.mkdir(parents=True, exist_ok=True)
    good = asked.no_make or made(root, baked, folder)
    told = baked / "small_in_game.json"
    if not told.is_file():
        print("THE LIST FOR THE GAME IS NOT THERE: nothing was played.")
        return 1
    listed = json.loads(told.read_text())
    rows, nights = [row["name"] for row in listed["rows"]], [night["name"] for night in listed["lights"]]
    log = play(root, folder, VILLAGE_MAP, f"Cataclysm.VillageSmall {folder.as_posix()} {told.as_posix()}")
    lines, wrong = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log))), broken(log)
    print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
    missing = [f"{row}_{kind}_{night}" for row in rows for kind in ("large", "game") for night in nights if not (folder / f"{row}_{kind}_{night}.png").is_file()]
    ended = any(line.startswith("VILLAGE SMALL: ended with") and "NOT as it should" not in line for line in lines)
    wanted = 2 * len(rows) * len(nights)
    print(f"{wanted - len(missing)} of {wanted} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''} in {folder}. "
          f"{'The game ended by itself.' if ended else 'THE GAME DID NOT END AS IT SHOULD.'}")
    if not missing:
        beside(rows, nights, folder, asked.drawn.resolve() if asked.drawn else None)
    return 0 if good and ended and not missing and not wrong else 1


if __name__ == "__main__":
    raise SystemExit(main())
