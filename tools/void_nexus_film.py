"""Film the Void Nexus out of the game, in its own room from the game's camera 12 m from the player.

    python tools/void_nexus_film.py <worktree root> <a new or empty folder> [--of fight,moves,stills,camera,cost] [--fine <folder>] [--only <movement>,...]

IT STARTS THE GAME, once for each of the five and ONCE FOR EACH MOVEMENT of `moves`, so that one that fails takes no other with it. Run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and after
`tools/models/void_nexus_import.py`. It opens no window and makes no sound, and waits until nobody plays. `CataclysmVoidNexusFilm.cpp` is the
game's half and says what each of the five shows.

    fight    <folder>/fight/films/fight.mp4, the whole fight of 90 seconds with a player who uses the seals, and in sheets/ eight moments
             round each thing the game names: every state of Devour, both roars, its death, and its first blows
    moves    <folder>/moves/films/<Movement>.mp4 for each movement of `CataclysmVoidNexusMoves.h`, each played once while it stands in the
             middle of its room with no fight running, and sheets/<Movement>_01.png round its blow; the log of each game is logs/<Movement>.log
    stills   <folder>/stills/stills/<name>.png, nine, three of them from behind; with --fine each is laid beside the approved model's
             picture `fine_<name>.png` (`tools/models/void_nexus/nexus_beside.py` draws them from the same places) in beside/<name>.jpg,
             and HOW BRIGHT ITS SKIN IS AGAINST THE FLOOR is said beside the same of `room_<name>.png`, the light body in its room in Blender
             (`tools/models/void_nexus/nexus_film.py`): the engine draws a colour about twice as bright as its number
    camera   <folder>/camera/films/camera_without.mp4 and camera_with.mp4, the same fourteen seconds with the camera on the player and
             looking toward the boss (ten of walking, then a leap from 9 m to 3 m and one across it), camera_both.mp4 with the first on
             the left, and sheets/camera.jpg and camera_leaps.jpg, seven moments of both in each, the first above
    cost     no picture: the line that says what a frame costs while it fights, with its body and without, against the order's limits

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

OF = ("fight", "moves", "stills", "camera", "cost")
#: The camera's two halves, in the game's order, and the seconds of them its sheets show: it stands, the Smash at its highest and as it
#: lands, the player near, the Shot reared and thrown, the player beside it; and of the two leaps, from 9 m to 3 m and across it, each as
#: it begins, in its middle and landed.
CAMERA = ("camera_without", "camera_with")
CAMERA_MOMENTS = (0.5, 1.8, 2.1, 4.5, 7.4, 7.5, 9.0)
CAMERA_LEAPS = (10.4, 10.6, 10.75, 11.2, 12.1, 12.3, 12.8)
#: The look may be this far from the rule in the game's words: they are of one frame, in which the player is seen up to 23 cm farther on
#: than where the look was measured from (a leap of 7 m in 0.6 s, 60 frames a second), and a third of that is 8 cm. The fault it is for,
#: a look measured from the landing place, is 150 cm and more.
LOOKS_MAY_BE_OFF_CM = 10.0
#: The game's numbers: how far from the player the camera looks at most, and how much of the way to the boss.
LOOKS_MOST_CM, LOOKS_MOST_SHARE = 250.0, 1 / 3
STILLS = ("12m", "near", "back", "back_left", "behind", "mouth", "teeth6", "eye6", "face6")
#: The stills whose skin is measured against the floor, and where: each box is left, top, right, bottom in half widths of the picture from its
#: middle, so that it lies on the same thing in two pictures of the same camera and another shape. First the skin, then the floor.
MEASURED = {"near": ((-0.68, -0.125, -0.44, 0.125), (-0.9, 0.47, -0.4, 0.55)), "back": ((-0.1, -0.08, 0.1, 0.08), (-0.9, 0.47, -0.5, 0.55))}
#: The game's skin against its floor may be so many times what Blender's is, or that part of it, before it is named as wrong.
MOST_TIMES = 1.6
SAID = r"VOID NEXUS FILM.*"
DONE = "VOID NEXUS FILM: done."
TABLE = pathlib.Path("game", "Source", "Cataclysm", "Character", "CataclysmVoidNexusMoves.h")
#: The order's limits for a frame of the fight, in milliseconds: the graphics card and the game thread.
MOST_MS = (7.6, 5.7)
#: How many of the fight's first blows get a sheet.
BLOW_SHEETS = 8


def movements(root: pathlib.Path) -> list[str]:
    """The names of the table the fight works to, in its order."""
    return re.findall(r'static constexpr FMove \w+\{TEXT\("(\w+)"\)', (root / TABLE).read_text(encoding="utf-8"))


def command(root: pathlib.Path, folder: pathlib.Path, of: str, only: str = "") -> str:
    """ONE STRING, as the other films start the game: the engine reads the quotes itself. With `only` it is the game of that one movement."""
    log, user = (folder / "logs" / f"{only}.log", folder / "users" / only) if only else (folder / "film.log", folder / "user")
    return (f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 '
            f'-unattended -nosplash -nosound -FixedSeed -dpcvars=Cataclysm.LoadLooksAhead=0 -LiveCoding=false "-abslog={log}" '
            f'"-UserDir={user.as_posix()}/" -CataclysmVoidNexusFilmOf={of} "-CataclysmVoidNexusFilm={folder.as_posix()}"'
            + (f" -CataclysmVoidNexusFilmOnly={only}" if only else ""))


def brightness(picture: Image.Image, box: tuple[float, float, float, float]) -> float:
    """The mean of a box of the picture, 0 to 255; the box in half widths from the picture's middle."""
    half, middle = picture.width / 2, (picture.width / 2, picture.height / 2)
    cut = picture.convert("L").crop((round(middle[0] + box[0] * half), round(middle[1] + box[1] * half),
                                     round(middle[0] + box[2] * half), round(middle[1] + box[3] * half)))
    return sum(cut.get_flattened_data()) / max(1, cut.width * cut.height)


def skin_to_floor(file: pathlib.Path, name: str) -> float:
    """How many times as bright its skin is as the floor beside it, in one of the `MEASURED` stills."""
    picture = Image.open(file)
    skin, floor = (brightness(picture, box) for box in MEASURED[name])
    return skin / max(floor, 0.5)


def named(log: str) -> list[tuple[str, int]]:
    """What the fight's film names, in its order: the words and the picture it fell in."""
    return [(words.strip(), int(picture)) for words, picture in re.findall(r"VOID NEXUS FILM: (?:MOMENT|BLOW) ([^\r\n]*?),? (\d+)\s*$", log, re.M)]


def cost(log: str) -> list[str]:
    """What is wrong with the cost the game said."""
    said = re.search(r"VOID NEXUS FILM: COST [^\r\n]*with the boss graphics ([\d.]+) ms, game thread ([\d.]+) ms", log)
    if not said:
        return ["the cost was not said"]
    return [f"{what} {float(ms):.2f} ms is over the order's {most} ms" for what, ms, most in zip(("graphics", "the game thread"), said.groups(), MOST_MS, strict=True)
            if float(ms) > most]


def beside(still: pathlib.Path, fine: pathlib.Path, out: pathlib.Path) -> None:
    """The game's picture on the left and the approved model's on the right, both 720 high."""
    both = [Image.open(one).convert("RGB") for one in (still, fine)]
    both = [one.resize((round(one.width * 720 / one.height), 720), Image.Resampling.LANCZOS) for one in both]
    whole = Image.new("RGB", (both[0].width + both[1].width, 720))
    whole.paste(both[0], (0, 0))
    whole.paste(both[1], (both[0].width, 0))
    whole.save(out, quality=90)


def looks(log: str) -> list[str]:
    """What is wrong with where the camera looked, by the game's own words once a second and ten times a second in a leap."""
    said = re.findall(r"VOID NEXUS FILM: LOOKS (\w+) at ([\d.]+) s: (\d+) cm beside the player, who is seen (\d+) cm from it", log)
    wrong = [f"{scene} said nothing of where the camera looks" for scene in CAMERA if not any(one == scene for one, *_ in said)]
    # BOTH LEAPS IN BOTH HALVES, or the film shows no leap and its check of them says nothing.
    leaps = re.findall(r"VOID NEXUS FILM: LEAP (\w+) at ", log)
    wrong += [f"{scene} leapt {leaps.count(scene)} times, 2 is the film" for scene in CAMERA if leaps.count(scene) != 2]
    for scene, second, beside_cm, apart in said:
        # IT IS ON ITS WAY in the first second; after that it is where the rule puts it, and nought without it.
        wanted = min(LOOKS_MOST_CM, float(apart) * LOOKS_MOST_SHARE) if scene == CAMERA[1] else 0.0
        if (scene == CAMERA[0] or float(second) >= 1) and abs(float(beside_cm) - wanted) > LOOKS_MAY_BE_OFF_CM:
            wrong.append(f"{scene} at {second} s: the camera looks {beside_cm} cm beside the player, {wanted:.0f} is the rule")
    return wrong


def both(folder: pathlib.Path, films: list[list[pathlib.Path]]) -> None:
    """The two halves side by side as one film, and their moments as two sheets, the leaps on their own: without it above, with it below."""
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *[part for scene in CAMERA for part in
                                                            ("-framerate", str(PICTURES_A_SECOND), "-i", str(folder / scene / "%04d.png"))],
                    "-filter_complex", "[0:v]scale=960:540[a];[1:v]scale=960:540[b];[a][b]hstack", "-c:v", "libx264", "-preset", "slow", "-crf", "18",
                    "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(folder / "films" / "camera_both.mp4")], check=True)
    for name, moments in (("camera.jpg", CAMERA_MOMENTS), ("camera_leaps.jpg", CAMERA_LEAPS)):
        whole = Image.new("RGB", (len(moments) * 480, len(films) * 270))
        for row, there in enumerate(films):
            for n, second in enumerate(moments):
                one = there[min(round(second * PICTURES_A_SECOND), len(there) - 1)]
                whole.paste(Image.open(one).convert("RGB").resize((480, 270), Image.Resampling.LANCZOS), (n * 480, row * 270))
        whole.save(folder / "sheets" / name, quality=90)


def a_film(folder: pathlib.Path, scene: str) -> list[pathlib.Path] | None:
    """The scene's pictures as one silent film. None when it has none or leaves some out."""
    there = pictures(folder, scene)
    if not there or missing(there):
        return None
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(folder / scene / "%04d.png"),
                    "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                    str(folder / "films" / f"{scene}.mp4")], check=True)
    return there


def join(root: pathlib.Path, folder: pathlib.Path, of: str, log: str, fine: pathlib.Path | None, only: list[str] | None = None) -> list[str]:
    """Writes what one start of the game gives. Answers what is wrong with it."""
    wrong = []
    if of == "cost":
        return cost(log)
    if of == "stills":
        for name in STILLS:
            if not (folder / "stills" / f"{name}.png").is_file():
                wrong.append(f"no still {name}")
            elif fine:
                (folder / "beside").mkdir(exist_ok=True)
                beside(folder / "stills" / f"{name}.png", fine / f"fine_{name}.png", folder / "beside" / f"{name}.jpg")
                if name in MEASURED:
                    game, blender = skin_to_floor(folder / "stills" / f"{name}.png", name), skin_to_floor(fine / f"room_{name}.png", name)
                    print(f"{name}: its skin is {game:.2f} times as bright as the floor in the game, {blender:.2f} times in Blender")
                    if not blender / MOST_TIMES <= game <= blender * MOST_TIMES:
                        wrong.append(f"{name}: skin against floor {game:.2f} in the game and {blender:.2f} in Blender")
        return wrong
    for name in ("films", "sheets"):
        (folder / name).mkdir(exist_ok=True)
    if of == "fight":
        there = a_film(folder, "fight")
        if there is None:
            return ["fight: no picture, or pictures are missing between"]
        blows = 0
        for n, (words, picture) in enumerate(named(log)):
            if words == "fight" and (blows := blows + 1) > BLOW_SHEETS:
                continue
            title = re.sub(r"[^A-Za-z0-9]+", "_", words).strip("_")[:40]
            sheet(there, title, picture).save(folder / "sheets" / f"{n + 1:02d}_{title}.png")
        print(f"fight: {len(there)} pictures, {len(named(log))} things named")
        for needed in ("Devour 2", "Devour 3", "phase 2", "phase 3", "it dies"):
            if not any(words.startswith(needed) for words, _ in named(log)):
                wrong.append(f"the fight never said '{needed}'")
        return wrong
    if of == "camera":
        films = [a_film(folder, scene) for scene in CAMERA]
        if None in films:
            return ["camera: no picture, or pictures are missing between"]
        both(folder, films)
        print(f"camera: {' and '.join(str(len(there)) for there in films)} pictures")
        return looks(log) + ([] if len(films[0]) == len(films[1]) else ["camera: the two halves are not equally long"])
    landed: dict[str, list[int]] = {}
    for scene, picture in re.findall(r"VOID NEXUS FILM: BLOW (\w+) (\d+)", log):
        landed.setdefault(scene, []).append(int(picture))
    for scene in only or movements(root):
        there = a_film(folder, scene)
        if there is None:
            wrong.append(f"{scene}: no picture, or pictures are missing between")
            continue
        for n, blow in enumerate(landed.get(scene, [])):
            sheet(there, scene, blow).save(folder / "sheets" / f"{scene}_{n + 1:02d}.png")
        print(f"{scene}: {len(there)} pictures, {len(landed.get(scene, []))} blows")
    return wrong


def game(root: pathlib.Path, folder: pathlib.Path, of: str, only: str = "") -> str:
    """One start of the game. Answers what it wrote into its log."""
    started = subprocess.Popen(command(root, folder, of, only))
    give_up = time.monotonic() + MOST_SECONDS
    while started.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if started.poll() is None:
        started.terminate()
        started.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    written = folder / "logs" / f"{only}.log" if only else folder / "film.log"
    log = written.read_text(encoding="utf-8", errors="replace") if written.is_file() else ""
    print("\n".join(line.rstrip() for line in re.findall(SAID, log)) or f"THE GAME SAID NOTHING{' of ' + only if only else ''}.")
    return log


def film(root: pathlib.Path, folder: pathlib.Path, of: str, fine: pathlib.Path | None, only: list[str] | None = None) -> bool:
    """One of the five, in a folder of its own. `moves` starts a game for each movement, or for each of `only`."""
    which = (only or movements(root)) if of == "moves" else []
    folder.mkdir(parents=True, exist_ok=True)
    for scene in which or ([of] if of in ("fight", "stills") else CAMERA if of == "camera" else []):
        (folder / scene).mkdir(parents=True)
    for name in ("logs", "users") if which else ():
        (folder / name).mkdir()
    logs = [game(root, folder, of, one) for one in which] if which else [game(root, folder, of)]
    wrong = [f"{one}: its game did not say that it was done" for one, log in zip(which, logs, strict=False) if DONE not in log]
    wrong += join(root, folder, of, "\n".join(logs), fine, which)
    for line in wrong:
        print(f"WRONG: {line}")
    return all(DONE in log for log in logs) and not wrong


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--of", default=",".join(OF))
    parser.add_argument("--fine", type=pathlib.Path, help="the folder with the approved model's pictures, to lay the stills beside")
    parser.add_argument("--only", default="", help="of `moves` only these movements, by their names with commas between")
    asked = parser.parse_args(argv)
    root, folder, which = asked.root.resolve(), asked.folder.resolve(), asked.of.split(",")
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    if unknown := [of for of in which if of not in OF]:
        parser.error(f"no such film: {', '.join(unknown)}")
    if any((folder / of).exists() for of in which):
        parser.error("the folder holds an earlier film; name a new or empty one")
    only = [name for name in asked.only.split(",") if name]
    if unknown := [name for name in only if name not in movements(root)]:
        parser.error(f"no such movement: {', '.join(unknown)}")
    wanted = [f"fine_{name}.png" for name in STILLS] + [f"room_{name}.png" for name in MEASURED]
    if asked.fine and (gone := [name for name in wanted if not (asked.fine / name).is_file()]):
        parser.error(f"the approved model's pictures are not there: {', '.join(gone)}")
    wait_until_nobody_plays()
    return 0 if all([film(root, folder / of, of, asked.fine, only) for of in which]) else 1


if __name__ == "__main__":
    sys.exit(main())
