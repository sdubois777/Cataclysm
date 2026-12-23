"""Film the Voidling's own body on a floor of the Void beside the body it has today, and say what each costs.

    python tools/body_film.py run <worktree root> <a new or empty folder> [--takes beside,fight] [--things <list>]
    python tools/body_film.py measure <worktree root> <a new or empty folder>
    python tools/body_film.py join <a folder a run filled>        # the film again, without the game

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and after
`tools/models/voidling_import.py`. `CataclysmBodyFilm.cpp` says what is in each take and what a list of things looks like.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: today's body is a bought pack's.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import shutil
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from PIL import Image, ImageDraw
from skill_film import letters

MAP = "/Game/Maps/L_Dungeon"
WIDTH, HEIGHT = 1920, 1080
PICTURES_A_SECOND = 30
MOST_SECONDS = 2400.0
MOST_BYTES = 10_000_000
#: The parts of the film in order: the takes shown side by side, the first and last second shown, and what is written on them.
FILM = (
    (("runs_near",), 0.0, 1.8, ("they run, seen from 5 m",)),
    (("moves_near",), 0.0, 3.5, ("climbs, strikes, is stunned, knocked down, struck, dragged and frightened",)),
    (("dies_near",), 0.0, 2.7, ("three die from one blow, each in its own way",)),
    (("cling",), 0.0, 6.9, ("from the game's 8 m: one clings, then five, then the player walks into a light",)),
    (("moves",), 0.0, 3.0, ("the same movements from the game's 8 m",)),
)
#: THE GENERAL EFFECTS OF A BLOW AND A DEATH are not drawn in a checkout without the bought packs they use: there each of
#: their pictures is a large grey square that hides the body. For the film only; the game itself is not changed.
PACKS_OF_THE_EFFECTS = ("_SplineVFX", "Vefects")
WITHOUT_EFFECTS = ", ".join(f"fx.EnableNiagara{kind}Rendering 0" for kind in ("Sprite", "Mesh", "Ribbon"))
COST = re.compile(r"BODY COST(?: SETUP)?: (.*)")


def hides_effects(root: pathlib.Path) -> bool:
    return not all((root / "game" / "Content" / pack).is_dir() for pack in PACKS_OF_THE_EFFECTS)


def play(root: pathlib.Path, folder: pathlib.Path, more: list[str]) -> tuple[int, str]:
    """Start the game once and wait until it has quit. Answers its exit code and its log."""
    log = folder / "film.log"
    given = " ".join(f'"{one}"' for one in more)
    if hides_effects(root):
        print("The packs of the general effects are not here, so this film shows none of those effects.")
        given += f' "-ExecCmds={WITHOUT_EFFECTS}"'
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'"-CataclysmBodyFilm={folder.as_posix()}" {given}')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return game.returncode, log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def written(picture: Image.Image, text: str) -> Image.Image:
    pen, font = ImageDraw.Draw(picture), letters(max(18, picture.height // 26))
    pen.text((picture.width // 2, picture.height - 14), text, font=font, fill="white", stroke_width=3, stroke_fill="black", anchor="ms")
    return picture


def film_pictures(folder: pathlib.Path, size: tuple[int, int]):
    """Every picture of the film, at this size."""
    for takes, first, last, words in FILM:
        rows = [sorted((folder / take).glob("*.png")) for take in takes]
        for k in range(round(first * PICTURES_A_SECOND), min([round(last * PICTURES_A_SECOND), *map(len, rows)])):
            whole = Image.new("RGB", size)
            wide = size[0] // len(takes)
            for n, (row, text) in enumerate(zip(rows, words, strict=True)):
                one = Image.open(row[k]).convert("RGB")
                high = one.width * size[1] // wide
                if high <= one.height:
                    top = (one.height - high) // 2
                    one = one.crop((0, top, one.width, top + high))
                else:
                    across = one.height * wide // size[1]
                    left = (one.width - across) // 2
                    one = one.crop((left, 0, left + across, one.height))
                whole.paste(written(one.resize((wide, size[1]), Image.LANCZOS), text), (wide * n, 0))
            yield whole


def join(folder: pathlib.Path) -> int:
    """The takes joined into one film, as MP4 and as GIF."""
    into = folder / "films"
    shutil.rmtree(into, ignore_errors=True)
    (into / "pictures").mkdir(parents=True)
    count = 0
    for count, picture in enumerate(film_pictures(folder, (1280, 720)), 1):
        picture.save(into / "pictures" / f"{count:04d}.png")
    if not count:
        print("FAILED: there are no pictures to join")
        return 1
    source = ["ffmpeg", "-v", "error", "-y", "-framerate", str(PICTURES_A_SECOND), "-i", str(into / "pictures" / "%04d.png")]
    for quality in (18, 21, 24, 28, 32):
        subprocess.run([*source, "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", str(quality), "-movflags", "+faststart",
                        str(into / "voidling.mp4")], check=True)
        if (into / "voidling.mp4").stat().st_size < MOST_BYTES:
            break
    for wide, a_second in ((960, 15), (800, 12), (640, 12), (560, 10), (480, 8)):
        look = f"fps={a_second},scale={wide}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=160[p];[b][p]paletteuse=dither=bayer"
        subprocess.run([*source, "-filter_complex", look, str(into / "voidling.gif")], check=True)
        if (into / "voidling.gif").stat().st_size < MOST_BYTES:
            break
    shutil.rmtree(into / "pictures")
    for one in sorted(into.iterdir()):
        print(f"{one}: {one.stat().st_size / 1e6:.1f} MB")
    print(f"{count / PICTURES_A_SECOND:.1f} seconds")
    return 0


def main(arguments: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=("run", "measure", "join"))
    parser.add_argument("folders", nargs="+", type=pathlib.Path)
    parser.add_argument("--takes", default="")
    parser.add_argument("--things", default="")
    asked = parser.parse_args(arguments)
    if asked.what == "join":
        return join(asked.folders[0].resolve())
    root, folder = (one.resolve() for one in asked.folders)
    if not outside_the_repository(folder):
        print("FAILED: the folder is inside the repository, which is public")
        return 1
    folder.mkdir(parents=True, exist_ok=True)
    more = [f"-Takes={asked.takes}"] * bool(asked.takes) + [f"-Things={asked.things}"] * bool(asked.things)
    code, log = play(root, folder, [*more, *["-Measure"] * (asked.what == "measure")])
    for line in log.splitlines():
        if "BODY FILM" in line or COST.search(line):
            print(line.split("LogCataclysm: ")[-1])
    if code or "BODY FILM: done" not in log:
        print(f"FAILED: the game ended with {code}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
