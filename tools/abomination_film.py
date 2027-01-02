"""Film Death's boss out of the game itself: each of its attacks in its lair and in the graveyard, and both whole fights.

    python tools/abomination_film.py <worktree root> <a new or empty folder> [--of lair,lair_fight,graveyard,graveyard_fight]

IT STARTS THE GAME, once for each of the four, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. It opens
no window and makes no sound, and waits until nobody plays. `CataclysmAbominationFilm.cpp` is the game's half and says what each scene shows.
Then `ffmpeg` joins the pictures of each scene into one silent MP4 in `<folder>/films`, and `<folder>/sheets` gets eight moments round each blow.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: some of what is filmed is bought.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from enemy_film import missing, pictures
from model_look_shots import MAP, wait_until_nobody_plays
from PIL import Image, ImageDraw

PICTURES_A_SECOND = 30
#: For each of the four, more than its scenes and the first shaders take.
MOST_SECONDS = 2700.0
SCENES = {
    "lair": ("sweep", "fall", "feed", "rises", "throw", "sweep_upright", "fall_upright", "dies"),
    "lair_fight": ("lair_fight",),
    "graveyard": ("sweep", "grasp", "throw", "siphon", "harvest_missed", "harvest_hits", "second_phase", "third_phase", "reaping", "dies"),
    "graveyard_fight": ("graveyard_fight",),
}
#: The moments of a blow's sheet, in seconds from the blow.
MOMENTS = (-0.4, -0.1, 0.05, 0.15, 0.3, 0.5, 0.8, 1.2)
_FALLS = (-0.1, 0.05, 0.1, 0.2, 0.35, 0.5, 0.8, 1.2)
#: THE SCENES WHOSE SHEET SHOWS OTHER MOMENTS, by "<which film>/<scene>", because what is looked for in them is elsewhere: whether a warning
#: shows under the Fall's dust just after the blow; the corpse leaving the hand, 0.4 s before the Throw's blow (`ThrownFliesSeconds`); and
#: the Siphon's thread, which goes on long after its blow. The left Sweep is the second sheet of each sweep scene: its arms take turns.
OWN_MOMENTS = {"lair/fall": _FALLS, "lair/fall_upright": _FALLS, "graveyard/harvest_hits": _FALLS, "graveyard/harvest_missed": _FALLS,
               "lair/throw": (-0.6, -0.47, -0.4, -0.33, -0.27, -0.13, 0.05, 0.3), "graveyard/siphon": (-0.1, 0.1, 0.3, 0.6, 1.0, 1.5, 2.0, 3.0)}
SAID = r"ABOMINATION FILM.*"
DONE = "ABOMINATION FILM: done."


def command(root: pathlib.Path, folder: pathlib.Path, of: str) -> str:
    """ONE STRING, as the other films start the game: the engine reads the quotes itself."""
    # A FILM WAITS for what it shows; the game does not, and would leave out the first attack's (`FCataclysmReadyAssets`).
    return (f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 '
            f'-unattended -nosplash -nosound -FixedSeed -dpcvars=Cataclysm.LoadLooksAhead=0 -LiveCoding=false "-abslog={folder / "film.log"}" '
            f'"-UserDir={(folder / "user").as_posix()}/" -CataclysmAbominationFilmOf={of} "-CataclysmAbominationFilm={folder.as_posix()}"')


def blows(log: str) -> dict[str, list[int]]:
    """The picture each blow of each scene landed in."""
    found: dict[str, list[int]] = {}
    for scene, picture in re.findall(r"ABOMINATION FILM: BLOW (\w+) (\d+)", log):
        found.setdefault(scene, []).append(int(picture))
    return found


def sheet(there: list[pathlib.Path], scene: str, blow: int, moments: tuple[float, ...] = MOMENTS) -> Image.Image:
    """Eight moments round one blow, four to a row."""
    whole = Image.new("RGB", (4 * 640, 2 * 360))
    for n, moment in enumerate(moments):
        one = there[min(max(blow + round(moment * PICTURES_A_SECOND), 0), len(there) - 1)]
        small = Image.open(one).convert("RGB").resize((640, 360), Image.Resampling.LANCZOS)
        ImageDraw.Draw(small).text((8, 8), f"{scene} {one.stem} {moment:+.2f} s", fill="white")
        whole.paste(small, ((n % 4) * 640, (n // 4) * 360))
    return whole


def join(folder: pathlib.Path, of: str, log: str) -> list[str]:
    """Writes the films and sheets of one start of the game. Answers what is wrong with them."""
    wrong = []
    landed = blows(log)
    for name in ("films", "sheets"):
        (folder / name).mkdir(exist_ok=True)
    for scene in SCENES[of]:
        there = pictures(folder, scene)
        if not there or missing(there):
            wrong.append(f"{scene}: " + (f"{len(missing(there))} pictures are missing between" if there else "no picture"))
            continue
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(folder / scene / "%04d.png"),
                        "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(folder / "films" / f"{scene}.mp4")], check=True)
        for n, blow in enumerate(landed.get(scene, [])):
            sheet(there, scene, blow, OWN_MOMENTS.get(f"{of}/{scene}", MOMENTS)).save(folder / "sheets" / f"{scene}_{n + 1:02d}.png")
        print(f"{scene}: {len(there)} pictures, {len(landed.get(scene, []))} blows")
    return wrong


def film(root: pathlib.Path, folder: pathlib.Path, of: str) -> bool:
    """One start of the game, in a folder of its own."""
    for scene in SCENES[of]:
        (folder / scene).mkdir(parents=True)
    game = subprocess.Popen(command(root, folder, of))
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    written = folder / "film.log"
    log = written.read_text(encoding="utf-8", errors="replace") if written.is_file() else ""
    print("\n".join(line.rstrip() for line in re.findall(SAID, log)) or "THE GAME SAID NOTHING.")
    wrong = join(folder, of, log)
    for line in wrong:
        print(f"WRONG: {line}")
    return DONE in log and not wrong


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--of", default=",".join(SCENES))
    asked = parser.parse_args(argv)
    root, folder, which = asked.root.resolve(), asked.folder.resolve(), asked.of.split(",")
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    if unknown := [of for of in which if of not in SCENES]:
        parser.error(f"no such film: {', '.join(unknown)}")
    if any((folder / of).exists() for of in which):
        parser.error("the folder holds an earlier film; name a new or empty one")
    wait_until_nobody_plays()
    return 0 if all([film(root, folder / of, of) for of in which]) else 1


if __name__ == "__main__":
    sys.exit(main())
