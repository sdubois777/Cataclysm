"""Film creatures attacking a player who stands still, and measure what ten of them cost.

    python tools/enemy_film.py run <worktree root> <a new or empty folder> [--scenes soulfire,siege] [--ground 14110F] [--dungeon [--new-light]]
    python tools/enemy_film.py cost <worktree root> <a new or empty folder>
    python tools/enemy_film.py join <a folder a run filled>        # the films again, without the game

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. It opens no window
and makes no sound, and refuses to start while somebody plays, because both would lose speed.
`CataclysmEnemyFilm.cpp` says what each scene shows. `--dungeon` films in a dungeon room instead of on the test map, on
the stone of the films, and `--new-light` gives it the light the dungeons are to get. `--ground` paints the test map in one colour; without it the films show the engine's grey squares.
The game quits by itself, and only a game this script started is ever ended by it. Then `ffmpeg` joins the pictures of each scene into one
silent MP4 in `<folder>/films`, and `<folder>/sheets` gets twelve pictures of each on one sheet.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: the creatures' bodies are bought.
"""
from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from PIL import Image, ImageDraw

MAP, DUNGEON = "/Game/Maps/L_Sandbox", "/Game/Maps/L_Dungeon"
SCENES = ("soulfire", "siege", "backfires", "both", "crowd", "soulfire_near", "siege_near", "general", "general_other", "general_near", "general_other_near",
          "general_deaths_near", "casters", "casters_other", "casters_live", "area", "area_near")
#: The general effects' scenes: a sheet by the moments that count, each a time after its beginning in `CataclysmEnemyFilm.cpp`.
GENERAL = {"a blow from the left": 0.4 + 0.05, "a blow, later": 0.4 + 0.2, "a blow of no side": 0.9 + 0.1, "a cast begins": 1.5 + 0.07, "just before it is done": 1.5 + 0.38,
           "a swing": 2.3 + 0.08, "a swing, later": 2.3 + 0.17, "an area": 3.0 + 0.1, "an area, later": 3.0 + 0.3, "a shot": 3.8 + 0.27, "ground that hurts": 6.0,
           "one second later": 7.0}
SIZE, SIZE_OF_THE_MEASUREMENT = (1920, 1080), (2560, 1440)
PICTURES_A_SECOND = 30
#: The films' own floor and walls, for the dungeon (`tools/generate_film_stone.py`).
STONE = "-CataclysmEnemyFilmFloor=/Game/Film/M_Film_Floor.M_Film_Floor -CataclysmEnemyFilmWalls=/Game/Film/M_Film_Wall.M_Film_Wall "
MOST_SECONDS = 2700.0


def play(root: pathlib.Path, folder: pathlib.Path, scenes: tuple[str, ...], ground: str, size: tuple[int, int], where: str = MAP,
         new_light: bool = False) -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    log = folder / "film.log"
    painted = STONE + "-CataclysmEnemyFilmLight " * new_light if where == DUNGEON else f"-CataclysmEnemyFilmGround={ground} " if ground else ""
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {where} -game -RenderOffscreen -windowed -ForceRes -ResX={size[0]} -ResY={size[1]} '
        # A FILM WAITS for what it shows; the game does not, and would leave out the first attack's (`FCataclysmReadyAssets`).
        f'-unattended -nosplash -nosound -dpcvars=Cataclysm.LoadLooksAhead=0 -LiveCoding=false {painted}'
        f'-CataclysmEnemyFilmScenes={",".join(scenes)} "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'"-CataclysmEnemyFilm={folder.as_posix()}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def somebody_plays() -> bool:
    """Whether the packaged game runs."""
    return "Cataclysm.exe" in subprocess.run(["tasklist", "/FI", "IMAGENAME eq Cataclysm.exe"], capture_output=True, text=True, check=False).stdout


def pictures(folder: pathlib.Path, scene: str) -> list[pathlib.Path]:
    return sorted((folder / scene).glob("*.png"))


def missing(there: list[pathlib.Path]) -> list[int]:
    """The numbers a row of pictures leaves out, up to its last."""
    numbers = {int(one.stem) for one in there}
    return [n for n in range(max(numbers, default=-1) + 1) if n not in numbers]


def join(folder: pathlib.Path) -> bool:
    """A film and a sheet of each scene that has pictures. False when a scene has gaps, or none has any."""
    whole = False
    for scene in SCENES:
        there = pictures(folder, scene)
        if not there:
            continue
        if missing(there):
            print(f"{scene}: {len(missing(there))} pictures are missing between. No film.")
            return False
        for name in ("films", "sheets"):
            (folder / name).mkdir(exist_ok=True)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(folder / scene / "%04d.png"),
                        "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(folder / "films" / f"{scene}.mp4")], check=True)
        sheet = Image.new("RGB", (4 * 640, 3 * 360))
        for n in range(12):
            one, said = there[n * (len(there) - 1) // 11], ""
            if scene.startswith("general"):
                said, at = list(GENERAL.items())[n]
                one = there[min(round(at * (90 if scene.endswith("_near") else PICTURES_A_SECOND)), len(there) - 1)]
            picture = Image.open(one).convert("RGB")
            if scene.startswith("general") and scene.endswith("_near"):
                # AS FROM 3 METRES: the wheel brings the camera no nearer than 5, and the middle three fifths of its picture are what 3 would show.
                picture = picture.crop((picture.width // 5, picture.height // 5, picture.width * 4 // 5, picture.height * 4 // 5))
            small = picture.resize((640, 360), Image.Resampling.LANCZOS)
            ImageDraw.Draw(small).text((8, 8), f"{scene} {one.stem} {said}", fill="white")
            sheet.paste(small, ((n % 4) * 640, (n // 4) * 360))
        sheet.save(folder / "sheets" / f"{scene}.png")
        print(f"{scene}: {len(there)} pictures, {len(there) / PICTURES_A_SECOND:.1f} seconds")
        whole = True
    return whole


def run(root: pathlib.Path, folder: pathlib.Path, scenes: tuple[str, ...], ground: str, size: tuple[int, int], where: str = MAP,
        new_light: bool = False) -> int:
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return 2
    if somebody_plays():
        print("Cataclysm.exe runs: somebody plays. Nothing was started.")
        return 3
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return 2
    for scene in scenes:
        (folder / scene).mkdir()
    log = play(root, folder, scenes, ground, size, where, new_light)
    print("\n".join(line[-300:] for line in log.splitlines() if "ENEMY FILM" in line))
    joined = scenes == ("cost",) or join(folder)
    return 0 if joined and "ENEMY FILM: done" in log else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    for word in ("run", "cost"):
        one = what.add_parser(word)
        one.add_argument("root", type=pathlib.Path)
        one.add_argument("folder", type=pathlib.Path)
        one.add_argument("--ground", default="")
        if word == "run":
            one.add_argument("--scenes", default=",".join(SCENES))
            one.add_argument("--dungeon", action="store_true")
            one.add_argument("--new-light", action="store_true")
    what.add_parser("join").add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    if asked.what == "join":
        return 0 if join(asked.folder) else 1
    cost = asked.what == "cost"
    return run(asked.root.resolve(), asked.folder.resolve(), ("cost",) if cost else tuple(asked.scenes.split(",")), asked.ground,
               SIZE_OF_THE_MEASUREMENT if cost else SIZE, DUNGEON if not cost and asked.dungeon else MAP, not cost and asked.new_light)


if __name__ == "__main__":
    sys.exit(main())
