"""Films the player's own bodies and looks in the sandbox: the sliders' bodies beside the grey figure, six people as a look makes them,
the lists of colours, the hairstyles, and the small pictures on the buttons of the character's screen.

    python tools/player_body_film.py <worktree root> <a new or empty folder> --sliders
    python tools/player_body_film.py <worktree root> <a new or empty folder> --people [--plugins MetaHumanCharacter,MetaHumanCrowd]
    python tools/player_body_film.py <worktree root> <a new or empty folder> --lists [--plugins MetaHumanCharacter,MetaHumanCrowd]
    python tools/player_body_film.py <worktree root> <a new or empty folder> --hairs [--plugins MetaHumanCharacter,MetaHumanCrowd]
    python tools/player_body_film.py <worktree root> <a new or empty folder> --buttons [--kinds Face,Neck]
    python tools/player_body_film.py <worktree root> <a new or empty folder> --gear [--set Leather|Robes|Mail|Shell|Bone] [--condition 0.5]

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build of this branch and after
`tools/generate_slider_bodies.py` and `tools/generate_player_looks.py` have made the bodies and what a look chooses. The game is
started once, without a window and without sound, with `-CataclysmPlayerBodies=<folder>` (`CataclysmPlayerBodies.cpp` says what is in
each picture) and quits by itself. Only a game this script started is ever ended by it.

IT FILMS ONE OF SIX THINGS, and which is said by `--sliders`, `--people`, `--lists`, `--hairs`, `--buttons` or `--gear`. WITHOUT ONE OF THEM it prints this,
starts nothing and answers 2: the game films nothing without one either, and says so as an error.

IT TAKES NOTHING WHILE SOMEBODY PLAYS (`body_shots.py`). It answers 0 only when the game said it was done and logged no error.
`--plugins` starts the game with engine plug-ins the project leaves off. No film needs it since the looks' materials are copies of
our own (`generate_player_looks.py`); it stays for comparing a film with the plug-ins against one without.

WITH `--sliders` IT FILMS THE SLIDERS' BODIES (`tools/generate_slider_bodies.py`, `CataclysmPlayerFigure::Dress`), in grey with painted
underclothes, at 1920 x 1080: each of SLIDER_PLACES beside the grey figure in the same picture of the same clip, as
`<Place>_<moment>_game.png` (the game's camera) and `<Place>_<moment>_near.png` (a figure about 700 pixels high), for the moments
SLIDER_MOMENTS: standing, running with one foot in the air, running with the arms at their widest, the top of a one-handed swing,
both hands on a weapon. `sliders_<moment>_<game|near>.jpg` lays the seven places of a moment side by side. `sliders_measured.txt`
is the table: joints against the grey figure's, the fingers of a hand that holds against the weapon's shaft, the left palm against
its place on a two-handed weapon in every two-handed basic attack, feet against the floor (and how far each ran), an arm's skin in
the trunk, and what the morph targets cost on the graphics card. Nothing in it fails the run.

CATACLYSM_SHOTS_SIZE=1280x720 takes the pictures at another size than the one named here.

WITH `--gear` IT FILMS PEOPLE IN GEAR (`CataclysmPlayerFigure::WornOf`, `Geared` in `CataclysmPlayerBodies.cpp`), at 2560 x 1080 in the
sandbox's sun: the thinnest and the heaviest man and woman in the whole iron set, and a man and a woman with the helm alone, the
chest piece alone and the boots alone over the linen. Of each: `gear_<who>_figure.png`, `_behind.png` (three quarters from behind)
and `_game.png` (as the game's camera sees it). `gear.jpg` lays them side by side, a row a view. The run does not count when the
game says that somebody "does not wear" a piece. `--set Leather`, `Robes`, `Mail`, `Shell` and `Bone` film those sets instead: both sexes thin, in the middle,
and heavy and muscular, and each of them running too (`gear_<who>_run.mp4`).
`--condition 0.5` draws every piece as worn as an item of that condition (0 beaten to 1 pristine, `CataclysmPlayerFigure::ConditionFor`; 0.6 without it), and its
pictures are named for it (`gear_<who>_c0.5_figure.png`).

WITH `--people` IT FILMS SIX PEOPLE AS A LOOK MAKES THEM (`tools/generate_player_looks.py`, `CataclysmPlayerFigure::Dress`): every face
once, each at another place of the sliders and with another hair, hair colour, skin tone and eye colour, at 2560 x 1080, in the
sandbox's sun and then in a dark hall with one warm lamp from the front left and one cold from behind. Of each person and light:
`people_<light>_<Face>_head_front.png`, `_head_behind.png` (three quarters from behind), `_figure.png` and `_game.png` (as the game's
camera sees it). `people_sun.jpg` and `people_hall.jpg` lay the six side by side, a row a view. The run does not count when the game
says that a person's look "is not there in full".

WITH `--lists` IT FILMS THE THREE LISTS OF COLOURS ON ONE FACE, in the same two lights and at the same size: every skin tone, hair
colour and eye colour, `lists_<light>_<skin|hair|eyes>_<Name>.png`, and lays each list in one row with its names:
`lists_<light>_<list>.jpg`. `lists_measured.json` holds the colour of each skin and hair as the sun's picture shows it, for the
buttons' swatches in `CataclysmCharacterLook.cpp`.

WITH `--hairs` IT FILMS EVERY HAIRSTYLE on a man and on a woman and every beard on the man, in the sun, at 1280 x 720: the head from
the front, the side and behind, and as the game's camera sees it (`hairs_<Sex>_<Hair>_<view>.png`, `hairs_Beard_<Beard>_<view>.png`),
and lays them out, twelve to a sheet with their names: `hairs_<Sex>_<n>.jpg`, `hairs_Beard_1.jpg`.

WITH `--buttons` IT MAKES THE PICTURES ON THE BUTTONS OF THE CHARACTER'S SCREEN, at 1920 x 1080 in the dark hall, all from one camera
level with the head, the head turned half to the lamp: every face of both lists in its skin with the hair pulled back
(`buttons_Face_<Face>.png`), every beard on a man's face (`buttons_Beard_<Beard>.png`), every hairstyle in brown on a woman's head in
plain grey (`buttons_Hair_<Hair>.png`). The game says for each picture where the head's bone lies in it and how many pixels a
centimetre is; by that line the button's square is cut (BUTTON_CUTS: a hairstyle with the shoulders, so that long hair shows its
length; a face with its neck; a beard nearer), black is lifted to the screen's dark ground and the square is written 128 pixels
wide as `pictures/T_<Kind>_<Name>.png`: `tools/generate_player_looks.py` (its part `Pictures`) brings a folder of those into the
game. `buttons_<Kind>.jpg` lays a kind's pictures in rows with their names, and `buttons_<Kind>_64.jpg` at half the size, as small
as a button may get. `--kinds Face,Neck` films those kinds alone, into this folder alone. BEFORE SUCH A FOLDER'S PICTURES GO INTO THE GAME, lay them
beside all the others in one work folder: the part `Pictures` of `generate_player_looks.py` deletes every button's picture the
game has and brings in only what that folder holds. The kind `Neck`
is no button: a man and a woman without hair in the first, fourth and last skin tone (`buttons_Neck_<Sex>_<Tone>.png`,
`buttons_Neck.jpg`), and the colour of throat, shoulder and chest of each is printed.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: the bodies are Epic's MetaHuman files.
"""
from __future__ import annotations

import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

from body_shots import PICTURES_A_SECOND, nobody_plays_for_a_minute
from effect_shots import EDITOR, outside_the_repository

MAP = "/Game/Maps/L_Sandbox"
SAID = "PLAYER BODIES"
MOST_SECONDS = 2700.0
#: The folders whose materials a film shows: the bodies, and what they wear.
HOMES = ("PlayerBodies", "PlayerGear")
#: The views of somebody in gear, as `TheGear` in `CataclysmPlayerBodies.cpp` names them.
GEAR_VIEWS = ("figure", "behind", "game", "run")


def command(root: pathlib.Path, folder: pathlib.Path, size: str, plugins: tuple = (), sliders: bool = False, people: bool = False,
            lists: bool = False, hairs: bool = False, buttons: bool = False, kinds: str = "", gear: bool = False, of: str = "", kept: str = "") -> str:
    """The line the game is started with. `plugins` are engine plug-ins the project leaves off; the looks' materials are copies of our own
    and need none. Without one of the five that say what to film, the game films nothing and says so as an error.
    `kinds` names the kinds of button pictures to film, with commas; empty is all. `of` names the set of gear; empty is the iron set. `kept` is the condition its pieces are drawn at."""
    width, height = (int(one) for one in size.split("x"))
    return (f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={width} -ResY={height} '
            f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={folder / "film.log"}" '
            f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmPlayerBodies={folder.as_posix()}"'
            # A LOOK IS JUDGED WITH EVERY PICTURE LOADED IN FULL: the game loads the fine levels of a texture over time, and a look is
            # over in a second of the clock, so the first faces came out softer than they are (2026-12-30).
            + (" -CataclysmPlayerBodiesSliders -NoTextureStreaming" if sliders else "") + (" -CataclysmPlayerBodiesPeople -NoTextureStreaming" if people else "")
            + (" -CataclysmPlayerBodiesLists -NoTextureStreaming" if lists else "") + (" -CataclysmPlayerBodiesHairs -NoTextureStreaming" if hairs else "")
            + (" -CataclysmPlayerBodiesButtons -NoTextureStreaming" if buttons else "") + (f" -CataclysmPlayerBodiesButtonKinds={kinds}" if buttons and kinds else "")
            + (" -CataclysmPlayerBodiesGear -NoTextureStreaming" if gear else "") + (f" -CataclysmPlayerBodiesGearOf={of}" if gear and of else "") + (f" -CataclysmPlayerBodiesCondition={kept}" if gear and kept else "")
            + (f" -EnablePlugins={','.join(plugins)}" if plugins else ""))


def said(log: str) -> list[str]:
    """What the game logged about the bodies, without the log's own start of a line; and every material of the bodies it could not
    compile. The game draws the engine's grey squares in such a material's place and says so nowhere but in its log: every skin of
    the first bodies was so on 2026-12-30, and the run had counted."""
    ours = [line[min(line.index(home) for home in HOMES if home in line):] for line in log.splitlines() if any(home in line for home in HOMES)]
    broken = sorted({line.split(": Failed", 1)[0] for line in ours if "Failed to compile Material" in line})
    # THE SAME GREY, FOR ANOTHER REASON: a material that was not compiled for what it is drawn on. Every hair, beard and brow of the
    # people's first film (2026-12-31) was grey so, their material being Epic's for meshes that stand still, and the run had counted.
    unfit = sorted({line.split("!", 1)[0] for line in ours if "missing usage flag" in line})
    return [*(line[line.index(SAID):] for line in log.splitlines() if SAID in line), *(f"{SAID}: FAILED to compile, and drawn as grey squares: {one}" for one in broken),
            *(f"{SAID}: FAILED, drawn as the engine's grey: {one}" for one in unfit)]


def verdict(lines: list[str]) -> list[str]:
    """Why the run does not count; empty when it does."""
    wrong = [line for line in lines if "FAILED" in line or "is not there" in line or "has no mesh" in line or "does not wear" in line]
    return wrong if any(line.startswith(f"{SAID}: done") for line in lines) else [*wrong, "the game never said it was done"]


def play(root: pathlib.Path, folder: pathlib.Path, plugins: tuple = (), sliders: bool = False, people: bool = False,
         lists: bool = False, hairs: bool = False, buttons: bool = False, kinds: str = "", gear: bool = False, of: str = "", kept: str = "") -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    size = PEOPLE_SIZE if people or lists or gear else SIX_SIZE if sliders or buttons else "1280x720"
    game = subprocess.Popen(command(root, folder, os.environ.get("CATACLYSM_SHOTS_SIZE", size), plugins, sliders, people, lists, hairs, buttons, kinds, gear, of, kept))
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    log = folder / "film.log"
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


#: The size the sliders' bodies are filmed at. The name is of the six builds, which were filmed at it first and are gone.
SIX_SIZE = "1920x1080"
#: The people are filmed as wide as the game is played: the game's camera shows them as the player sees them.
PEOPLE_SIZE = "2560x1080"
#: The people of `People` in `CataclysmPlayerBodies.cpp`, the two lights and the four views of each, in the sheet's order of rows.
PEOPLE = ("ManA", "ManB", "ManC", "WomanA", "WomanB", "WomanC")
PEOPLE_LIGHTS = ("sun", "hall")
#: A view, the part of its picture the sheet shows (left, top, right, bottom as shares) and how large that is on the sheet.
PEOPLE_VIEWS = {"head_front": ((0.34, 0.06, 0.66, 0.94), (520, 603)), "head_front_2048": ((0.34, 0.06, 0.66, 0.94), (520, 603)),
                "head_behind": ((0.34, 0.06, 0.66, 0.94), (520, 603)),
                "figure": ((0.40, 0.02, 0.60, 0.98), (520, 1053)), "game": ((0.40, 0.25, 0.60, 0.75), (520, 548)),
                "head_sun_behind": ((0.34, 0.06, 0.66, 0.94), (520, 603))}
#: The views only the sun has: the head with no picture of it drawn wider than 2048, to lay beside the one above it; and the head
#: against the sun, where the map has it (every other picture has the sun from the front left).
SUN_ONLY = ("head_front_2048", "head_sun_behind")
#: THE ONE SHEET FOR THE OWNER (`people_for_the_owner.jpg`): the six heads in the sun, the six in the hall, the six whole figures.
OWNERS_ROWS = (("sun", "head_front"), ("hall", "head_front"), ("sun", "figure"))


#: The places of the sliders the game films (`SliderPlaces` in `CataclysmPlayerBodies.cpp`) and the moments it takes a still of.
SLIDER_PLACES = ("Man_Middle", "Man_Weight_High", "Man_Weight_Low", "Man_Muscle_High", "Woman_Middle", "Woman_Weight_High", "Woman_Weight_Low")
SLIDER_MOMENTS = ("idle", "run", "run_arms", "swing", "both_hands")
#: The part of a still that goes into a sheet, as shares of its width and height round its middle, and by how much it is made smaller.
SHEET_PART = {"game": (0.26, 0.42, 1.0), "near": (0.5, 1.0, 0.5)}


def slider_sheets(folder: pathlib.Path) -> list:
    """Lays the seven places of each moment side by side, for each of the two cameras: `sliders_<moment>_<game|near>.jpg`. Answers the
    sheets it wrote; a moment with a picture missing gets none."""
    from PIL import Image

    written = []
    for moment in SLIDER_MOMENTS:
        for view, (wide, high, by) in SHEET_PART.items():
            files = [folder / f"{place}_{moment}_{view}.png" for place in SLIDER_PLACES]
            if not all(file.is_file() for file in files):
                continue
            cells = []
            for file in files:
                with Image.open(file) as picture:
                    width, height = picture.size
                    left, top = round(width * (1 - wide) / 2), round(height * (1 - high) / 2)
                    part = picture.convert("RGB").crop((left, top, width - left, height - top))
                    cells.append(part.resize((round(part.width * by), round(part.height * by)), Image.LANCZOS))
            sheet = Image.new("RGB", (sum(cell.width for cell in cells), cells[0].height), (20, 20, 22))
            for number, cell in enumerate(cells):
                sheet.paste(cell, (sum(one.width for one in cells[:number]), 0))
            sheet.save(folder / f"sliders_{moment}_{view}.jpg", quality=90)
            written.append(folder / f"sliders_{moment}_{view}.jpg")
    return written


def people_sheets(folder: pathlib.Path) -> list[pathlib.Path]:
    """THE FIRST SHEET, one for each light (`people_<light>.jpg`): the six people side by side, a row for each view. Answers the sheets
    written; a picture that is missing leaves its place black."""
    from PIL import Image

    from PIL import ImageDraw

    written = []
    wide = max(cell[0] for _, cell in PEOPLE_VIEWS.values())
    sheets = {light: [(light, view) for view in PEOPLE_VIEWS if light == PEOPLE_LIGHTS[0] or view not in SUN_ONLY] for light in PEOPLE_LIGHTS}
    sheets["for_the_owner"] = list(OWNERS_ROWS)
    for title, rows in sheets.items():
        sheet = Image.new("RGB", (wide * len(PEOPLE), sum(PEOPLE_VIEWS[view][1][1] for _, view in rows)))
        down = 0
        for light, view in rows:
            cut, cell = PEOPLE_VIEWS[view]
            for place, person in enumerate(PEOPLE):
                file = folder / f"people_{light}_{person}_{view}.png"
                if file.is_file():
                    with Image.open(file) as picture:
                        part = picture.convert("RGB").crop((int(cut[0] * picture.width), int(cut[1] * picture.height), int(cut[2] * picture.width), int(cut[3] * picture.height)))
                    sheet.paste(part.resize(cell, Image.LANCZOS), (place * wide, down))
            if title == "for_the_owner":
                ImageDraw.Draw(sheet).text((8, down + 6), light, fill=(255, 255, 255))
            down += cell[1]
        sheet.save(folder / f"people_{title}.jpg", quality=92)
        written.append(folder / f"people_{title}.jpg")
    return written


#: The three lists the film shows on one face (`ListsFilmed` in `CataclysmPlayerBodies.cpp`): the list of `character_look_lists`, the
#: part of a picture the sheet shows, how large that is there, and the part whose colour is measured for the button's swatch (none
#: for the eyes, whose iris is too small a part of the picture to be found by its place).
LISTS_FILMED = {"skin": ("AllSkinTones", (0.36, 0.06, 0.64, 0.94), (320, 424), (0.49, 0.535, 0.51, 0.565)),
                "hair": ("AllHairColours", (0.36, 0.06, 0.64, 0.94), (320, 424), (0.438, 0.52, 0.452, 0.60)),
                "eyes": ("AllEyeColours", (0.2, 0.2, 0.8, 0.8), (480, 203), None)}


def list_sheets(folder: pathlib.Path) -> tuple[list[pathlib.Path], dict]:
    """A SHEET FOR EACH LIST AND LIGHT (`lists_<light>_<list>.jpg`): the choices in one row, each under its name. Answers the sheets
    and {list: {name: [red, green, blue]}}, the mean colour of the measured part of each sun's picture, which it also writes to
    `lists_measured.json`. A picture that is missing leaves its place black and has no colour."""
    import json

    from PIL import Image, ImageDraw

    import character_look_lists

    written, measured, in_the_hall = [], {}, {}
    for light in PEOPLE_LIGHTS:
        for title, (which, cut, cell, part) in LISTS_FILMED.items():
            names = character_look_lists.names(which)
            sheet = Image.new("RGB", (cell[0] * len(names), cell[1] + 22))
            for place, name in enumerate(names):
                file = folder / f"lists_{light}_{title}_{name}.png"
                if file.is_file():
                    with Image.open(file) as picture:
                        whole = picture.convert("RGB")
                    wide, high = whole.size
                    sheet.paste(whole.crop((int(cut[0] * wide), int(cut[1] * high), int(cut[2] * wide), int(cut[3] * high))).resize(cell, Image.LANCZOS), (place * cell[0], 22))
                    if part:
                        mean = whole.crop((int(part[0] * wide), int(part[1] * high), int(part[2] * wide), int(part[3] * high))).resize((1, 1), Image.BOX)
                        (measured if light == PEOPLE_LIGHTS[0] else in_the_hall).setdefault(title, {})[name] = list(mean.getpixel((0, 0)))
                ImageDraw.Draw(sheet).text((place * cell[0] + 6, 5), name, fill=(255, 255, 255))
            sheet.save(folder / f"lists_{light}_{title}.jpg", quality=92)
            written.append(folder / f"lists_{light}_{title}.jpg")
    (folder / "lists_measured.json").write_text(json.dumps(measured, indent=1), encoding="utf-8")
    (folder / "lists_measured_hall.json").write_text(json.dumps(in_the_hall, indent=1), encoding="utf-8")
    return written, measured


#: The four views of a hairstyle (`FourViews` in `CataclysmPlayerBodies.cpp`): the part of a picture a sheet shows.
HAIR_VIEWS = {"front": (0.36, 0.06, 0.64, 0.94), "side": (0.36, 0.06, 0.64, 0.94), "back": (0.36, 0.06, 0.64, 0.94), "game": (0.40, 0.25, 0.60, 0.75)}
HAIR_CELL, HAIRS_A_SHEET = (170, 300), 12


def hair_sheets(folder: pathlib.Path) -> list[pathlib.Path]:
    """THE SHEETS OF THE HAIRSTYLES AND BEARDS (`hairs_<Man|Woman|Beard>_<n>.jpg`): twelve to a sheet, three in a row, each its four
    views side by side under its name. A picture that is missing leaves its place black."""
    from PIL import Image, ImageDraw

    import character_look_lists

    written = []
    wide, high = HAIR_CELL[0] * len(HAIR_VIEWS) + 14, HAIR_CELL[1] + 20
    for who, which in (("Man", "AllHairstyles"), ("Woman", "AllHairstyles"), ("Beard", "AllBeards")):
        names = character_look_lists.names(which)
        for number in range(0, len(names), HAIRS_A_SHEET):
            here = names[number:number + HAIRS_A_SHEET]
            sheet = Image.new("RGB", (wide * 3, high * ((len(here) + 2) // 3)))
            for place, name in enumerate(here):
                left, top = (place % 3) * wide, (place // 3) * high
                for view, (title, cut) in enumerate(HAIR_VIEWS.items()):
                    file = folder / f"hairs_{who}_{name}_{title}.png"
                    if file.is_file():
                        with Image.open(file) as picture:
                            whole = picture.convert("RGB")
                        across, down = whole.size
                        part = whole.crop((int(cut[0] * across), int(cut[1] * down), int(cut[2] * across), int(cut[3] * down)))
                        part.thumbnail(HAIR_CELL, Image.LANCZOS)
                        sheet.paste(part, (left + view * HAIR_CELL[0], top + 20))
                ImageDraw.Draw(sheet).text((left + 6, top + 4), name, fill=(255, 255, 255))
            sheet.save(folder / f"hairs_{who}_{number // HAIRS_A_SHEET + 1}.jpg", quality=90)
            written.append(folder / f"hairs_{who}_{number // HAIRS_A_SHEET + 1}.jpg")
    return written


#: A BUTTON'S SQUARE, by its kind: how many centimetres wide it is, and how far its middle lies above the head's bone (the bone lies
#: at the height of the mouth; the crown is some 18 cm above it and the chin 6 cm below). A hairstyle is cut with the shoulders, so
#: that long hair is seen to be long; a face with its neck; a beard from the eyes to under the longest beard.
BUTTON_CUTS = {"Face": (36.0, 3.0), "Beard": (30.0, -3.0), "Hair": (50.0, 2.0)}
#: How wide a button's picture is written, and the dark ground of the character's screen that the hall's black is lifted to.
BUTTON_SIZE, BUTTON_GROUND = 128, (20, 20, 24)
BUTTON_SAID = re.compile(r"button buttons_(\w+?)_(\w+) has its head at (-?[\d.]+) (-?[\d.]+) and (-?[\d.]+) pixels a cm")
#: What of a neck's picture is measured, in centimetres from the head's bone to the picture's right and upward: each a square 3 cm wide.
NECK_PARTS = {"cheek": (0.0, 3.0), "throat": (0.0, -10.0), "shoulder": (11.0, -15.0), "chest": (0.0, -27.0)}


def heads(lines: list[str]) -> dict:
    """{(kind, name): (the head's bone across, down, pixels a centimetre)} as the game said them of its pictures."""
    return {(found[1], found[2]): (float(found[3]), float(found[4]), float(found[5])) for found in map(BUTTON_SAID.search, lines) if found}


def square(head: tuple, wide_cm: float, above_cm: float) -> tuple:
    """The part of a picture (left, top, right, bottom) that is `wide_cm` wide, its middle `above_cm` above the head's bone."""
    across, down, a_cm = head
    half = wide_cm * a_cm / 2.0
    return (round(across - half), round(down - above_cm * a_cm - half), round(across + half), round(down - above_cm * a_cm + half))


def lifted(picture):
    """`picture` with black lifted to the screen's dark ground and what is bright left as it is."""
    from PIL import Image

    return Image.merge("RGB", [band.point(lambda value, ground=ground: round(ground + value * (255 - ground) / 255)) for band, ground in zip(picture.convert("RGB").split(), BUTTON_GROUND, strict=True)])


def button_pictures(folder: pathlib.Path, lines: list[str]) -> tuple[list[pathlib.Path], list[str]]:
    """THE BUTTONS' PICTURES (`pictures/T_<Kind>_<Name>.png`) and the sheets that lay them out, cut from the game's pictures by what
    the game said of each. Answers the sheets and what is wrong: a picture the game named and did not write."""
    from PIL import Image, ImageDraw

    written, wrong, cut = [], [], {}
    (folder / "pictures").mkdir(exist_ok=True)
    for (kind, name), head in heads(lines).items():
        file = folder / f"buttons_{kind}_{name}.png"
        if not file.is_file():
            wrong.append(f"{file.name} was named by the game and is not there")
            continue
        with Image.open(file) as picture:
            whole = picture.convert("RGB")
        if kind in BUTTON_CUTS:
            made = lifted(whole.crop(square(head, *BUTTON_CUTS[kind])).resize((BUTTON_SIZE, BUTTON_SIZE), Image.LANCZOS))
            made.save(folder / "pictures" / f"T_{kind}_{name}.png")
            cut.setdefault(kind, []).append((name, made))
        elif kind == "Neck":
            cut.setdefault(kind, []).append((name, whole.crop(square(head, 56.0, -4.0)).resize((384, 384), Image.LANCZOS)))
            parts = {part: whole.crop(square((head[0] + right * head[2], head[1], head[2]), 3.0, up)).resize((1, 1), Image.BOX).getpixel((0, 0)) for part, (right, up) in NECK_PARTS.items()}
            print(f"neck {name}: " + ", ".join(f"{part} {list(colour)} (red/green {colour[0] / max(colour[1], 1):.2f})" for part, colour in parts.items()))
    for kind, pictures in cut.items():
        for size, ending in ((pictures[0][1].width, ""), *(((64, "_64"),) if kind in BUTTON_CUTS else ())):
            a_row = 8 if size <= BUTTON_SIZE else 3
            sheet = Image.new("RGB", ((size + 4) * a_row, (size + 18) * -(-len(pictures) // a_row)), BUTTON_GROUND)
            for place, (name, picture) in enumerate(pictures):
                left, top = (place % a_row) * (size + 4), (place // a_row) * (size + 18)
                sheet.paste(picture.resize((size, size), Image.LANCZOS), (left, top + 16))
                ImageDraw.Draw(sheet).text((left + 2, top + 2), name[:size // 6], fill=(255, 255, 255))
            sheet.save(folder / f"buttons_{kind}{ending}.jpg", quality=92)
            written.append(folder / f"buttons_{kind}{ending}.jpg")
    return written, wrong


def gear_sheet(folder: pathlib.Path) -> pathlib.Path:
    """`gear.jpg`: everybody the game filmed in gear side by side, a row a view, each cut to the figure's middle third."""
    from PIL import Image

    who = sorted({one.name[len("gear_"):-len("_figure.png")] for one in folder.glob("gear_*_figure.png")})
    cells = [[Image.open(folder / f"gear_{name}_{view}.png").convert("RGB") for name in who if (folder / f"gear_{name}_{view}.png").exists()] for view in GEAR_VIEWS]
    cells = [[one.crop((one.width * 3 // 8, 0, one.width * 5 // 8, one.height)) for one in row] for row in cells if row]
    sheet = Image.new("RGB", (max(sum(one.width for one in row) for row in cells), sum(row[0].height for row in cells)))
    down = 0
    for row in cells:
        across = 0
        for one in row:
            sheet.paste(one, (across, down))
            across += one.width
        down += row[0].height
    sheet.save(folder / "gear.jpg", quality=88)
    return folder / "gear.jpg"


def main(words: list[str]) -> int:
    hairs, words = "--hairs" in words, [word for word in words if word != "--hairs"]
    buttons, words = "--buttons" in words, [word for word in words if word != "--buttons"]
    people, words = "--people" in words, [word for word in words if word != "--people"]
    lists, words = "--lists" in words, [word for word in words if word != "--lists"]
    sliders, words = "--sliders" in words, [word for word in words if word != "--sliders"]
    gear, words = "--gear" in words, [word for word in words if word != "--gear"]
    asked = {"--plugins": "", "--kinds": "", "--set": "", "--condition": ""}
    while len(words) >= 4 and words[-2] in asked:
        asked[words[-2]], words = words[-1], words[:-2]
    # WITHOUT ONE OF THE SIX THE GAME FILMS NOTHING, and says so only after it has started: said here, before anything is started.
    if len(words) != 2 or not (sliders or people or lists or hairs or buttons or gear):
        print(__doc__)
        return 2
    root, folder = (pathlib.Path(word).resolve() for word in words)
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if not nobody_plays_for_a_minute():
        print("Somebody plays the game: no pictures were taken. Start this again when it has been closed.")
        return 3
    lines = said(play(root, folder, tuple(one for one in asked["--plugins"].split(",") if one), sliders,
                      **({"people": True} if people else {}), **({"lists": True} if lists else {}), **({"hairs": True} if hairs else {}),
                      **({"buttons": True, "kinds": asked["--kinds"]} if buttons else {}), **({"gear": True, "of": asked["--set"], "kept": asked["--condition"]} if gear else {})))
    print("\n".join(lines))
    print("\n".join(str(one) for one in sorted(folder.glob("*.png"))))
    for scene in sorted({one.parent for one in folder.glob("*/0000.png")}):
        film = folder / f"{scene.name}.mp4"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(scene / "%04d.png"),
                        "-an", "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(film)], check=True)
        print(f"{film}: {len(list(scene.glob('*.png')))} pictures, {film.stat().st_size / 1e6:.1f} MB")
        # THE PICTURES OF A FILM ARE SOME HUNDRED MEGABYTES, and the film holds them all.
        shutil.rmtree(scene)
    if sliders:
        print("\n".join(str(one) for one in slider_sheets(folder)))
    if people:
        print("\n".join(str(one) for one in people_sheets(folder)))
    if hairs:
        print("\n".join(str(one) for one in hair_sheets(folder)))
    if gear:
        print(gear_sheet(folder))
    if lists:
        sheets, measured = list_sheets(folder)
        print("\n".join(str(one) for one in sheets))
        print("\n".join(f"measured {title} {name}: {colour}" for title, colours in measured.items() for name, colour in colours.items()))
    wrong = verdict(lines)
    if buttons:
        sheets, missing = button_pictures(folder, lines)
        print("\n".join(str(one) for one in [*sorted((folder / "pictures").glob("T_*.png")), *sheets]))
        wrong += missing + ([] if heads(lines) else ["the game named no button's picture"])
    print("\n".join(["DOES NOT COUNT:", *wrong]) if wrong else "The game filmed what it was asked for, said it was done and logged nothing wrong.")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
