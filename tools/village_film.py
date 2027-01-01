"""The pictures, the film and the measures of Death's silent village out of the game itself, without a window.

    python tools/village_film.py <worktree root> <a new or empty folder> [seed]            the village
    python tools/village_film.py <worktree root> <a new or empty folder> [seed] --lava     what the lava islands cost, beside it
    python tools/village_film.py <worktree root> <a new or empty folder> [seed] --dungeon  a dungeon of Death played through the village
    python tools/village_film.py <worktree root> <a new or empty folder> [seed] --dungeon town    one of the Void, through its floating town
    python tools/village_film.py <worktree root> <a new or empty folder> [seed] --dungeon field   one of War, over its battlefield

It needs a build, the baked floor in `game/Content/Dungeons/Village` and what `tools/generate_village.py` makes.
`CataclysmVillageFilm.cpp` is the game's half: it finds the light at which the floor is as light as ordered, takes the whole floor
and seven places from the game's camera, walks twenty seconds along the road into the churchyard and says what it costs. This
script starts the game, joins the walk's single pictures into `walk.mp4` and takes them away, and prints every line the game said.
With `--lava` it starts a dungeon of Demonic's lava islands and prints `Cataclysm.IslandCost`'s lines and the memory used, so that
both stand in one log of one turn on one machine. With `--dungeon` (2026-12-31) `CataclysmVillageDungeonFilm.cpp` is the game's
half: four floors of one dungeon from straight above (`above_1.png` to `above_4.png`) and the last one's boss (`boss.png`), then the
player walks the first floor from its start along the way to the stairs, fights two groups and the boss where one guards the stairs,
takes the stairs and stands on the second floor (`dungeon.mp4`), and the cost of a frame among twelve creatures there is said. Exit code 0: everything was said and every picture is there.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import shutil
import subprocess
import time

from effect_shots import EDITOR, outside_the_repository
from model_look_shots import wait_until_nobody_plays

VILLAGE_MAP = "/Game/Maps/L_Sandbox"
LAVA_MAP = "/Game/Maps/L_Dungeon"
#: The owner's screen.
WIDTH, HEIGHT = 2560, 1080
MOST_SECONDS = 2400.0
#: What the game takes a single picture of, in the film's order (`CataclysmVillageFilm::Views`).
VIEWS = ("whole", "gate", "graves", "court", "gallows", "makers", "belt", "place")
#: A picture every second frame of sixty a second.
WALK_PICTURES_A_SECOND = 30
SAID = re.compile(r"(?:VILLAGE (?:FILM|LIGHT|VIEW|COST|MEMORY)|DUNGEON (?:FILM|COST)|ISLAND (?:FILM|COST)|MEMORY): .*|Death's village[ :].*|Town: the ground raised.*")
#: The floors the dungeon's film takes from above
FLOORS_ABOVE = 4


def play(root: pathlib.Path, folder: pathlib.Path, level: str, commands: str, high: int = HEIGHT) -> str:
    """Start the game once with console commands and wait until it has quit. Answers its log."""
    log = folder / "game.log"
    wait_until_nobody_plays()
    # ONE STRING: the value holds spaces, so its quotes must stand after "ExecCmds=", where the engine looks for them.
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {level} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={high} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'-ExecCmds="{commands}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def said(log: str) -> list[str]:
    """Every line of the film and the measures, each once and in the log's order."""
    return list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log)))


def broken(log: str) -> list[str]:
    """What stops a picture from being what it is taken for: a material that does not compile, something missing, an error of ours."""
    found = re.findall(r"[^\n]*(?:Failed to compile Material|MISSING, AND LEFT OUT|LogCataclysm: Error: VILLAGE|LogCataclysm: Error: DUNGEON|LogCataclysm: Error: ISLAND|LogCataclysm: Error: TOWN FLOOR|LogCataclysm: Error: Town:|LogCataclysm: Error: The Void's town|LogCataclysm: Error: War field)[^\n]*", log)
    return list(dict.fromkeys(line.strip()[:400] for line in found))


def join_the_walk(folder: pathlib.Path, film: str = "walk.mp4", single: str = "walk") -> int:
    """The film out of the walk's single pictures, which go when it is made. Answers how many there were."""
    pictures = sorted((folder / single).glob("*.png"))
    if not pictures:
        return 0
    if not shutil.which("ffmpeg"):
        print("ffmpeg is not on this machine: the walk stays as single pictures")
        return len(pictures)
    done = subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", str(WALK_PICTURES_A_SECOND), "-i", str(folder / single / "%05d.png"),
                           "-c:v", "libx264", "-crf", "17", "-pix_fmt", "yuv420p", str(folder / film)], check=False)
    if done.returncode == 0 and (folder / film).stat().st_size > 0:
        # Every tenth stays for a close look; the others are large and are in the film.
        for number, picture in enumerate(pictures):
            if number % 10:
                picture.unlink()
    else:
        print("ffmpeg could not join the walk: its single pictures stay")
    return len(pictures)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("seed", type=int, nargs="?", default=41)
    parser.add_argument("--lava", action="store_true", help="what the lava islands cost, instead of the village")
    parser.add_argument("--dungeon", nargs="?", const="village", choices=("village", "town", "field"),
                        help="a dungeon played through its place, instead of the one floor in the sandbox: Death's village, the Void's town or War's battlefield")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    if asked.lava:
        log = play(root, folder, LAVA_MAP, f"Cataclysm.SayMemory,Cataclysm.IslandCost {folder.as_posix()} {asked.seed}")
        lines, wrong = said(log), broken(log)
        # The memory is said every five seconds: the last line holds the most there was.
        memory = [line for line in lines if line.startswith("MEMORY")]
        lines = [line for line in lines if not line.startswith("MEMORY")] + memory[-1:]
        print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
        costs = [line for line in lines if line.startswith("ISLAND COST")]
        return 0 if costs and not wrong and any(line.startswith("MEMORY") for line in lines) else 1
    if asked.dungeon:
        log = play(root, folder, LAVA_MAP, f"Cataclysm.SayMemory,Cataclysm.VillageDungeonFilm {folder.as_posix()} {asked.seed} {asked.dungeon}")
        lines, wrong = said(log), broken(log)
        memory = [line for line in lines if line.startswith("MEMORY")]
        lines = [line for line in lines if not line.startswith("MEMORY")] + memory[-1:]
        print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
        missing = [f"above_{floor}" for floor in range(1, FLOORS_ABOVE + 1) if not (folder / f"above_{floor}.png").is_file()]
        boss = (folder / "boss.png").is_file()
        walk = join_the_walk(folder, "dungeon.mp4")
        ended = any(line.startswith("DUNGEON FILM: ended with") for line in lines)
        costs = sum(line.startswith("DUNGEON COST") for line in lines)
        print(f"{FLOORS_ABOVE - len(missing)} of {FLOORS_ABOVE} floors from above{' (missing: ' + ', '.join(missing) + ')' if missing else ''}, "
              f"{'the' if boss else 'NO'} picture of the last floor's boss, {walk} pictures of the walk ({walk / WALK_PICTURES_A_SECOND:.0f} s), {costs} lines of cost, in {folder}. "
              f"{'The film ended by itself.' if ended else 'THE FILM DID NOT END BY ITSELF.'}")
        return 0 if ended and not missing and boss and not wrong and walk and costs else 1
    log = play(root, folder, VILLAGE_MAP, f"Cataclysm.VillageFilm {folder.as_posix()} {asked.seed}")
    lines, wrong = said(log), broken(log)
    print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
    missing = [view for view in VIEWS if not (folder / f"{view}.png").is_file()]
    walk = join_the_walk(folder)
    ended = any(line.startswith("VILLAGE FILM: ended with") for line in lines)
    costs = sum(line.startswith("VILLAGE COST") for line in lines)
    print(f"{len(VIEWS) - len(missing)} of {len(VIEWS)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''}, "
          f"{walk} pictures of the walk, {costs} lines of cost, in {folder}. {'The film ended by itself.' if ended else 'THE FILM DID NOT END BY ITSELF.'}")
    # Four ways of the fullest view and the walk.
    return 0 if ended and not missing and not wrong and walk and costs >= 5 else 1


if __name__ == "__main__":
    raise SystemExit(main())
