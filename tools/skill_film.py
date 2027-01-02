"""Film the Demonic Dagger's five skills in play, before and after their own effects, side by side.

    python tools/skill_film.py run <worktree root> <a new or empty folder>
    python tools/skill_film.py join <a folder a run filled>        # the films again, without the game
    python tools/skill_film.py show <worktree root> <a new or empty folder>    # one film: all of it, then all of it closer
    python tools/skill_film.py parts <worktree root> <a new or empty folder> <a film's list>    # one film of any damage type's weapons

`show` plays every skill with its own effect and movement at the game's camera, and right after it the same skill with the camera as
near as the wheel brings it and at a third of the speed; at the end the player strikes while it walks sideways and backward. One MP4,
`films/the_dagger.mp4`, of under a minute.

`parts` joins the seconds that a JSON file names, in its order, from the scenes of one damage type and any of its weapons:
    {"type": "Death", "file": "death_1", "at_most": 30, "parts": [
        {"weapon": "Dagger", "take": "wraith_knife", "says": "Wraith Knife", "mode": "after", "from": 0.2, "to": 2.0}]}
A part of the mode `close` shows at a third of the speed. A list that is longer than its `at_most` seconds is refused before the game
starts. The game is started once for each weapon. With `"right_hand": "Sword"` in every part of a weapon, that one is worn in the right hand
and the part's own in the left. With `"own_bodies": true` beside `parts` hounds stand where the scenes ask for a bought body: for a folder without those.

THE PLAYER'S OWN FIGURE IN PLAY: `"look": "<Face>,<height cm>,<weight>,<muscle>,<hair>,<hair colour>,<beard>,<skin tone>,<eye colour>"`
beside `parts` gives the player that look (`CataclysmPlayerFigure::Dress`) and adds the scenes `in_play` and `in_play_near` to the
weapon's own: it stands, turns, runs, strikes, is struck, changes its weapon, strikes with its fists, dies, comes back and takes the
stairs. `"kept": 0.5` has the weapon it holds drawn in that condition (0 beaten, 1 pristine), and `"wears": "Head_Helm,Chest_Cuirass"` beside it puts those item bases on, and the figure shows their pieces
(`CataclysmPlayerFigure::ShownFor`). `"plugins": ["MetaHumanCharacter", "MetaHumanCrowd"]` starts the game with engine plug-ins the project leaves off, which the
looks' materials lie in until they are copies of our own. A run whose log says that a material is drawn grey (`GREY_MATERIAL`) fails:
only a game run shows it, the editor sets the missing flag by itself.

THE FILM STANDS ON THE GAME'S OWN FLOOR, whose dark stone is `Content/Models/Dungeon`. `STONE` is the older, paler one of our own pictures
(`tools/generate_film_stone.py`), from the days when the game's floor was bright grey blocks. It is laid only when `CATACLYSM_FILMS_ON_PALE_STONE` is set,
to compare with a film from before 2026-12-25: on it a floor's darkening looks far stronger than a player sees it.

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. The game is started
once with `-CataclysmSkillFilm=<folder>` (`CataclysmSkillFilm.cpp` says what is in each scene) and quits by itself. Only a game
this script started is ever ended by it. Then `ffmpeg` joins the pictures: for each skill one MP4 at 30 pictures a second and
one GIF, each under 10 MB, in `<folder>/films`, and beside them one picture of an enemy's warning under all five skills.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: no picture of a bought pack's effect may go into it.

"BEFORE" IS TRUE ONLY WHERE THE OLDER PACKS ARE. Today's burst and swing are drawn with `Vefects` and `Knife_light`; without
their files they draw nothing, so a run is refused when those are missing.
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import shutil
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from PIL import Image, ImageDraw, ImageFont

MAP = "/Game/Maps/L_Dungeon"
#: Rendered at this size; the camera sees the same width of floor at any size of this shape.
WIDTH, HEIGHT = 1280, 720
#: In the film each half is this large.
HALF = (960, 540)
PICTURES_A_SECOND = 30
MOST_BYTES = 10_000_000
MOST_SECONDS = 2700.0
MODES = ("before", "after", "warned")
SHOWN = ("after", "close")
#: Filmed by `show` only.
WALKING = "walking"
#: The near half has this many pictures of each second of play, and which seconds of each skill it shows: those round its blows.
NEAR_PICTURES_A_SECOND = 90
NEAR = {"emberpierce": ((0.25, 1.35),), "ashwalk": ((0.25, 1.25),), "echo": ((0.25, 0.85), (1.7, 2.5)),
        "everywhere_at_once": ((0.25, 2.2),), "slipstream": ((0.25, 0.85), (1.85, 2.75)), "walking": ((0.1, 1.5),)}
#: The older films' floor and walls, and what must be set for them to be laid.
STONE = ("Film/M_Film_Floor", "Film/M_Film_Wall")
ON_PALE_STONE = "CATACLYSM_FILMS_ON_PALE_STONE"
#: Each film's name in the game's command, and what the owner reads on it.
TAKES = {"emberpierce": "Emberpierce", "ashwalk": "Ashwalk", "echo": "Echo", "everywhere_at_once": "Everywhere at Once",
         "slipstream": "Slipstream"}
#: When the warning is shown, in seconds: while the skill's fire is largest. NOT THE BRIGHTEST PICTURE, which was tried: the floor
#: is as bright as fire, and in the picture in which the user moves the camera's jump blurs everything.
WARNED_AT = {"emberpierce": 0.8, "ashwalk": 0.5, "echo": 1.93, "everywhere_at_once": 1.4, "slipstream": 1.4}
#: What today's drawing is made of, one file of each.
OLDER_PACKS = ("Vefects/Easy_Shockwaves_VFX/Shared/Meshes/SM_VFX_In_Out_Cyl_01.uasset", "Knife_light/Mesh/SM_slash.uasset")
#: What the game's log says when it draws the engine's grey in place of a material: one that lacks the flag for skeletal meshes or
#: for morph targets, or one that did not compile.
GREY_MATERIAL = ("missing usage flag", "Failed to compile Material")
#: From the best to the smallest: tried in this order until the file is small enough.
MP4_QUALITY = (17, 20, 23, 27, 31)
GIF_SIZES = ((1200, 25), (1200, 20), (960, 20), (960, 15), (800, 15), (640, 12))


def stone(root: pathlib.Path) -> str:
    """The words that lay the older stone. None, so that the film stands on the game's own floor, unless it is asked for and its files are here."""
    if not os.environ.get(ON_PALE_STONE) or not all((root / "game" / "Content" / f"{one}.uasset").is_file() for one in STONE):
        return ""
    floor, walls = (f"/Game/{one}.{one.rsplit('/', 1)[1]}" for one in STONE)
    return f"-CataclysmSkillFilmFloor={floor} -CataclysmSkillFilmWalls={walls} "


def play(root: pathlib.Path, folder: pathlib.Path, modes: tuple[str, ...], takes: str = "", more: str = "") -> str:
    """Start the game once, with `more` options, and wait until it has quit. Answers its log."""
    log = folder / "film.log"
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={HEIGHT} '
        # A FILM WAITS for what it shows; the game does not (`FCataclysmReadyAssets`), and would leave out the first use's.
        f'-unattended -nosplash -nosound -dpcvars=Cataclysm.LoadLooksAhead=0 -CataclysmSkillFilmModes={",".join(modes)} {f"-CataclysmSkillFilmTakes={takes} " if takes else ""}{more and more + " "}{stone(root)}-FixedSeed -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'"-CataclysmSkillFilm={folder.as_posix()}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def pictures(folder: pathlib.Path, mode: str, take: str) -> list[pathlib.Path]:
    return sorted((folder / mode / take).glob("*.png"))


def missing(numbers: list[pathlib.Path]) -> list[int]:
    """The numbers a row of pictures leaves out, up to its last."""
    there = {int(one.stem) for one in numbers}
    return [n for n in range(max(there, default=-1) + 1) if n not in there]


def letters(size: int) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    return ImageFont.load_default(size)


def beside(left: Image.Image, right: Image.Image, name: str) -> Image.Image:
    """One picture of a film: before on the left, after on the right."""
    whole = Image.new("RGB", (HALF[0] * 2, HALF[1]))
    for at, (one, says) in enumerate(((left, f"{name}: before"), (right, f"{name}: after"))):
        half = one.convert("RGB").resize(HALF, Image.Resampling.LANCZOS)
        ImageDraw.Draw(half).text((16, 12), says, fill="white", font=letters(26), stroke_width=2, stroke_fill="black")
        whole.paste(half, (at * HALF[0], 0))
    ImageDraw.Draw(whole).line((HALF[0], 0, HALF[0], HALF[1]), fill="black", width=4)
    return whole


def ffmpeg(*words: str) -> None:
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *words], check=True)


def first_small_enough(file: pathlib.Path, tries, make) -> bool:
    """Make the file with each setting in turn until it is under the limit."""
    for one in tries:
        make(one)
        if file.stat().st_size < MOST_BYTES:
            print(f"{file}: {file.stat().st_size / 1e6:.1f} MB, made with {one}")
            return True
    print(f"{file} is still {file.stat().st_size / 1e6:.1f} MB with the smallest setting")
    return False


def film(folder: pathlib.Path, take: str) -> bool:
    """The MP4 and the GIF of one skill. False when pictures are missing or a file stays too large."""
    before, after = pictures(folder, "before", take), pictures(folder, "after", take)
    gaps = missing(before) + missing(after)
    if not before or len(before) != len(after) or gaps:
        print(f"{take}: {len(before)} pictures before and {len(after)} after, {len(gaps)} missing between. No film.")
        return False
    joined = folder / "joined" / take
    shutil.rmtree(joined, ignore_errors=True)
    joined.mkdir(parents=True)
    for n, (left, right) in enumerate(zip(before, after, strict=True)):
        with Image.open(left) as one, Image.open(right) as other:
            beside(one, other, TAKES[take]).save(joined / f"{n:04d}.png", compress_level=1)
    films = folder / "films"
    films.mkdir(exist_ok=True)
    source = ("-framerate", str(PICTURES_A_SECOND), "-i", str(joined / "%04d.png"))
    mp4, gif = films / f"{take}.mp4", films / f"{take}.gif"
    small = first_small_enough(mp4, MP4_QUALITY, lambda crf: ffmpeg(
        *source, "-c:v", "libx264", "-preset", "slow", "-crf", str(crf), "-pix_fmt", "yuv420p", "-movflags", "+faststart",
        str(mp4)))
    return first_small_enough(gif, GIF_SIZES, lambda size: ffmpeg(
        *source, "-vf", f"fps={size[1]},scale={size[0]}:-1:flags=lanczos,split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=bayer",
        str(gif))) and small


def warnings(folder: pathlib.Path) -> bool:
    """An enemy's warning under each of the five, while its fire is largest, on one sheet."""
    sheet = Image.new("RGB", (2 * WIDTH, 3 * HEIGHT))
    for n, (take, name) in enumerate(TAKES.items()):
        chosen = folder / "warned" / take / f"{round(WARNED_AT[take] * PICTURES_A_SECOND):04d}.png"
        if not chosen.is_file():
            print(f"{take}: no picture with a warning at {WARNED_AT[take]} s")
            return False
        with Image.open(chosen) as one:
            whole = one.convert("RGB").resize((WIDTH, HEIGHT))
        ImageDraw.Draw(whole).text((20, 16), f"{name}, {int(chosen.stem) / PICTURES_A_SECOND:.2f} s", fill="white",
                                   font=letters(34), stroke_width=2, stroke_fill="black")
        sheet.paste(whole, ((n % 2) * WIDTH, (n // 2) * HEIGHT))
    (folder / "films").mkdir(exist_ok=True)
    sheet.save(folder / "films" / "an_enemys_warning_under_all_five.png")
    return True


def join(folder: pathlib.Path) -> int:
    done = [film(folder, take) for take in TAKES]
    seen = warnings(folder)
    print(f"{sum(done)} of {len(TAKES)} skills have both films; the warning's picture is {'there' if seen else 'MISSING'}")
    return 0 if all(done) and seen else 1


def near(there: list[pathlib.Path], take: str) -> list[pathlib.Path]:
    """The pictures round this take's blows."""
    return [one for start, end in NEAR[take] for one in there
            if start * NEAR_PICTURES_A_SECOND <= int(one.stem) <= end * NEAR_PICTURES_A_SECOND]


def seconds_shown(part: dict) -> float:
    """How long a part of a film's list is on the screen."""
    return (part["to"] - part["from"]) * (NEAR_PICTURES_A_SECOND / PICTURES_A_SECOND if part["mode"] == "close" else 1)


def join_parts(folder: pathlib.Path, film: dict) -> bool:
    """The film of a list, from the pictures in `<folder>/<weapon>`. False when a picture is missing or the file stays too large."""
    joined = folder / "joined"
    shutil.rmtree(joined, ignore_errors=True)
    joined.mkdir(parents=True)
    count = 0
    for part in film["parts"]:
        rate = NEAR_PICTURES_A_SECOND if part["mode"] == "close" else PICTURES_A_SECOND
        for n in range(round(part["from"] * rate), round(part["to"] * rate)):
            one = folder / part["weapon"] / part["mode"] / part["take"] / f"{n:04d}.png"
            if not one.is_file():
                print(f"{part['weapon']}, {part['take']}, {part['mode']}: no picture at {n / rate:.2f} s. No film.")
                return False
            with Image.open(one) as picture:
                whole = picture.convert("RGB")
            ImageDraw.Draw(whole).text((20, 14), part["says"], fill="white", font=letters(30), stroke_width=2, stroke_fill="black")
            whole.save(joined / f"{count:05d}.png", compress_level=1)
            count += 1
    (folder / "films").mkdir(exist_ok=True)
    print(f"{count / PICTURES_A_SECOND:.1f} seconds")
    return joined_film(joined, folder / "films" / f"{film['file']}.mp4")


def joined_film(joined: pathlib.Path, mp4: pathlib.Path) -> bool:
    """The numbered pictures of a folder as one MP4."""
    return first_small_enough(mp4, MP4_QUALITY, lambda crf: ffmpeg(
        "-framerate", str(PICTURES_A_SECOND), "-i", str(joined / "%05d.png"), "-c:v", "libx264", "-preset", "slow", "-crf", str(crf),
        "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(mp4)))


def run_parts(root: pathlib.Path, folder: pathlib.Path, film: dict) -> int:
    """Plays what a film's list needs, one game for each weapon, and joins it."""
    lasts = sum(seconds_shown(part) for part in film["parts"])
    if lasts > film["at_most"]:
        print(f"The film would last {lasts:.1f} seconds, and its list allows {film['at_most']}")
        return 2
    if not a_folder_of_its_own(folder):
        return 2
    rights = {weapon: {part.get("right_hand") for part in film["parts"] if part["weapon"] == weapon}
              for weapon in dict.fromkeys(part["weapon"] for part in film["parts"])}
    for weapon, right in rights.items():
        if len(right) > 1:
            print(f"The parts of the {weapon} do not agree on the weapon in the right hand")
            return 2
    done = True
    for weapon, (right,) in rights.items():
        its = [part for part in film["parts"] if part["weapon"] == weapon]
        modes, takes = (tuple(dict.fromkeys(part[what] for part in its)) for what in ("mode", "take"))
        for mode in modes:
            for take in takes:
                (folder / weapon / mode / take).mkdir(parents=True)
        log = play(root, folder / weapon, modes, ",".join(takes),
                   f"-CataclysmSkillFilmType={film['type']} -CataclysmSkillFilmWeapon={weapon}"
                   + (f" -CataclysmSkillFilmRightHand={right}" if right else "")
                   + (" -CataclysmSkillFilmOwnBodies" if film.get("own_bodies") else "")
                   + (f" -CataclysmSkillFilmLook={film['look']}" if film.get("look") else "")
                   + (f" -CataclysmSkillFilmWears={film['wears']}" if film.get("wears") else "")
                   + (f" -CataclysmSkillFilmKept={film['kept']}" if "kept" in film else "")
                   + (f" -EnablePlugins={','.join(film['plugins'])}" if film.get("plugins") else ""))
        print("\n".join(line[-300:] for line in log.splitlines() if "SKILL FILM" in line and "ACT" not in line and "BODY" not in line))
        grey = grey_materials(log)
        if grey:
            print(f"{weapon}: {len(grey)} lines of the log say that a material is drawn grey. The first:\n" + "\n".join(grey[:5]))
        done = done and "SKILL FILM: done" in log and not grey
    return 0 if join_parts(folder, film) and done else 1


def grey_materials(log: str) -> list[str]:
    """The lines of a game's log that say a material is drawn as the engine's grey."""
    return [line[-300:] for line in log.splitlines() if any(sign in line for sign in GREY_MATERIAL)]


def a_folder_of_its_own(folder: pathlib.Path) -> bool:
    """Whether pictures may go there: outside the repository, and nothing in it yet."""
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return False
    if folder.exists() and any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return False
    return True


def show(folder: pathlib.Path) -> bool:
    """Each take at the game's camera, and after it the same near and slower."""
    joined = folder / "joined" / "all"
    shutil.rmtree(joined, ignore_errors=True)
    joined.mkdir(parents=True)
    count = 0
    for take, name in (*TAKES.items(), (WALKING, "Basic attack and Emberpierce, walking sideways and backward")):
        for mode in SHOWN:
            there = pictures(folder, mode, take)
            if not there or missing(there):
                print(f"{take}, {mode}: {len(there)} pictures, {len(missing(there))} missing between. No film.")
                return False
            for one in near(there, take) if mode == "close" else there:
                with Image.open(one) as picture:
                    whole = picture.convert("RGB")
                says = f"{name}, near, at a third of the speed" if mode == "close" else name
                ImageDraw.Draw(whole).text((20, 14), says, fill="white", font=letters(30), stroke_width=2, stroke_fill="black")
                whole.save(joined / f"{count:05d}.png", compress_level=1)
                count += 1
    (folder / "films").mkdir(exist_ok=True)
    print(f"{count / PICTURES_A_SECOND:.1f} seconds")
    return joined_film(joined, folder / "films" / "the_dagger.mp4")


def run(root: pathlib.Path, folder: pathlib.Path, modes: tuple[str, ...] = MODES) -> int:
    if not a_folder_of_its_own(folder):
        return 2
    lacking = [pack for pack in OLDER_PACKS if not (root / "game" / "Content" / pack).is_file()]
    if lacking and "before" in modes:
        print(f"Without {', '.join(lacking)} the film before would show less than the game draws today")
        return 2
    for mode in modes:
        for take in (*TAKES, WALKING):
            (folder / mode / take).mkdir(parents=True)
    log = play(root, folder, modes)
    print("\n".join(line[-300:] for line in log.splitlines() if "SKILL FILM" in line and "ACT" not in line))
    joined = join(folder) if modes == MODES else 0 if show(folder) else 1
    return joined if "SKILL FILM: done" in log else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    for word in ("run", "show", "parts"):
        one = what.add_parser(word)
        one.add_argument("root", type=pathlib.Path)
        one.add_argument("folder", type=pathlib.Path)
        if word == "parts":
            one.add_argument("list", type=pathlib.Path)
    what.add_parser("join").add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    if asked.what == "join":
        return join(asked.folder.resolve())
    if asked.what == "parts":
        return run_parts(asked.root.resolve(), asked.folder.resolve(), json.loads(asked.list.read_text(encoding="utf-8")))
    return run(asked.root.resolve(), asked.folder.resolve(), SHOWN if asked.what == "show" else MODES)


if __name__ == "__main__":
    sys.exit(main())
