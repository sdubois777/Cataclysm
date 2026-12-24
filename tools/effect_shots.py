"""Play effects at the game's own camera, and put what was seen on one sheet each and into one table.

    python tools/effect_shots.py run <worktree root> <a new or empty folder> [--list <file>] [--no-cost] [--floor dark]
    python tools/effect_shots.py read <a folder a run filled>        # the sheets and the table again, without the game

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. The game is
started twice: once for pictures and once to measure cost, by the command `Cataclysm.EffectShots`
(`CataclysmEffectShots.cpp`), and quits by itself. Only a game this script started is ever ended by it.

WITHOUT `--list` it plays our own five effects, and then the 33 of the V1 pack: each at its own size and colours, then half
as large, which says whether its size follows the scale. A pack effect keeps its own colours: none could be coloured from
outside (tried 2026-12-22).

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: no picture of a bought pack's effect may go into it.

A SIZE IN THE TABLE IS MEASURED FROM THE PICTURES: the widest part, from left to right, of what differs from the picture with
nothing playing. It is right for what lies on the floor at the effect's middle, and too large for what stands far above it.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import re
import subprocess
import sys
import time

import unreal_build
from PIL import Image, ImageChops, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[1]
EDITOR = unreal_build.ENGINE_ROOT / "Engine" / "Binaries" / "Win64" / "UnrealEditor.exe"
MAP = "/Game/Maps/L_Sandbox"
#: The sandbox's own floor, and the same painted a dark stone. An ordinary dungeon's floor is as light as the sandbox's today
#: (looked at 2026-12-22); the dark one stands for the dungeons that are planned and for the Void boss's room.
FLOORS = {"light": "", "dark": " 14110F"}
WIDTH, HEIGHT = 1920, 1080
MOMENTS = (0.05, 0.15, 0.3, 0.5, 0.8, 1.2, 2.0, 3.5)
#: How far the camera stands from the body, and how wide it sees: `CataclysmPlayerCharacter` and the engine's default.
CAMERA_CM, CAMERA_DEGREES = 800.0, 90.0
#: How many effects each number of the V1 pack's folders holds.
PACK = {1: 4, 2: 3, 3: 2, 4: 6, 5: 7, 6: 4, 7: 5, 8: 2}
#: A block counts as part of the effect when its colours moved by more than this, of 255.
SEEN = 14
#: The side of one measured block, and the parts of a picture that are not the effect: the body and the interface.
BLOCK = 20
NOT_THE_EFFECT = ((880, 420, 1020, 660), (0, 940, 1920, 1080))
#: The first run compiles every shader of the pack, so it is given long.
MOST_SECONDS = 2700.0


def pack_lines() -> list[str]:
    """The 33 effects, each as it comes and then half as large."""
    lines = []
    for skill, count in PACK.items():
        for one in range(1, count + 1):
            asset = f"NS_Skill{skill:02}_{one:02}"
            path = f"/Game/V1_Pack/Niagara/Skill/Skill{skill:02}/{asset}.{asset}"
            lines += [f"{skill:02}_{one:02} {path} 1 -", f"{skill:02}_{one:02}_half {path} 0.5 Demonic"]
    return lines


def our_lines() -> list[str]:
    return [f"{name} /Game/Effects/Systems/Skills/{asset}.{asset} 1 Demonic"
            for name, asset in (("our_layer", "NS_Layer_Demonic"), ("our_glow", "NS_Body_Glow"),
                                ("our_way", "NS_Way_Demonic"), ("our_cut", "NS_Cut_Demonic"), ("our_nick", "NS_Nick_Demonic"))]


def outside_the_repository(folder: pathlib.Path) -> bool:
    return ROOT not in [folder.resolve(), *folder.resolve().parents]


def play(root: pathlib.Path, folder: pathlib.Path, what: str, floor: str) -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    log = folder / f"{what}.log"
    # ONE STRING: the value holds spaces, so its quotes must stand after "ExecCmds=", where the engine looks for them.
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'-ExecCmds="Cataclysm.EffectShots {what} {(folder / "list.txt").as_posix()} {folder.as_posix()}{FLOORS[floor]}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def cm_per_pixel(width: int = WIDTH) -> float:
    return 2.0 * CAMERA_CM * math.tan(math.radians(CAMERA_DEGREES / 2.0)) / width


def seen(picture: Image.Image, nothing: Image.Image) -> tuple[int, int, int, int] | None:
    """The box around what differs, or None.

    MEASURED IN BLOCKS, each the mean of its pixels: compared pixel by pixel, the grain of the floor and one spark at the edge
    made every effect as wide as the picture (seen 2026-12-22). A row or column with one such block alone is left out, and so
    are the body, which moves as it stands, and the interface."""
    red, green, blue = ImageChops.difference(picture.convert("RGB"), nothing.convert("RGB")).split()
    most = ImageChops.lighter(ImageChops.lighter(red, green), blue)
    for box in NOT_THE_EFFECT:
        most.paste(0, box)
    wide, tall = most.width // BLOCK, most.height // BLOCK
    blocks = list(most.resize((wide, tall), Image.Resampling.BOX).get_flattened_data())
    lit = [(at % wide, at // wide) for at, value in enumerate(blocks) if value > SEEN]
    columns = [x for x in range(wide) if sum(one[0] == x for one in lit) > 1]
    rows = [y for y in range(tall) if sum(one[1] == y for one in lit) > 1]
    if not rows or not columns:
        return None
    return columns[0] * BLOCK, rows[0] * BLOCK, (columns[-1] + 1) * BLOCK, (rows[-1] + 1) * BLOCK


def facts(log: str) -> dict[str, str]:
    """What the game wrote of each effect: when it ended, or that it was not loaded."""
    return dict(re.findall(r"EFFECT SHOT (\S+): (.+)", log))


def read(folder: pathlib.Path) -> int:
    """The sheets and the table. Answers how many effects have all their pictures."""
    log = folder / "pictures.log"
    said = facts(log.read_text(encoding="utf-8", errors="replace")) if log.is_file() else {}
    names = [line.split()[0] for line in (folder / "list.txt").read_text(encoding="utf-8").splitlines() if line.strip()]
    if not (folder / "nothing.png").is_file():
        print(f"{folder} has no nothing.png, so nothing can be compared")
        return 0
    nothing = Image.open(folder / "nothing.png")
    sheets = folder / "sheets"
    sheets.mkdir(exist_ok=True)
    rows, whole = ["| Effect | Widest, cm | Seen at, s | What the game wrote |", "|---|---|---|---|"], 0
    for name in names:
        files = [folder / f"{name}_{n + 1}.png" for n in range(len(MOMENTS))]
        there = [file for file in files if file.is_file()]
        whole += len(there) == len(files)
        widest, when = 0.0, []
        sheet = Image.new("RGB", (4 * 640, 2 * 360))
        for n, file in enumerate(files):
            if not file.is_file():
                continue
            picture = Image.open(file)
            box = seen(picture, nothing)
            if box:
                widest = max(widest, (box[2] - box[0]) * cm_per_pixel(picture.width))
                when.append(f"{MOMENTS[n]:g}")
            small = picture.convert("RGB").resize((640, 360))
            ImageDraw.Draw(small).text((8, 8), f"{name}  {MOMENTS[n]:g} s", fill="white")
            sheet.paste(small, ((n % 4) * 640, (n // 4) * 360))
        sheet.save(sheets / f"{name}.png")
        rows.append(f"| {name} | {widest:.0f} | {', '.join(when) or 'never'} | {said.get(name, 'nothing')} |")
    (folder / "table.md").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print(f"{whole} of {len(names)} effects have all {len(MOMENTS)} pictures; the table is {folder / 'table.md'}")
    return whole


def run(root: pathlib.Path, folder: pathlib.Path, lines: list[str], cost: bool, floor: str = "light") -> int:
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return 2
    (folder / "list.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    ended = "EFFECT SHOTS: done" in play(root, folder, "pictures", floor)
    whole = read(folder)
    if cost:
        ended = "EFFECT SHOTS: done" in play(root, folder, "cost", floor) and ended
        tables = sorted((folder / "user").rglob("ParticlePerf/**/*.*"))
        print("The engine's own tables of cost: " + (", ".join(map(str, tables)) or "NONE WAS WRITTEN"))
        ended = ended and bool(tables)
    return 0 if ended and whole == len(lines) else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    one = what.add_parser("run")
    one.add_argument("root", type=pathlib.Path)
    one.add_argument("folder", type=pathlib.Path)
    one.add_argument("--list", type=pathlib.Path)
    one.add_argument("--no-cost", action="store_true")
    one.add_argument("--floor", choices=list(FLOORS), default="light")
    what.add_parser("read").add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    if asked.what == "read":
        return 0 if read(asked.folder) else 1
    lines = asked.list.read_text(encoding="utf-8").splitlines() if asked.list else our_lines() + pack_lines()
    return run(asked.root.resolve(), asked.folder.resolve(), [line for line in lines if line.strip()], not asked.no_cost,
               asked.floor)


if __name__ == "__main__":
    sys.exit(main())
