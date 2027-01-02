"""Film the BODY of Death's boss out of the game: each of its movements by name, alone on the widest open floor, stills, and what it costs.

    python tools/abomination_body_film.py <worktree root> <a new or empty folder> [--of lair,graveyard,stills,cost] [--fine <folder>]

IT STARTS THE GAME, once for each of the four, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and after
`tools/models/abomination_import.py`. It opens no window and makes no sound, and waits until nobody plays. `CataclysmAbominationBodyFilm.cpp`
is the game's half. `tools/abomination_film.py` films the two fights; this one shows a movement by itself, whether or not a fight chooses it.

    lair, graveyard   the place and the kind of boss; ONE of them is enough (the turn films the lair's, where the stills are made). <folder>/<of>/films/<Movement>.mp4 for each movement of `CataclysmAbominationMoves.h`, and sheets/<Movement>_01.png
                      with eight moments round the blow of each that has one
    stills            <folder>/stills/stills/<name>.png, nine, three of them from behind; with --fine each is laid beside the fine model's picture in beside/<name>.jpg
    cost              no picture: the line that says what a frame costs with the boss among twelve of the dead, and without it

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import time

from abomination_film import MOST_SECONDS, PICTURES_A_SECOND, sheet
from effect_shots import EDITOR, outside_the_repository
from enemy_film import missing, pictures
from model_look_shots import MAP, wait_until_nobody_plays
from PIL import Image

OF = ("lair", "graveyard", "stills", "cost")
STILLS = ("up_far", "up_front", "up_near", "creep_far", "creep_front", "creep_near", "up_far_behind", "up_behind", "creep_far_behind")
#: Which picture of the fine model a still is laid beside: the model stands upright in all of them.
FINE = {"up_far": "k_f_game.png", "up_front": "k_f_front.png", "up_near": "k_f_zoom.png"}
SAID = r"ABOMINATION BODY FILM.*"
DONE = "ABOMINATION BODY FILM: done."
TABLE = pathlib.Path("game", "Source", "Cataclysm", "Character", "CataclysmAbominationMoves.h")


def movements(root: pathlib.Path) -> list[str]:
    """The names of the table both fights work to, in its order."""
    return re.findall(r'static constexpr FMove \w+\{TEXT\("(\w+)"\)', (root / TABLE).read_text(encoding="utf-8"))


def command(root: pathlib.Path, folder: pathlib.Path, of: str) -> str:
    """ONE STRING, as the other films start the game: the engine reads the quotes itself."""
    return (f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 '
            f'-unattended -nosplash -nosound -FixedSeed -dpcvars=Cataclysm.LoadLooksAhead=0 -LiveCoding=false "-abslog={folder / "film.log"}" '
            f'"-UserDir={(folder / "user").as_posix()}/" -CataclysmAbominationBodyFilmOf={of} "-CataclysmAbominationBodyFilm={folder.as_posix()}"')


def blows(log: str) -> dict[str, list[int]]:
    """The picture in which each movement's blow falls."""
    found: dict[str, list[int]] = {}
    for scene, picture in re.findall(r"ABOMINATION BODY FILM: BLOW (\w+) (\d+)", log):
        found.setdefault(scene, []).append(int(picture))
    return found


def beside(still: pathlib.Path, fine: pathlib.Path, out: pathlib.Path) -> None:
    """The game's picture on the left and the fine model's on the right, both 720 high."""
    both = [Image.open(one).convert("RGB") for one in (still, fine)]
    both = [one.resize((round(one.width * 720 / one.height), 720), Image.Resampling.LANCZOS) for one in both]
    whole = Image.new("RGB", (both[0].width + both[1].width, 720))
    whole.paste(both[0], (0, 0))
    whole.paste(both[1], (both[0].width, 0))
    whole.save(out, quality=90)


def join(root: pathlib.Path, folder: pathlib.Path, of: str, log: str, fine: pathlib.Path | None) -> list[str]:
    """Writes what one start of the game gives. Answers what is wrong with it."""
    wrong = []
    if of == "cost":
        return [] if re.search(r"ABOMINATION BODY FILM: COST among \d+ of the dead", log) else ["the cost was not said"]
    if of == "stills":
        for name in STILLS:
            if not (folder / "stills" / f"{name}.png").is_file():
                wrong.append(f"no still {name}")
            elif fine and name in FINE:
                (folder / "beside").mkdir(exist_ok=True)
                beside(folder / "stills" / f"{name}.png", fine / FINE[name], folder / "beside" / f"{name}.jpg")
        return wrong
    landed = blows(log)
    for name in ("films", "sheets"):
        (folder / name).mkdir(exist_ok=True)
    for scene in movements(root):
        there = pictures(folder, scene)
        if not there or missing(there):
            wrong.append(f"{scene}: " + (f"{len(missing(there))} pictures are missing between" if there else "no picture"))
            continue
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(folder / scene / "%04d.png"),
                        "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(folder / "films" / f"{scene}.mp4")], check=True)
        for n, blow in enumerate(landed.get(scene, [])):
            sheet(there, scene, blow).save(folder / "sheets" / f"{scene}_{n + 1:02d}.png")
        print(f"{scene}: {len(there)} pictures, {len(landed.get(scene, []))} blows")
    return wrong


def film(root: pathlib.Path, folder: pathlib.Path, of: str, fine: pathlib.Path | None) -> bool:
    """One start of the game, in a folder of its own."""
    for scene in movements(root) if of in ("lair", "graveyard") else ["stills"] if of == "stills" else []:
        (folder / scene).mkdir(parents=True)
    folder.mkdir(parents=True, exist_ok=True)
    game = subprocess.Popen(command(root, folder, of))
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    else:
        print(f"The game ended by itself with the code {game.returncode}.")
    written = folder / "film.log"
    log = written.read_text(encoding="utf-8", errors="replace") if written.is_file() else ""
    print("\n".join(line.rstrip() for line in re.findall(SAID, log)) or "THE GAME SAID NOTHING.")
    wrong = join(root, folder, of, log, fine)
    for line in wrong:
        print(f"WRONG: {line}")
    return DONE in log and not wrong


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--of", default=",".join(OF))
    parser.add_argument("--fine", type=pathlib.Path, help="the folder with the fine model's pictures, to lay the stills beside")
    asked = parser.parse_args(argv)
    root, folder, which = asked.root.resolve(), asked.folder.resolve(), asked.of.split(",")
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    if unknown := [of for of in which if of not in OF]:
        parser.error(f"no such film: {', '.join(unknown)}")
    if any((folder / of).exists() for of in which):
        parser.error("the folder holds an earlier film; name a new or empty one")
    if asked.fine and (gone := [name for name in FINE.values() if not (asked.fine / name).is_file()]):
        parser.error(f"the fine model's pictures are not there: {', '.join(gone)}")
    wait_until_nobody_plays()
    return 0 if all([film(root, folder / of, of, asked.fine) for of in which]) else 1


if __name__ == "__main__":
    sys.exit(main())
