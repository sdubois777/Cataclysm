"""Show looks made of models in a dungeon room on five floors, and judge whether each is seen there.

    python tools/model_look_shots.py run <Void> <worktree root> <a new or empty folder>
    python tools/model_look_shots.py read <Void> <a folder a run filled>        # the sheets and the figures again, without the game

`KINDS` has one entry for each damage type that has such looks: what is shown when is said in C++, in a list of the same name
(`CataclysmModelLookShots.h`), and here at which moments its sheet is taken and what is measured.

IT STARTS THE GAME, without sound, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and after the
script that makes the looks. The game is started once and quits by itself. Only a game this script started is ever ended by it.

WHAT COMES OUT, in `<folder>/sheets`: for each floor one sheet in colour, one in grey and one small, because a look that is told apart
only by its colour or only from near is not told apart in a fight; one film of the first four floors side by side, `<floor>_near.png` with each look as large as
in the game, cut out round its place; and `figures.md`: how much of
the place of a look changes when it is there, in steps of brightness from 0 to 255, and what the graphics card needs.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public.
"""
from __future__ import annotations

import argparse
import dataclasses
import pathlib
import re
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from PIL import Image, ImageChops, ImageDraw

MAP = "/Game/Maps/L_Dungeon"
#: The owner's screen. The engine keeps the height of the view, so a wider picture shows more at both sides and nothing larger.
WIDTH, HEIGHT = 2560, 1080
#: The film shows the first four.
FLOORS = ("today", "light", "dark", "mirror", "black")
PICTURES_A_SECOND = 30
#: What a list that judges the forms themselves is filmed on instead: `bInTheDungeonsLight` in `CataclysmModelLookShots.h`.
DUNGEON = ("dungeon",)


@dataclasses.dataclass(frozen=True)
class Kind:
    """What is read from the pictures of one damage type's looks, all in seconds of the scene."""
    #: When each picture of the sheet is taken, three in a row.
    moments: tuple[float, ...]
    #: When each look is measured, by the name the game says its place under.
    measured: dict[str, float]
    #: Before any of them is there. The warning is there already.
    before: float = 0.13
    floors: tuple[str, ...] = FLOORS


KINDS = {
    # The arms come at 0.2 and last 1.6, the tears at 1.9, threads and shards at 3.2, holes at 5.0, a mouth and an eye at 6.7.
    # Then what lasts, from 8.0 to 10.4: hands, a hold and the ring; one is swallowed at 9.6, and the whole body is black at 10.8.
    "Void": Kind((0.27, 0.4, 0.73, 1.2, 1.67, 1.97, 2.1, 2.67, 3.27, 3.4, 3.87, 4.4, 5.07, 5.2, 5.8, 6.8, 7.1, 7.47,
                  8.1, 8.5, 9.4, 9.7, 9.8, 10.0, 10.5, 10.87, 11.0),
                 {"arm": 1.2, "arm_dissolved": 1.2, "arms_low": 1.2, "tear": 2.2, "threads": 3.5, "shards": 3.87, "hole": 5.8, "hole_flat": 5.8,
                  "mouth": 7.1, "eye": 7.1, "hands": 9.4, "hold": 9.4, "ring": 9.4, "swallowed": 9.8, "whole_body": 11.0}),
    # An arm at 0.2, one held and one slowed at 2.4, ropes at 5.2, glass at 6.6, a tear at 8.8, the slime at 10.2, a hole at 11.6, a mouth and an eye at 13.4.
    "VoidNear": Kind((0.27, 0.4, 1.2, 2.53, 2.8, 3.6, 5.27, 5.33, 5.8, 6.67, 6.8, 7.4, 8.87, 9.0, 9.2, 10.27, 10.4, 10.53, 11.67, 11.8, 12.4,
                      13.5, 13.8, 14.2),
                     {"arm": 1.2, "held": 3.6, "slowed": 3.6, "threads": 5.4, "shards": 7.4, "shards_other": 7.4, "tear": 9.2, "whole_body": 10.53,
                      "hole": 12.4, "mouth": 13.8, "eye": 13.8},
                     floors=DUNGEON),
    # THE SAME TIMES AS THE LIST `Moments` in `CataclysmDeathSignShots.cpp`: each sign alone, on the pale and the dark body at once.
    "Death": Kind((0.4, 0.5, 0.7, 1.4, 1.7, 1.8, 2.4, 3.2, 3.9, 4.8, 5.6, 6.4, 7.0, 7.8, 8.6, 9.6, 10.2, 10.8, 12.1, 12.7, 13.3, 14.2, 14.4, 14.6,
                   15.07, 15.2, 15.4, 16.2, 17.3, 18.2, 19.5, 19.8, 20.1, 21.0, 21.4, 22.0, 22.9, 23.1, 23.5),
                  {f"{sign}_{body}": at for sign, at in (("bones", 1.2), ("rime", 3.2), ("linen", 5.6), ("rot", 7.8), ("poison", 10.2), ("blood", 12.7),
                                                         ("breath", 14.4), ("soul_out", 18.2), ("soul", 19.8)) for body in ("pale", "dark")}
                  | {"bones_dissolved": 1.2, "rime_ankles": 3.2, "grave": 16.0, "burst": 15.3, "chain_pale": 21.6, "rope_dark": 21.6, "cloth_drops": 23.1,
                     "cloth_rises": 23.1}),
    # Four groups of signs, at 0.2, 3.2, 6.0 and 8.8, each on an Imp and on a soldier of War beside it. Plates fall from 1.5 seconds before their end on, the rest from 0.6 to 0.9 before.
    "War": Kind((0.27, 0.4, 0.8, 1.4, 1.8, 2.4, 3.27, 3.4, 3.8, 4.6, 5.3, 5.6, 6.07, 6.2, 6.6, 7.3, 7.8, 8.2, 8.87, 9.0, 9.4, 10.2, 11.2, 11.5),
                {"plates": 1.2, "clay_ankles": 1.2, "bolt": 1.2, "leather": 4.6, "clay_hips": 4.6, "stake": 4.6, "cloth": 4.6, "cut": 6.8, "clay_knees": 6.8,
                 "spike": 6.8, "cut_small": 6.8, "plates_three": 6.8, "stripe": 10.2, "knee": 10.2}),
    # Four soldiers of War twice, the pack's own kneeling loop left and ours right, from 0.2 to 4.2 seconds.
    "Knee": Kind((0.27, 0.4, 0.6, 1.0, 2.0, 3.0, 4.1, 4.3, 4.7), {}),
}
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


def play(name: str, root: pathlib.Path, folder: pathlib.Path, switched: str = "") -> str:
    log = folder / "looks.log"
    wait_until_nobody_plays()
    # WITHOUT A WINDOW, so that nothing comes up in front of whoever sits at this machine.
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -dpcvars=Cataclysm.LoadLooksAhead=0{"," + switched if switched else ""} -FixedSeed -LiveCoding=false "-abslog={log}" '
        f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmModelLooks={folder.as_posix()}" -CataclysmLooksOf={name}')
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


def sheets(folder: pathlib.Path, floor: str, moments: tuple[float, ...]) -> bool:
    there = [file_at(folder, floor, one) for one in moments]
    if not all(one.is_file() for one in there):
        return False
    size = (WIDTH // 2, HEIGHT // 2)
    whole = Image.new("RGB", (size[0] * 3, size[1] * -(-len(moments) // 3)))
    for at, (seconds, file) in enumerate(zip(moments, there, strict=True)):
        one = Image.open(file).convert("RGB").resize(size, Image.Resampling.LANCZOS)
        ImageDraw.Draw(one).text((10, 8), f"{floor}, {seconds:.2f} s", fill="white", stroke_width=2, stroke_fill="black")
        whole.paste(one, (at % 3 * size[0], at // 3 * size[1]))
    out = folder / "sheets"
    out.mkdir(exist_ok=True)
    whole.save(out / f"{floor}.png")
    whole.convert("L").save(out / f"{floor}_grey.png")
    whole.resize((whole.width // 4, whole.height // 4), Image.Resampling.LANCZOS).save(out / f"{floor}_small.png")
    return True


def near(folder: pathlib.Path, floor: str, where: dict, measured_at: dict[str, float]) -> None:
    """Each look cut out of its picture, not made smaller: this is how large it is in the game."""
    size, there = (480, 420), [(look, at) for look, at in measured_at.items() if (floor, look) in where]
    if not there:
        return
    whole = Image.new("RGB", (size[0] * 4, size[1] * -(-len(there) // 4)))
    for number, (look, at) in enumerate(there):
        x, y, u, v = where[floor, look]
        left = min(max((x + u - size[0]) // 2, 0), WIDTH - size[0])
        top = min(max((y + v - size[1]) // 2, 0), HEIGHT - size[1])
        one = Image.open(file_at(folder, floor, at)).convert("RGB").crop((left, top, left + size[0], top + size[1]))
        ImageDraw.Draw(one).text((10, 8), f"{floor}, {look}", fill="white", stroke_width=2, stroke_fill="black")
        whole.paste(one, (number % 4 * size[0], number // 4 * size[1]))
    whole.save(folder / "sheets" / f"{floor}_near.png")


def boxes(log: str) -> dict[tuple[str, str], tuple[int, int, int, int]]:
    """Where the game says each look stands, a little widened."""
    found = {}
    for floor, name, *ends in re.findall(r"MODEL LOOK AT: (\w+) (\w+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)", log):
        x, y, u, v = map(int, ends)
        box = (max(min(x, u) - 40, 0), max(min(y, v) - 30, 0), min(max(x, u) + 40, WIDTH), min(max(y, v) + 30, HEIGHT))
        if box[0] >= box[2] or box[1] >= box[3]:
            print(f"{floor}: {name} stands outside the picture, so it is not measured")
            continue
        found[floor, name] = box
    return found


def measured(before: Image.Image, now: Image.Image, box) -> tuple[float, float, float]:
    """How much of the box changed, in percent, and by how much its darker and its lighter places moved on average."""
    was, its = before.convert("L").crop(box), now.convert("L").crop(box)
    lighter = list(ImageChops.subtract(its, was).tobytes())
    darker = list(ImageChops.subtract(was, its).tobytes())
    up, down = [one for one in lighter if one > SEEN], [one for one in darker if one > SEEN]
    return 100 * (len(up) + len(down)) / len(lighter), sum(down) / max(len(down), 1), sum(up) / max(len(up), 1)


def read(name: str, folder: pathlib.Path) -> int:
    kind = KINDS[name]
    log = (folder / "looks.log").read_text(encoding="utf-8", errors="replace") if (folder / "looks.log").is_file() else ""
    where, whole = boxes(log), 0
    rows = ["| Floor | Look | Part of its place that changed | Darker by | Lighter by |", "|---|---|---|---|---|"]
    for floor in kind.floors:
        if not sheets(folder, floor, kind.moments):
            print(f"{floor}: pictures are missing")
            continue
        whole += 1
        near(folder, floor, where, kind.measured)
        before = Image.open(file_at(folder, floor, kind.before))
        for look, at in kind.measured.items():
            if (floor, look) not in where:
                print(f"{floor}: the game did not say where {look} stands")
                continue
            part, down, up = measured(before, Image.open(file_at(folder, floor, at)), where[floor, look])
            rows.append(f"| {floor} | {look} | {part:.0f}% | {down:.0f} | {up:.0f} |")
    rows += [""] + [f"- {one}" for one in re.findall(r"MODEL LOOKS COST: (.+)", log)]
    (folder / "figures.md").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print("\n".join(rows))
    if whole == len(FLOORS) and kind.floors == FLOORS:
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error"]
                       + [word for floor in FLOORS for word in ("-framerate", str(PICTURES_A_SECOND), "-i", str(folder / floor / "%04d.png"))]
                       + ["-filter_complex", "".join(f"[{n}]scale=-2:540[v{n}];" for n in range(4))
                          + "[v0][v1]hstack[a];[v2][v3]hstack[b];[a][b]vstack", "-an", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "20",
                          str(folder / "sheets" / "four_floors.mp4")], check=True)
    return whole


def run(name: str, root: pathlib.Path, folder: pathlib.Path, switched: str = "") -> int:
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return 2
    log = play(name, root, folder, switched)
    for line in re.findall(rf"(?:Error: |Warning: )(.*(?:MODEL LOOKS|M_{name}|SM_{name}).*)", log):
        print(line)
    return 0 if "MODEL LOOKS: done" in log and read(name, folder) == len(KINDS[name].floors) else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    one = what.add_parser("run")
    one.add_argument("name", choices=KINDS)
    one.add_argument("root", type=pathlib.Path)
    one.add_argument("folder", type=pathlib.Path)
    one.add_argument("--switched", default="", help="console variables for this run only, as r.MotionBlurQuality=0,r.Other=1")
    again = what.add_parser("read")
    again.add_argument("name", choices=KINDS)
    again.add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    if asked.what == "read":
        return 0 if read(asked.name, asked.folder) == len(KINDS[asked.name].floors) else 1
    return run(asked.name, asked.root.resolve(), asked.folder.resolve(), asked.switched)


if __name__ == "__main__":
    sys.exit(main())
