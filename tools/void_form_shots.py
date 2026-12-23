"""Show the Void's forms in a dungeon room on four floors, and judge whether black is seen there.

    python tools/void_form_shots.py run <worktree root> <a new or empty folder>
    python tools/void_form_shots.py read <a folder a run filled>        # the sheets and the figures again, without the game

IT STARTS THE GAME, without sound, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and after
`tools/generate_void_forms.py`. The game is started once with `-CataclysmVoidForms=<folder>` (`CataclysmVoidFormShots.cpp` says what is in the
scene) and quits by itself. Only a game this script started is ever ended by it.

WHAT COMES OUT, in `<folder>/sheets`: for each floor one sheet in colour, one in grey and one small, because a form that is told apart
only by its colour or only from near is not told apart in a fight; one film of all four floors side by side; and `figures.md`: how much of
the place of a form changes when it is there, in steps of brightness from 0 to 255, and what the graphics card needs.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from PIL import Image, ImageChops, ImageDraw

MAP = "/Game/Maps/L_Dungeon"
WIDTH, HEIGHT = 1920, 1080
FLOORS = ("today", "light", "dark", "mirror")
PICTURES_A_SECOND = 30
#: When each picture of a sheet is taken, in seconds of the scene. The arms come at 0.2 and last 1.6, the tears at 1.9, threads
#: and shards at 3.2, holes at 5.0,
#: a mouth and an eye at 6.7.
MOMENTS = (0.27, 0.4, 0.73, 1.2, 1.67, 1.97, 2.1, 2.67, 3.27, 3.4, 3.87, 4.4, 5.07, 5.2, 5.8, 6.8, 7.1, 7.47)
#: Before anything of the Void is there. The warning is there already.
BEFORE = 0.13
#: When each form is measured.
MEASURED = {"arm": 1.2, "arm_dissolved": 1.2, "arms_low": 1.2, "tear": 2.2, "threads": 3.5, "shards": 3.87, "hole": 5.8, "hole_flat": 5.8, "mouth": 7.1, "eye": 7.1}
#: A place counts as changed when its brightness moved by more than this, of 255.
SEEN = 12
MOST_SECONDS = 2700.0
#: The packaged game, which only somebody who plays has open: this script starts the editor's program. So long must it have been gone.
PLAYED, GONE_SECONDS, LOOK_EVERY = "Cataclysm.exe", 60.0, 10.0


def is_played() -> bool:
    """Whether somebody has the game open. When Windows does not answer, it counts as open."""
    asked = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {PLAYED}", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace")
    return asked.returncode != 0 or PLAYED.lower() in asked.stdout.lower()


def wait_until_nobody_plays() -> None:
    """Always a whole minute, because whoever plays may be starting the game again just now."""
    print(f"{time.strftime('%H:%M:%S')} the pictures wait until {PLAYED} has been gone for {GONE_SECONDS:.0f} seconds", flush=True)
    gone = 0.0
    while is_played() or gone < GONE_SECONDS:
        gone = 0.0 if is_played() else gone + LOOK_EVERY
        time.sleep(LOOK_EVERY)
    print(f"{time.strftime('%H:%M:%S')} nobody plays: the pictures begin", flush=True)


def play(root: pathlib.Path, folder: pathlib.Path) -> str:
    log = folder / "forms.log"
    wait_until_nobody_plays()
    # WITHOUT A WINDOW, so that nothing comes up in front of whoever sits at this machine.
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -dpcvars=Cataclysm.LoadLooksAhead=0 -FixedSeed -LiveCoding=false "-abslog={log}" '
        f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmVoidForms={folder.as_posix()}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def file_at(folder: pathlib.Path, floor: str, seconds: float) -> pathlib.Path:
    return folder / floor / f"{round(seconds * PICTURES_A_SECOND):04d}.png"


def sheets(folder: pathlib.Path, floor: str) -> bool:
    there = [file_at(folder, floor, one) for one in MOMENTS]
    if not all(one.is_file() for one in there):
        return False
    size = (WIDTH // 2, HEIGHT // 2)
    whole = Image.new("RGB", (size[0] * 3, size[1] * 6))
    for at, (seconds, file) in enumerate(zip(MOMENTS, there, strict=True)):
        one = Image.open(file).convert("RGB").resize(size, Image.Resampling.LANCZOS)
        ImageDraw.Draw(one).text((10, 8), f"{floor}, {seconds:.2f} s", fill="white", stroke_width=2, stroke_fill="black")
        whole.paste(one, (at % 3 * size[0], at // 3 * size[1]))
    out = folder / "sheets"
    out.mkdir(exist_ok=True)
    whole.save(out / f"{floor}.png")
    whole.convert("L").save(out / f"{floor}_grey.png")
    whole.resize((whole.width // 4, whole.height // 4), Image.Resampling.LANCZOS).save(out / f"{floor}_small.png")
    return True


def boxes(log: str) -> dict[tuple[str, str], tuple[int, int, int, int]]:
    """Where the game says each form stands, a little widened."""
    found = {}
    for floor, name, *ends in re.findall(r"VOID FORM AT: (\w+) (\w+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)", log):
        x, y, u, v = map(int, ends)
        found[floor, name] = (max(min(x, u) - 40, 0), max(min(y, v) - 30, 0), min(max(x, u) + 40, WIDTH), min(max(y, v) + 30, HEIGHT))
    return found


def measured(before: Image.Image, now: Image.Image, box) -> tuple[float, float, float]:
    """How much of the box changed, in percent, and by how much its darker and its lighter places moved on average."""
    was, its = before.convert("L").crop(box), now.convert("L").crop(box)
    lighter = list(ImageChops.subtract(its, was).tobytes())
    darker = list(ImageChops.subtract(was, its).tobytes())
    up, down = [one for one in lighter if one > SEEN], [one for one in darker if one > SEEN]
    return 100 * (len(up) + len(down)) / len(lighter), sum(down) / max(len(down), 1), sum(up) / max(len(up), 1)


def read(folder: pathlib.Path) -> int:
    log = (folder / "forms.log").read_text(encoding="utf-8", errors="replace") if (folder / "forms.log").is_file() else ""
    where, whole = boxes(log), 0
    rows = ["| Floor | Form | Part of its place that changed | Darker by | Lighter by |", "|---|---|---|---|---|"]
    for floor in FLOORS:
        if not sheets(folder, floor):
            print(f"{floor}: pictures are missing")
            continue
        whole += 1
        before = Image.open(file_at(folder, floor, BEFORE))
        for form, at in MEASURED.items():
            if (floor, form) not in where:
                print(f"{floor}: the game did not say where {form} stands")
                continue
            part, down, up = measured(before, Image.open(file_at(folder, floor, at)), where[floor, form])
            rows.append(f"| {floor} | {form} | {part:.0f}% | {down:.0f} | {up:.0f} |")
    rows += [""] + [f"- {one}" for one in re.findall(r"VOID FORMS COST: (.+)", log)]
    (folder / "figures.md").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print("\n".join(rows))
    if whole == len(FLOORS):
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error"]
                       + [word for floor in FLOORS for word in ("-framerate", str(PICTURES_A_SECOND), "-i", str(folder / floor / "%04d.png"))]
                       + ["-filter_complex", "".join(f"[{n}]scale=960:540[v{n}];" for n in range(4))
                          + "[v0][v1]hstack[a];[v2][v3]hstack[b];[a][b]vstack", "-an", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "20",
                          str(folder / "sheets" / "four_floors.mp4")], check=True)
    return whole


def run(root: pathlib.Path, folder: pathlib.Path) -> int:
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return 2
    log = play(root, folder)
    for line in re.findall(r"(?:Error: |Warning: )(.*(?:VOID FORMS|M_Void|SM_Void).*)", log):
        print(line)
    return 0 if "VOID FORMS: done" in log and read(folder) == len(FLOORS) else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    one = what.add_parser("run")
    one.add_argument("root", type=pathlib.Path)
    one.add_argument("folder", type=pathlib.Path)
    what.add_parser("read").add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    if asked.what == "read":
        return 0 if read(asked.folder) == len(FLOORS) else 1
    return run(asked.root.resolve(), asked.folder.resolve())


if __name__ == "__main__":
    sys.exit(main())
