"""What a look chooses is made to the agreed names, in Epic's own numbers, and the game and the scripts hold the same tables.

WHY THIS EXISTS. The owner, 2026-12-30: "Let's just do the sliders, give them a bunch of different hairstyles to pick from, skin tones,
eye color, hair color", and of the first people: "maybe you should look up how to do the skin/hair stuff? This approach feels
incorrect". So skin, eyes and hair are Epic's own: a skin tone is a place in the field of Epic's own tool, an eye colour a place in
Epic's picture of iris colours, a hair colour Epic's three numbers of a hair. `tools/generate_player_looks.py` makes the files and
`CataclysmPlayerFigure.cpp` puts them on; a name or a number that differs between the two shows as a grey or wrongly coloured person,
and only in a film. These tests hold the names and the numbers together.

WHAT IS NOT CHECKED: anything inside the editor (the import itself, the copy of Epic's card material), and what anything looks like.
Those are judged on the film's sheets.
"""
from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))

import character_look_lists  # noqa: E402
import generate_player_bodies as six  # noqa: E402
import generate_player_looks as looks  # noqa: E402
import metahuman_bodies as bodies  # noqa: E402
import player_body_film as film  # noqa: E402
import player_hair as hair  # noqa: E402

CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
FIGURE = (CHARACTER / "CataclysmPlayerFigure.cpp").read_text(encoding="utf-8")
FILM = (CHARACTER / "CataclysmPlayerBodies.cpp").read_text(encoding="utf-8")


def one_tone(u: float, first: bool, late: bool) -> dict:
    numbers = {value: 10.0 * u + place for place, value in enumerate(looks.TONE_VALUES)}
    return {"u": u, "v": 0.5, "file": f"Face_{u}.png", "first": first, "head": dict(numbers), "body": dict(numbers),
            "head pictures": {"Color_CHEST": "T_Skin_V1_Chest_BC", "Basecolor": "drawn"} if first else {"Color_CHEST": "T_Skin_V2_Chest_BC"} if late else {},
            "body pictures": {"Basecolor": "T_Skin_V1_Body_BC"} if first else {"Basecolor": "T_Skin_V2_Body_BC"} if late else {}}


def made_up(folder: pathlib.Path) -> tuple:
    """Enough of what the earlier steps write for `plan`: two tones a face, one hair, one beard, one face's brows."""
    skins = {face: {"tones": {"Tone1": one_tone(0.1, True, False), "Tone2": one_tone(0.3, False, False), "Tone6": one_tone(0.7, False, True)}} for face in looks.BUILD_OF}
    worn = {"hair": {"S_Updo": {"Woman": {"grooms": ["Hair_S_Updo", "Hair_S_Updo"], "files": ["S_Updo_Woman_L0.fbx"]}}},
            "beards": {"LongFull": {"grooms": ["Beard_L_Full", "Mustache_L_Full"], "files": ["LongFull_L0.fbx"]}},
            "brows": {"ManA": {"grooms": ["Eyebrows_M_Dense"], "files": ["Brows_ManA_L0.fbx"]}}}

    def instances(build: str, numbers: dict, grooms: dict, textures: pathlib.Path) -> dict:
        skin = {"kind": "Head", "numbers": {"rbias": 1.0, "Roughness": 0.4, "Roughness Global Multiply": float(len(build))}, "colours": {},
                "pictures": {"Basecolor": ("file", textures / "old.png", True), "HairAttributeMap": ("groom", "x"), "BeardAttributeMap": ("groom", "y"),
                             "EyebrowsAttributeMap": ("groom", "brows"), "Color_CHEST": ("asset", "/old/chest"), "Cavity_Chest": ("asset", f"/{build}/cavity"),
                             "Normal_CHEST": ("asset", f"/{build}/normal")}}
        body = {"kind": "Body", "numbers": {"rbias": 1.0}, "colours": {}, "pictures": {"Basecolor": ("asset", "/old/body"), "Normal": ("asset", "/n")}}
        eye = {"kind": "Eye", "numbers": {"Iris Primary Color Hue": 0.0, "Pupil": 0.3}, "colours": {}, "pictures": {}}
        plain = {"kind": "Teeth", "numbers": {}, "colours": {}, "pictures": {}}
        return {f"MI_{build}_Head": skin, f"MI_{build}_Body": body, f"MI_{build}_EyeLeft": eye, f"MI_{build}_EyeRight": eye, f"MI_{build}_Teeth": plain,
                f"MI_{build}_Lashes": plain}

    return skins, worn, instances


def test_the_tables_have_the_names_of_the_looks_lists():
    assert list(bodies.TONES) == character_look_lists.names("AllSkinTones")
    assert list(bodies.HAIR_COLOURS) == character_look_lists.names("AllHairColours")
    assert list(looks.EYE_COLOURS) == character_look_lists.names("AllEyeColours")
    # EVERY HAIR AND BEARD THAT HAS CARDS is one the lists name, and every face has brows.
    assert set(hair.HAIRS) <= set(character_look_lists.names("AllHairstyles")) and set(hair.BEARDS) <= set(character_look_lists.names("AllBeards"))
    assert sorted(hair.BROWS) == sorted(face for faces in hair.FACES.values() for face in faces) == sorted(bodies.FACES)
    # THE SIX THAT STOOD FIRST ARE THE SIX BUILDS, and the ones with a skull of their own; the 23 after them wear one of four brows.
    assert sorted(looks.BUILD_OF) == sorted(hair.OWN_SKULL) == sorted(bodies.FIRST_FACES)
    assert {hair.BROWS[face] for face in bodies.MORE_FACES} <= {hair.BROWS[face] for face in bodies.FIRST_FACES}


def test_the_game_colours_hair_with_the_numbers_the_pictures_were_chosen_with():
    table = {name: tuple(float(number) for number in numbers)
             for name, *numbers in re.findall(r'\{TEXT\("(\w+)"\), ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\}', FIGURE)}
    assert table == bodies.HAIR_COLOURS and len(table) == 12
    # SCATTER IS LOW AND GROWS AS A HAIR GROWS LIGHTER: at 1 black hair was crimson, at 0 every hair was black with golden specks.
    assert all(0.0 < scatter <= 0.5 for *_, scatter in table.values())
    assert table["Black"][3] < table["Brown"][3] < table["Blond"][3] < table["White"][3]


def test_the_game_asks_for_the_files_by_the_names_the_script_makes():
    # The first is the copies of Epic's, which the game finds through what is made of them; the last the buttons' pictures, which
    # the character's screen asks for (`CataclysmCharacterLookPanel.cpp`, by `/Game/PlayerBodies/Pictures/T_<Kind>_<Name>`).
    for folder in looks.MADE[1:-1]:
        assert f'TEXT("{looks.ROOT}/{folder}")' in FIGURE, folder
    for name in ('TEXT("MI_%s_Body_%s")', 'TEXT("MI_%s_Head_%s")', 'TEXT("MI_EyeLeft_")', 'TEXT("MI_EyeRight_")', 'TEXT("MI_Teeth")', 'TEXT("MI_Lashes")',
                 'TEXT("T_%s_Baked")', 'TEXT("T_%s_Mustache_Baked")', 'TEXT("SKM_%s_%s")', 'TEXT("SKM_Brows_")', 'TEXT("Face_")'):
        assert name in FIGURE, name
    assert hair.face_morph("ManA") == "Face_ManA"
    # THE NUMBERS THE GAME SETS ARE THE ONES THE COPY OF EPIC'S CARD MATERIAL HAS.
    assert set(looks.WIRES) == {"Scatter", "Backlit"} and 'TEXT("Scatter")' in FIGURE
    assert all(f'TEXT("{place}")' in FIGURE for place in ("PlayerBodySkin", "PlayerHeadSkin", "PlayerEyeLeft", "PlayerEyeRight", "PlayerTeeth", "PlayerLashes"))
    assert not set(looks.MADE) & set(looks.SLIDERS)


def test_a_plan_names_every_file_a_look_can_choose(tmp_path):
    skins, worn, instances = made_up(tmp_path)
    plan = looks.plan(tmp_path, {}, skins, worn, instances)
    root = looks.ROOT
    assert sorted(plan["skins"]) == sorted([f"{root}/Skin/{face}/MI_{face}_Head_{tone}" for face in looks.BUILD_OF for tone in ("Tone1", "Tone2", "Tone6")]
                                           + [f"{root}/Skin/{sex}/MI_{sex}_Body_{tone}" for sex in ("Man", "Woman") for tone in ("Tone1", "Tone2", "Tone6")])
    assert sorted(plan["eyes"]) == sorted(f"{root}/Eyes/MI_{side}_{colour}" for side in ("EyeLeft", "EyeRight") for colour in looks.EYE_COLOURS)
    assert sorted(plan["plain"]) == [f"{root}/Eyes/MI_Lashes", f"{root}/Eyes/MI_Teeth"]
    assert sorted(plan["meshes"]) == [f"{root}/Beards/LongFull/SKM_LongFull", f"{root}/Brows/SKM_Brows_ManA", f"{root}/Hair/S_Updo/SKM_S_Updo_Woman"]
    # NOTHING OF IT IS ON THIS DISK, and the plan says so file by file: the three meshes and the face's picture of each of the three tones.
    assert len(plan["missing"]) == 3 + 3 and all("old.png" not in file for file in plan["missing"])
    (tmp_path / "game" / "Brows").mkdir(parents=True)
    (tmp_path / "game" / "Brows" / "Brows_ManA_L0.fbx").write_bytes(b"")
    assert len(looks.plan(tmp_path, {}, skins, worn, instances)["missing"]) == 5


def test_a_face_that_is_no_build_has_its_own_pictures_and_our_copies_of_epics(tmp_path):
    skins, worn, instances = made_up(tmp_path)
    skins["ManE"] = dict(skins["ManA"])
    worn["brows"]["ManE"] = {"grooms": ["Eyebrows_M_FlatThick"], "files": ["Brows_ManE_L0.fbx"]}
    asked = []

    def with_one_more(build: str, numbers: dict, grooms: dict, textures: pathlib.Path) -> dict:
        made = instances(build, numbers, grooms, textures)
        made[f"MI_{build}_Head"]["pictures"]["Micro"] = ("asset", f"/{build}/micro")
        if build == "ManE":
            asked.append((numbers, textures))
            made["MI_ManE_Head"]["pictures"]["Normal"] = ("file", textures / "ManE_Face_Normal.png", False)
        return made

    said = {"textures": {"ManE": {"Face head_shader": {}}}, "files": [{"file": "ManE_Face_Normal.png"}]}
    plan = looks.plan(tmp_path, {"faces": said}, skins, worn, with_one_more)
    # ITS NUMBERS ARE READ IN THE FORM A BUILD'S ARE, from what the skins' run wrote of it, and its files lie in that run's folder.
    assert asked == [({"textures": said["textures"], "files": said["files"]}, tmp_path / "looks" / "textures")]
    head = plan["skins"][f"{looks.ROOT}/Skin/ManE/MI_ManE_Head_Tone2"]
    stands_on = looks.BUILD_OF[looks.BODY_OF["Man"]]
    assert head["pictures"]["Normal"] == ("file", tmp_path / "looks" / "textures" / "ManE_Face_Normal.png", False)
    assert head["pictures"]["Basecolor"] == ("file", tmp_path / "looks" / "skins" / "Face_0.3.png", True)
    # NO FILE OF THE BODY'S HEAD IS ITS OWN: the colour comes from the tone, and what its own run did not write is named.
    assert plan["not its own"] == {} and "old.png" not in str(head["pictures"])
    bare = looks.plan(tmp_path, {"faces": said}, skins, worn, lambda build, *more: {name: {**here, "pictures": {value: found for value, found in here["pictures"].items()
                                                                                                    if build != "ManE" or value != "Basecolor"}}
                                                                                for name, here in with_one_more(build, *more).items()})
    assert bare["not its own"] == {"ManE": ["Basecolor"]}
    # EVERY PICTURE OF EPIC'S IS THE ONE THE HEAD OF ITS BODY WEARS: our copies hold those, and no other.
    assert head["pictures"]["Micro"] == ("asset", f"/{stands_on}/micro") and head["pictures"]["Cavity_Chest"] == ("asset", f"/{stands_on}/cavity")
    # THE BROWS PAINTED IN ITS SKIN ARE THE BROWS LAID ON IT; hair and beard are painted while the game runs, as on every face.
    assert head["pictures"]["EyebrowsAttributeMap"] == ("groom", f"{looks.GROOMS}/Eyebrows/Eyebrows_M_FlatThick")
    assert head["pictures"]["HairAttributeMap"] == ("asset", looks.NO_PAINT)
    assert [head["numbers"][value] for value in looks.TONE_VALUES] == [3.0 + place for place in range(6)]
    # THE SIX BUILDS' HEADS ARE AS THEY WERE.
    before = looks.plan(tmp_path, {}, {face: skins[face] for face in looks.BUILD_OF}, worn, instances)
    assert all(plan["skins"][asset]["numbers"] == wanted["numbers"] for asset, wanted in before["skins"].items()) and len(plan["skins"]) == len(before["skins"]) + 3
    # SOME FACES ALONE: their heads' skins and their brows, and no body's skin, no eyes.
    alone = looks.plan(tmp_path, {"faces": said}, {"ManE": skins["ManE"]}, worn, with_one_more, ("ManE",))
    assert sorted(alone["skins"]) == [f"{looks.ROOT}/Skin/ManE/MI_ManE_Head_{tone}" for tone in ("Tone1", "Tone2", "Tone6")] and alone["skins"][f"{looks.ROOT}/Skin/ManE/MI_ManE_Head_Tone2"] == head
    assert not alone["eyes"] and not alone["plain"] and [asset for asset in alone["meshes"] if "/Brows/" in asset] == [f"{looks.ROOT}/Brows/SKM_Brows_ManE"]


def test_a_skin_takes_its_tone_from_epics_own_function(tmp_path):
    skins, worn, instances = made_up(tmp_path)
    plan = looks.plan(tmp_path, {}, skins, worn, instances)
    head, late = (plan["skins"][f"{looks.ROOT}/Skin/ManA/MI_ManA_Head_{tone}"] for tone in ("Tone2", "Tone6"))
    body, dark = (plan["skins"][f"{looks.ROOT}/Skin/Man/MI_Man_Body_{tone}"] for tone in ("Tone2", "Tone6"))
    # THE SIX NUMBERS ARE THE TONE'S, in the head and in the body alike; every other number is the face's own.
    assert [head["numbers"][value] for value in looks.TONE_VALUES] == [body["numbers"][value] for value in looks.TONE_VALUES] == [3.0 + place for place in range(6)]
    assert head["numbers"]["Roughness"] == 0.4
    # THE FACE'S COLOUR IS THE PICTURE EPIC'S TOOL DREW IN THAT TONE; the chest's under the neck and the body's own change at the field's middle.
    assert head["pictures"]["Basecolor"] == ("file", tmp_path / "looks" / "skins" / "Face_0.3.png", True)
    assert head["pictures"]["Color_CHEST"] == ("asset", f"{looks.BODY_PICTURES}/T_Skin_V1_Chest_BC") and late["pictures"]["Color_CHEST"][1].endswith("T_Skin_V2_Chest_BC")
    assert body["pictures"]["Basecolor"][1].endswith("T_Skin_V1_Body_BC") and dark["pictures"]["Basecolor"][1].endswith("T_Skin_V2_Body_BC")
    assert body["pictures"]["Normal"] == ("asset", "/n")
    # THE CHEST UNDER A HEAD'S NECK IS DRAWN AS THE BODY IT STANDS ON: a line lay across the chest of two of the first three men.
    stands_on = looks.BUILD_OF[looks.BODY_OF["Man"]]
    assert looks.BUILD_OF["ManA"] != stands_on and head["pictures"]["Cavity_Chest"] == ("asset", f"/{stands_on}/cavity")
    assert head["pictures"]["Normal_CHEST"] == ("asset", f"/{stands_on}/normal") and head["numbers"]["Roughness Global Multiply"] == float(len(stands_on))
    womans = plan["skins"][f"{looks.ROOT}/Skin/WomanC/MI_WomanC_Head_Tone2"]
    assert womans["pictures"]["Cavity_Chest"] == ("asset", f"/{looks.BUILD_OF[looks.BODY_OF['Woman']]}/cavity")
    # HAIR AND BEARD ARE PAINTED AT RUN TIME, so the file has none; the brows are the face's own and stay.
    assert head["pictures"]["HairAttributeMap"] == head["pictures"]["BeardAttributeMap"] == ("asset", looks.NO_PAINT)
    assert head["pictures"]["EyebrowsAttributeMap"] == ("groom", "brows")
    assert all(f'TEXT("{kind}")' in FIGURE for kind in ("Hair", "Beard", "Mustache", "Eyebrows"))


def test_an_eye_colour_is_a_place_in_epics_picture_of_iris_colours():
    base = {"kind": "Eye", "numbers": {"Iris Primary Color Hue": 0.0, "Pupil": 0.3}, "colours": {}, "pictures": {}}
    blue = looks.eye(base, "Blue")
    assert [blue["numbers"][value] for value in looks.EYE_VALUES] == list(looks.EYE_COLOURS["Blue"]) and blue["numbers"]["Pupil"] == 0.3
    assert base["numbers"]["Iris Primary Color Hue"] == 0.0
    # EVERY COLOUR IS ANOTHER PLACE, inside the picture.
    assert len(set(looks.EYE_COLOURS.values())) == len(looks.EYE_COLOURS)
    assert all(0.0 <= number <= 1.0 for values in looks.EYE_COLOURS.values() for number in values[:4])


def test_every_hairstyle_of_the_list_is_cards_and_every_beard_is_cards_or_paint():
    """A NAME OF THE LISTS THAT IS NEITHER would be a button that changes nothing on the head. The four hairstyles of Epic's that are
    paint alone are not in the list (2026-12-31): they read as a shadow on the scalp."""
    styles, beards = character_look_lists.names("AllHairstyles"), character_look_lists.names("AllBeards")
    assert sorted(hair.HAIRS) == sorted(styles[1:]) and not set(hair.PAINTED) & set(styles) and styles[0] == "None"
    assert sorted([*hair.BEARDS, *hair.PAINTED_BEARDS]) == sorted(beards[1:]) and beards[0] == "None"
    assert all(1 <= len(grooms) <= len(hair.PLACES) for grooms in hair.BEARDS.values())
    assert looks.PAINTED_BEARDS == hair.PAINTED_BEARDS
    # EVERY GROOM A BEARD IS MADE OF HAS A FOLDER OF EPIC'S: a goatee lies among the beards, and the import stopped at the first one.
    for groom in [one for grooms in [*hair.BEARDS.values(), *hair.PAINTED_BEARDS.values()] for one in grooms]:
        assert looks.groom_folder(groom).startswith(looks.GROOMS + "/"), groom
    assert looks.groom_folder("Goatee_M_Pointed") == looks.GROOMS + "/Beards/Goatee_M_Pointed"


def test_a_mesh_of_cards_takes_a_near_and_a_far_level_within_the_points_it_may_have():
    """EIGHT MEGABYTES A HAIRSTYLE: Epic's finest level alone is over it, so the near level is the finest that fits with the far one."""
    assert hair.levels_of({0: 46000, 1: 22500, 2: 15400, 3: 6400, 4: 3600}) == [2, 4]
    assert hair.levels_of({0: 9000, 1: 5000, 2: 3000, 3: 1500, 4: 600}) == [0, 4]
    # NOTHING FITS WITH THE FAR ONE: the far one alone. One level only: that one. A step coarser when the file was too large anyway.
    assert hair.levels_of({0: 46000, 1: 29000, 2: 24000}) == [2] and hair.levels_of({1: 100}) == [1] and hair.levels_of({}) == []
    assert hair.levels_of({0: 40000, 1: 32000, 2: 23000, 3: 16000, 4: 9100}) == [3]
    assert hair.levels_of({0: 46000, 1: 22500, 2: 15400, 3: 6400, 4: 3600}, 1) == [3, 4] and hair.levels_of({0: 9000, 4: 600}, 3) == [4]
    # HOW FAR A HAIR MAY LIE FROM ITS HEAD goes by the longest beginning of its name; a beard and brows lie in the skin.
    assert hair.may_lie_off("M_Mohawk_Man") == 3.0 and hair.may_lie_off("M_BobCurly_Woman") == 2.2 and hair.may_lie_off("L_AfroCurly_Man") == 4.5
    assert hair.may_lie_off("S_Updo_Man") == hair.may_lie_off("LongFull") == hair.may_lie_off("Brows_ManA") == hair.ON_ITS_HEAD_CM


def test_the_paint_under_a_hair_is_written_a_quarter_as_wide_as_epics(tmp_path):
    """A COPY OF EPIC'S PICTURE WAS 33 MB A HAIRSTYLE: the file the import brings in is made smaller once, where it lies."""
    from PIL import Image

    Image.new("RGBA", (4096, 4096), (10, 200, 30, 0)).save(tmp_path / "Hair_S_Clean.png")
    Image.new("RGBA", (512, 512), (1, 2, 3, 4)).save(tmp_path / "Beard_M_Stubble.png")
    assert bodies.smaller(tmp_path) == ["Hair_S_Clean.png"] and bodies.smaller(tmp_path) == []
    with Image.open(tmp_path / "Hair_S_Clean.png") as small:
        # EVERY CHANNEL COMES THROUGH AS IT WAS, the fourth too: the skin reads numbers out of them, not a colour.
        assert small.size == (bodies.PAINT_WIDE, bodies.PAINT_WIDE) and small.getpixel((500, 500)) == (10, 200, 30, 0)
    with Image.open(tmp_path / "Beard_M_Stubble.png") as kept:
        assert kept.size == (512, 512)
    assert bodies.GROOM_ASSETS == looks.GROOMS and "compression_settings" in looks.PAINT_SETTINGS and "srgb" in looks.PAINT_SETTINGS


def test_the_film_of_the_hairs_shows_every_hairstyle_and_beard_and_its_sheets_name_them(tmp_path):
    from PIL import Image

    line = film.command(REPO_ROOT, tmp_path, "1280x720", hairs=True)
    assert "-CataclysmPlayerBodiesHairs" in line and "-NoTextureStreaming" in line and "-CataclysmPlayerBodiesLists" not in line
    # THE GAME FILMS THE LISTS THEMSELVES, and the four views are the sheet's.
    assert "CataclysmCharacterLook::Hairstyles()" in FILM and "CataclysmCharacterLook::Beards()" in FILM
    assert all(f'TEXT("_{view}")' in FILM for view in film.HAIR_VIEWS) and 'TEXT("hairs_%s_%s")' in FILM and 'TEXT("hairs_Beard_%s")' in FILM
    Image.new("RGB", (1280, 720), (200, 60, 40)).save(tmp_path / "hairs_Man_S_BrushCut_side.png")
    sheets = film.hair_sheets(tmp_path)
    styles, beards = character_look_lists.names("AllHairstyles"), character_look_lists.names("AllBeards")
    count = -(-len(styles) // film.HAIRS_A_SHEET)
    assert [one.name for one in sheets] == [*(f"hairs_{who}_{n + 1}.jpg" for who in ("Man", "Woman") for n in range(count)),
                                            *(f"hairs_Beard_{n + 1}.jpg" for n in range(-(-len(beards) // film.HAIRS_A_SHEET)))]
    place = styles.index("S_BrushCut")
    assert place < film.HAIRS_A_SHEET
    with Image.open(sheets[0]) as sheet:
        left, top = (place % 3) * (film.HAIR_CELL[0] * 4 + 14), (place // 3) * (film.HAIR_CELL[1] + 20)
        assert sheet.getpixel((left + film.HAIR_CELL[0] + 80, top + 120))[0] > 150 and sheet.getpixel((left + 80, top + 120)) == (0, 0, 0)


def test_a_film_whose_hair_was_the_engines_grey_does_not_count():
    """THE PEOPLE'S FIRST FILM COUNTED WITH EVERY HAIR GREY: the game said so only as a warning of its own in the log."""
    log = ("[2026.12.31-12.08.01:000][ 10]LogMaterial: Warning: Material /Game/PlayerBodies/Hair/S_Updo/MI_S_Updo.MI_S_Updo missing usage flag MorphTargets! "
           "Default Material will be used in game.\n[2026.12.31-12.09.17:000][900]LogCataclysm: Display: PLAYER BODIES: done. the people: 60 steps\n")
    wrong = film.verdict(film.said(log))
    assert len(wrong) == 1 and "MI_S_Updo missing usage flag MorphTargets" in wrong[0]
    assert film.verdict(film.said(log.split("\n", 1)[1])) == []
    # AND THE COPY IS MADE FOR WHAT THE CARDS ARE: a mesh on a skeleton with morph targets.
    assert set(looks.USED_WITH) == {"MATUSAGE_SKELETAL_MESH", "MATUSAGE_MORPH_TARGETS"}


def test_the_film_of_the_lists_shows_every_choice_and_its_sheets_name_them(tmp_path):
    from PIL import Image

    line = film.command(REPO_ROOT, tmp_path, film.PEOPLE_SIZE, lists=True)
    assert "-CataclysmPlayerBodiesLists" in line and "-NoTextureStreaming" in line and "-CataclysmPlayerBodiesPeople" not in line
    # THE GAME FILMS THE LISTS THEMSELVES, so a choice added to one is filmed without a word here; the sheets read the same lists.
    for title, (which, *_) in film.LISTS_FILMED.items():
        assert f'TEXT("{title}"), &CataclysmCharacterLook::' in FILM and which in character_look_lists.LISTS, title
    assert 'TEXT("lists_%s_%s_%s")' in FILM
    Image.new("RGB", (2560, 1080), (190, 140, 120)).save(tmp_path / "lists_sun_skin_Tone2.png")
    Image.new("RGB", (2560, 1080), (20, 20, 90)).save(tmp_path / "lists_hall_skin_Tone2.png")
    sheets, measured = film.list_sheets(tmp_path)
    assert [one.name for one in sheets] == [f"lists_{light}_{title}.jpg" for light in film.PEOPLE_LIGHTS for title in film.LISTS_FILMED]
    # THE SWATCH IS MEASURED IN THE SUN'S PICTURE, and only where a picture is.
    assert measured == {"skin": {"Tone2": [190, 140, 120]}}
    with Image.open(sheets[0]) as sheet:
        assert sheet.size == (320 * 8, 424 + 22) and sheet.getpixel((320 + 160, 200))[0] > 150 and sheet.getpixel((160, 200)) == (0, 0, 0)


def test_the_film_of_the_people_shows_the_six_the_sheet_lays_out(tmp_path):
    from PIL import Image

    line = film.command(REPO_ROOT, tmp_path, film.PEOPLE_SIZE, people=True)
    assert "-CataclysmPlayerBodiesPeople" in line and "-NoTextureStreaming" in line and "-ResX=2560 -ResY=1080" in line
    assert "-CataclysmPlayerBodiesPeople" not in film.command(REPO_ROOT, tmp_path, film.SIX_SIZE, sliders=True)
    people = re.findall(r'^\t\t\{TEXT\("(\w+)"\), \d+, [-\d.]+f, [-\d.]+f, TEXT\("(\w+)"\), TEXT\("(\w+)"\), (?:nullptr|TEXT\("(\w+)"\)), TEXT\("(\w+)"\), TEXT\("(\w+)"\)\},$', FILM, re.M)
    assert tuple(person[0] for person in people) == film.PEOPLE
    # SIX DIFFERENT PEOPLE: no hair, hair colour, skin or eye colour twice, and every name one of its list.
    for place, names in ((1, "AllHairstyles"), (2, "AllHairColours"), (4, "AllSkinTones"), (5, "AllEyeColours")):
        chosen = [person[place] for person in people]
        assert len(set(chosen)) == 6 and set(chosen) <= set(character_look_lists.names(names)), names
    assert {person[3] for person in people} <= {"", *character_look_lists.names("AllBeards")}
    # THE EDITOR'S LOOK AT THEM BEFORE THE FILM (`metahuman_bodies.py --looks people`) shows the same six, and darkens paint and brows as the game does.
    whole = re.findall(r'^\t\t\{TEXT\("(\w+)"\), (\d+), ([-\d.]+)f, ([-\d.]+)f, TEXT\("(\w+)"\), TEXT\("(\w+)"\), (?:nullptr|TEXT\("(\w+)"\)), TEXT\("(\w+)"\), TEXT\("(\w+)"\)\},$', FILM, re.M)
    assert {face: (int(height), float(weight), float(muscle), worn, colour, beard or None, tone, eyes) for face, height, weight, muscle, worn, colour, beard, tone, eyes in whole} == looks.PEOPLE
    assert f"PaintDarker = {looks.PAINT_DARKER}f;" in FIGURE and f"BrowsDarker = {looks.BROWS_DARKER}f;" in FIGURE and "people" in bodies.LOOKS_OF
    assert f"BrowsAtLeast = {looks.BROWS_AT_LEAST}f;" in FIGURE and f"BrowsAtMost = {looks.BROWS_AT_MOST}f;" in FIGURE
    assert all(f'TEXT("{light}")' in FILM for light in film.PEOPLE_LIGHTS) and all(f'TEXT("_{view}")' in FILM for view in film.PEOPLE_VIEWS)
    # THE SHEET: a column a person, a row a view; a picture that is missing leaves its place black and stops nothing.
    Image.new("RGB", (2560, 1080), (200, 10, 10)).save(tmp_path / "people_sun_ManB_figure.png")
    written = film.people_sheets(tmp_path)
    assert [one.name for one in written] == ["people_sun.jpg", "people_hall.jpg", "people_for_the_owner.jpg"]
    with Image.open(written[1]) as hall, Image.open(written[2]) as owners:
        # THE HEAD AGAINST THE SUN and the head with no picture wider than 2048 are rows of the sun's sheet alone; the owner's sheet is
        # heads in the sun, heads in the hall, figures.
        assert film.SUN_ONLY == ("head_front_2048", "head_sun_behind") and list(film.PEOPLE_VIEWS)[:2] == ["head_front", "head_front_2048"]
        assert hall.size == (520 * 6, sum(cell[1] for view, (_, cell) in film.PEOPLE_VIEWS.items() if view not in film.SUN_ONLY))
        assert owners.size == (520 * 6, 603 * 2 + 1053) and owners.getpixel((520 + 260, 603 * 2 + 500))[0] > 150
    with Image.open(written[0]) as sheet:
        assert sheet.size == (520 * 6, sum(cell[1] for _, cell in film.PEOPLE_VIEWS.values()))
        red, green, _ = sheet.getpixel((520 + 260, 603 * 3 + 500))
        assert red > 150 and green < 60 and sheet.getpixel((260, 300)) == (0, 0, 0)


def test_what_is_made_reads_our_copies_and_a_file_that_names_a_plugin_is_found(tmp_path):
    """IN THE OWNER'S GAME AND IN A PACKAGE THE TWO PLUG-INS ARE OFF, and everybody was grey there: every parent and picture was the
    plug-in's own."""
    # A FILE OF THE ENGINE holds a name as its length and then its text. A plug-in's path that begins a name is found; our copy's
    # path, which has the plug-in's name in its middle, is not; neither is the text of a file's place on Epic's disk.
    def name(text: str) -> bytes:
        return (len(text) + 1).to_bytes(4, "little") + text.encode("ascii") + b"\x00"

    (tmp_path / "Skin" / "ManA").mkdir(parents=True)
    (tmp_path / "Epic" / "MetaHumanCharacter").mkdir(parents=True)
    (tmp_path / "Skin" / "ManA" / "MI_Old.uasset").write_bytes(b"head" + name("/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0") + name("/MetaHumanCrowd/Materials/M_Hair"))
    (tmp_path / "Skin" / "ManA" / "MI_New.uasset").write_bytes(b"head" + name("/Game/PlayerBodies/Epic/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0"))
    (tmp_path / "Epic" / "MetaHumanCharacter" / "T.uasset").write_bytes(b"head" + name("D:/build/Plugins/MetaHuman/MetaHumanCharacter/Content/T.png"))
    assert looks.names_a_plugin(tmp_path) == {"Skin/ManA/MI_Old.uasset": ["/MetaHumanCharacter/Materials/MI_Skin_Head_UI_LOD0", "/MetaHumanCrowd/Materials/M_Hair"]}
    # WHAT IS COPIED: Epic's card material and its instance, the picture of a place without paint, every picture of Epic's an instance
    # is given, the two card pictures of every groom; and the grooms whose picture for the skin is used are named by their folders.
    skins, worn, instances = made_up(tmp_path)
    packages, grooms = looks.copied(looks.plan(tmp_path, {}, skins, worn, instances))
    assert {looks.CROWD_HAIR, looks.CROWD_CARDS, looks.NO_PAINT, "/n", "/ManAthletic/cavity", f"{looks.BODY_PICTURES}/T_Skin_V2_Chest_BC",
            f"{looks.GROOMS}/Beards/Beard_L_Full/Beard_L_Full_CardsAtlas_Tangent", f"{looks.GROOMS}/Eyebrows/Eyebrows_M_Dense/Eyebrows_M_Dense_CardsAtlas_Attribute"} <= packages
    assert grooms == {"brows"} and not any(str(one).endswith(".png") for one in packages)
    # THE SCRIPT gives every instance a copy as its parent and copies as its pictures, makes the card material of the copy, and
    # stops on what still names a plug-in among what it made, the copies and the sliders' bodies.
    script = (REPO_ROOT / "tools" / "generate_player_looks.py").read_text(encoding="utf-8")
    for line in ("parents = {kind: unreal.load_asset(bodies.at(path, True)) for kind, path in bodies.PARENTS.items()}",
                 "bodies.instance(name, path, parents[here[\"kind\"]], here, True, brought)", "cards_material(bodies.at(CROWD_HAIR, True))",
                 "like = unreal.load_asset(bodies.at(CROWD_CARDS, True))", "report[\"copies\"] = bodies.copies(fx, packages)",
                 "if file.split(\"/\")[0] in (*parts, \"Epic\", *SLIDERS)}", "files of this run still name a plug-in's path"):
        assert line in script, line
    assert script.index('report["copies"] = bodies.copies(fx, packages)') < script.index("parents = {kind: unreal.load_asset(bodies.at(path, True))")
    # THE COPIES ARE MADE ONLY WHEN THEY ARE NAMED, and in a run of their own; the buttons' pictures only when they are named.
    assert 'or MADE[1:-1]' in script and '("Epic" in parts and len(parts) > 1)' in script and looks.MADE[-1] == "Pictures"
    # THE LARGEST SIZE IN THE GAME: skin and the hair's cards 2048, everything else 1024.
    assert [looks.largest(f"{looks.ROOT}/Epic{one}") for one in (f"{looks.GROOMS}/Hair/Hair_S_Updo/Hair_S_Updo_CardsAtlas_Tangent", f"{looks.BODY_PICTURES}/T_Skin_V1_Body_BC",
                                                                "/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_x", "/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_y")] == [2048, 2048, 2048, 1024]
    assert looks.MADE[0] == "Epic" and six.at(looks.CROWD_HAIR, True) == f"{looks.ROOT}/Epic{looks.CROWD_HAIR}" and tuple(six.PLUGINS) == looks.PLUGINS


def test_the_buttons_pictures_are_the_work_folders_and_only_of_the_three_kinds(tmp_path):
    (tmp_path / looks.PICTURES).mkdir()
    for name in ("T_Hair_M_BobStraight.png", "T_Beard_Goatee.png", "T_Face_ManA.png", "T_Neck_Man_Tone1.png", "buttons_Hair.jpg", "T_Hair_None.png"):
        (tmp_path / looks.PICTURES / name).write_bytes(b"")
    found = looks.button_pictures(tmp_path)
    assert list(found) == [f"{looks.ROOT}/Pictures/{name}" for name in ("T_Beard_Goatee", "T_Face_ManA", "T_Hair_M_BobStraight", "T_Hair_None")]
    assert found[f"{looks.ROOT}/Pictures/T_Face_ManA"] == tmp_path / looks.PICTURES / "T_Face_ManA.png"
    assert looks.button_pictures(tmp_path / "nothing") == {}
    # THE FILM CUTS THEM UNDER THE NAMES THE IMPORT TAKES, and the kinds are the film's.
    assert set(looks.PICTURE_KINDS) == set(film.BUTTON_CUTS) and 'folder / "pictures" / f"T_{kind}_{name}.png"' in (REPO_ROOT / "tools" / "player_body_film.py").read_text(encoding="utf-8")
    script = (REPO_ROOT / "tools" / "generate_player_looks.py").read_text(encoding="utf-8")
    for line in ("unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS", "unreal.TextureGroup.TEXTUREGROUP_UI", 'made.set_editor_property("never_stream", True)', "holds no picture of a button"):
        assert line in script, line


def test_a_gear_material_drawn_grey_ends_a_film_s_run_as_a_body_s_does():
    """Every worn piece hangs on two materials: one that does not compile is grey on all of them, and only the log says so."""
    done = "[1][ 9]LogCataclysm: Display: PLAYER BODIES: done\n"
    for line in ("LogMaterial: Warning: [AssetLog] C:\\x\\Content\\Models\\PlayerGear\\M_Player_Gear_Solid.uasset: Failed to compile Material for platform PCD3D_SM6\n",
                 "LogMaterial: Warning: Material /Game/Models/PlayerGear/Iron/MI_Iron_Chest_Man_Solid.MI_Iron_Chest_Man_Solid missing usage flag SkeletalMesh! Default Material\n"):
        assert film.verdict(film.said(done)) == []
        wrong = film.verdict(film.said(line + done))
        assert len(wrong) == 1 and "PlayerGear" in wrong[0] and "grey" in wrong[0]
