"""The pictures, the films and the cost of War's siege out of the game itself, without a window.

    python tools/siege_film.py <worktree root> <a new or empty folder> [seed]
    python tools/siege_film.py sheets <a folder a run filled>        # the sheets again, without the game

It needs a build, the battlefield's pieces and the moving parts in `game/Content/Models/WarField/Pieces`, and the systems of
`tools/generate_siege_effects.py`. `CataclysmSiegeFilm.cpp` is the game's half and says what each picture is. This script starts the
game, joins the two films' single pictures into `army.mp4` and `weapons.mp4`, lays the nine pictures of each shot and each burst on
one sheet, and prints every line the game said. Exit code 0: everything was said, every picture is there and nothing was missing.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import sys

from effect_shots import outside_the_repository
from PIL import Image, ImageDraw
from village_film import LAVA_MAP, WALK_PICTURES_A_SECOND, join_the_walk, play

KINDS = ("bombard", "catapult", "trebuchet")
#: One sheet for each weapon and each of these, nine pictures on it (`CataclysmSiegeFilm.cpp`).
SHOWN = ("pit", "fires", "strikes", "bursts", "burst_near")
#: Beside a weapon in its pit the player stands on four sides.
PICTURES_A_SHEET = {"pit": 4}
MOST_A_SHEET = 9
SINGLE = ("army_above", "weapons_above", "weapons_map")
FILMS = ("army", "weapons")
SAID = re.compile(r"(?:SIEGE (?:FILM|COST|WEAPON)|MEMORY): .*")
WRONG = re.compile(r"[^\n]*(?:Failed to compile Material|MISSING, AND LEFT OUT|LogCataclysm: Error: (?:SIEGE|DUNGEON FILM|War field|Siege)|PARTS ARE NOT THERE)[^\n]*")
#: A sheet's pictures are the middle of the game's, so that what happens is large enough to be judged.
ACROSS, DOWN = 800, 560


def sheet(folder: pathlib.Path, name: str) -> int:
    """The pictures of one shot or burst in their order. Answers how many there were."""
    files = sorted(folder.glob(f"{name}_[1-9]_*ms.png"))
    if not files:
        return 0
    whole = Image.new("RGB", (3 * ACROSS, 3 * DOWN))
    for number, file in enumerate(files[:MOST_A_SHEET]):
        picture = Image.open(file).convert("RGB")
        high = picture.height
        wide = round(high * ACROSS / DOWN)
        left = (picture.width - wide) // 2
        small = picture.crop((left, 0, left + wide, high)).resize((ACROSS, DOWN))
        ImageDraw.Draw(small).text((10, 8), file.stem.replace("_", " "), fill="white")
        whole.paste(small, (number % 3 * ACROSS, number // 3 * DOWN))
    whole.save(folder / f"sheet_{name}.jpg", quality=92)
    return len(files)


def sheets(folder: pathlib.Path) -> list[str]:
    """Every sheet. Answers which are not whole."""
    wanted = [(f"{kind}_{what}", PICTURES_A_SHEET.get(what, MOST_A_SHEET)) for kind in KINDS for what in SHOWN]
    return [f"{name}: {many} of {most}" for name, most in wanted if (many := sheet(folder, name)) != most]


def main(argv: list[str] | None = None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if argv[:1] == ["sheets"] and len(argv) == 2:
        missing = sheets(pathlib.Path(argv[1]))
        print("\n".join(missing) or "every sheet is whole")
        return 1 if missing else 0
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("seed", type=int, nargs="?", default=41)
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    log = play(root, folder, LAVA_MAP, f"Cataclysm.SayMemory,Cataclysm.SiegeFilm {folder.as_posix()} {asked.seed}")
    lines = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log)))
    memory = [line for line in lines if line.startswith("MEMORY")]
    lines = [line for line in lines if not line.startswith("MEMORY")] + memory[-1:]
    wrong = list(dict.fromkeys(line.strip()[:400] for line in WRONG.findall(log)))
    print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
    missing = [f"{name}.png" for name in SINGLE if not (folder / f"{name}.png").is_file()] + sheets(folder)
    for film in FILMS:
        many = join_the_walk(folder, f"{film}.mp4", film)
        print(f"{film}.mp4: {many} pictures, {many / WALK_PICTURES_A_SECOND:.0f} s")
        if not many:
            missing.append(film)
    ended = re.search(r"SIEGE FILM: ended after (\d+) of (\d+) parts", log)
    whole = bool(ended) and ended[1] == ended[2]
    cost = any(line.startswith("SIEGE COST") for line in lines)
    print(f"{'Every picture is there' if not missing else 'MISSING: ' + '; '.join(missing)}. {'The film ended by itself.' if whole else 'THE FILM DID NOT COME TO ITS END.'}"
          f"{'' if cost else ' THE COST WAS NOT SAID.'} In {folder}.")
    return 0 if whole and cost and not missing and not wrong else 1


if __name__ == "__main__":
    raise SystemExit(main())
