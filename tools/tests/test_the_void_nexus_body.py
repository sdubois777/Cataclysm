"""The Void Nexus's own body: what its scripts, the game's table and the effects have to agree on. Neither Blender, the editor nor the game is started.

How it looks is judged in the pictures of `tools/models/void_nexus/nexus_beside.py` and in the game's film.
"""
import importlib.util
import re
import sys
from pathlib import Path
from unittest import mock

import pytest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game/Source/Cataclysm"
MODELS = ROOT / "tools/models"
NEXUS = MODELS / "void_nexus"


def tables(name, **beside):
    """An editor script with nothing behind `unreal`: only what it states is read."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock(), **beside}):
        spec.loader.exec_module(module)
    return module


@pytest.fixture(scope="module")
def moves():
    """`nexus_moves.py` as plain Python reads it, with the stand-ins for Blender's modules."""
    pytest.importorskip("numpy")
    with mock.patch.object(sys, "path", [str(NEXUS / "nobpy"), str(NEXUS), str(MODELS), *sys.path]):
        spec = importlib.util.spec_from_file_location("nexus_moves", NEXUS / "nexus_moves.py")
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
    return module


@pytest.fixture(scope="module")
def effects():
    skills = tables("generate_skill_effects")
    death = tables("generate_death_effects", generate_skill_effects=skills)
    return tables("generate_enemy_effects", generate_skill_effects=skills, generate_death_effects=death)


def the_games_table():
    """Each movement of `FCataclysmVoidNexusMoves`: its clip's name, its seconds and its blow."""
    text = (SOURCE / "Character/CataclysmVoidNexusMoves.h").read_text(encoding="utf-8")
    rows = re.findall(r'static constexpr FMove (\w+)\{TEXT\("(\w+)"\), ([\d.]+)f, ([\d.]+)f\};', text)
    listed = re.search(r"static TArray<const FMove\*> All\(\)\s*\{\s*return \{(.*?)\};", text, re.S).group(1)
    return {clip: (float(seconds), float(blow)) for _, clip, seconds, blow in rows}, {name for name, *_ in rows}, set(re.findall(r"&(\w+)", listed))


def test_the_game_and_the_script_name_the_same_movements_with_the_same_seconds_and_blows(moves):
    """A clip a second longer than the game thinks ends a second late, and a blow beside the warning's end is played faster or slower than it was made."""
    table, named, listed = the_games_table()
    assert named == listed and len(table) == 17, "every movement of the table is in `All`, which is what is loaded and tested"
    made = {name: (clip.seconds, clip.hit or 0.0) for name, clip in moves.CLIPS.items()}
    assert table == made


def test_every_attack_is_as_long_to_its_blow_as_the_fight_warns(moves):
    fight = (SOURCE / "Character/CataclysmVoidNexusFight.h").read_text(encoding="utf-8")

    def figure(name):
        return float(re.search(rf"static constexpr float {name} = ([\d.]+)f;", fight).group(1))

    hits = {name: clip.hit for name, clip in moves.CLIPS.items() if clip.hit is not None}
    assert hits == {"Smash": figure("SmashWarningSeconds"), "Smash_Round": figure("RoundSmashWarningSeconds"), "Shot": figure("ShotWarningSeconds"),
                    "Erase": figure("EraseWarningSeconds"), "Devour_Pull": figure("DevourDragSeconds")}
    assert moves.CLIPS["Devour_In"].seconds == figure("DevourWarningSeconds")
    assert moves.CLIPS["Spent"].seconds == figure("DevourRestSeconds")
    assert moves.CLIPS["Roar"].seconds == figure("RoarSeconds")
    # ONE ROUND OF A TURN IS AN ANGLE, which the game plays it by.
    game = (SOURCE / "Character/CataclysmVoidNexusMoves.h").read_text(encoding="utf-8")
    assert float(re.search(r"TurnRoundDegrees = ([\d.]+)f;", game).group(1)) == moves.nr.old.A_ROUND
    # WHAT GOES ROUND: the loops the game plays standing and turning, and nothing else.
    assert {name for name, clip in moves.CLIPS.items() if clip.loops} == {"Idle", "Turn_Left", "Turn_Right"}


def test_the_bones_the_looks_hang_on_are_bones_of_the_skeleton(moves):
    """A name the skeleton does not have hangs an eye on nothing, and nothing says so. The skeleton is built here as the export builds it."""
    rig = moves.nr.Rig(moves.nr.built(5.0))
    bones = set(rig.names)
    text = (SOURCE / "Character/CataclysmVoidNexusMoves.h").read_text(encoding="utf-8")
    hung = set(re.findall(r'Bone(?:Opposite)? = TEXT\("(\w+)"\)', text))
    hung |= set(re.findall(r'TEXT\("(\w+)"\)', re.search(r"NewEyeBones\[\] = \{(.*?)\};", text, re.S).group(1)))
    assert len(hung) == 6 + 8 - 1, "six named bones and eight that grow an eye; the hump is both"
    assert hung <= bones, sorted(hung - bones)
    assert len(bones) <= 160, "the order's limit, the root among them"


def test_the_import_brings_what_the_export_writes_and_the_game_loads():
    text = (MODELS / "void_nexus_import.py").read_text(encoding="utf-8")
    export = (NEXUS / "nexus_export.py").read_text(encoding="utf-8")
    light = (NEXUS / "nexus_light.py").read_text(encoding="utf-8")
    game = (SOURCE / "Character/CataclysmVoidNexusMoves.h").read_text(encoding="utf-8")
    assert 'NAME = "VoidNexus"' in text and '"/Game/Creatures/VoidNexus/SK_VoidNexus.SK_VoidNexus"' in game
    assert '"/Game/Creatures/VoidNexus/Clips"' in game
    # THE TWO SETS: the light body names them, the export names the places after them, and the import dresses each place by that name.
    assert 'SETS = ("skin", "mouth")' in text
    assert set(re.findall(r'"(\w+)": "mouth"', light)) == {"maw", "teeth", "eyes", "eaten"}
    assert "nexus_skin" in export and "nexus_mouth" in export
    # THE LEVELS: the export's limits are the order's, and the import brings the two simpler ones in by the export's names.
    assert 'LEVELS = (("", 60_000), ("_Second", 25_000), ("_Third", 10_000))' in export
    assert 'LEVELS = ("_Second", "_Third")' in text
    assert "MOVEMENTS = 17" in text


NEXUS_EFFECTS = ("Snap", "Smash", "Round", "Shot", "Bursts", "Peels", "Chews", "Flows", "Sinks", "Roars", "Dies")
#: What its line says stays: the drag's two seconds, what chews in a peeled wedge and behind the ball for as long as the game lets it, and its death.
STAYS = {"NS_VoidNexus_Flows", "NS_VoidNexus_Chews", "NS_VoidNexus_Shot", "NS_VoidNexus_Dies"}


def its_emitters(effects):
    return {(system, name): spec for system, emitters in effects.SYSTEMS.items() if system.startswith("NS_VoidNexus_") for name, spec in emitters.items()}


def test_the_nexus_has_an_effect_for_each_line_that_sprites_draw(effects):
    assert {system for system, _ in its_emitters(effects)} == {f"NS_VoidNexus_{name}" for name in NEXUS_EFFECTS}
    rows = (SOURCE / "AbilitySystem/CataclysmEnemyVisualsVoid.cpp").read_text(encoding="utf-8")
    assert set(re.findall(r'CATACLYSM_ENEMY_EFFECT\("NS_VoidNexus_(\w+)"\)', rows)) == set(NEXUS_EFFECTS)
    # THE BLACK SHOT'S TWO ARE UNDER THE ATTACK'S OWN NAME, or the ball would fly with the glow every shot has and burst as nothing.
    looks = (SOURCE / "Character/CataclysmVoidNexusLooks.h").read_text(encoding="utf-8")
    character = (SOURCE / "Character/CataclysmVoidNexusCharacter.cpp").read_text(encoding="utf-8")
    assert 'BlackShot = TEXT("Black Shot")' in looks and 'Shot.Name = TEXT("Black Shot");' in character
    assert re.search(r'Looks::BlackShot, EMoment::Flight, CATACLYSM_ENEMY_EFFECT\("NS_VoidNexus_Shot"\)', rows)
    assert re.search(r'Looks::BlackShot, EMoment::Strike, CATACLYSM_ENEMY_EFFECT\("NS_VoidNexus_Bursts"\)', rows)


def test_nothing_of_it_is_smoke_a_bright_disc_or_hides_a_warning(effects):
    """The order: no bright flat disc; what is wider than 3 m is at most 0.55 opaque; gone 0.9 s after it appears, but for what its line says stays."""
    emitters = its_emitters(effects)
    assert not [at for at, spec in emitters.items() if spec["material"] in ("MI_FX_Billow", "MI_FX_Smoke", "MI_FX_Dust", "M_FX_Puff")]
    wide = {at: spec for at, spec in emitters.items() if max(spec["wide"][1], spec["tall"][1]) > 300}
    assert wide, "the ring of a roar and of the round Smash are wider than 3 m"
    for at, spec in wide.items():
        assert spec["material"] == "MI_FX_Ring" and spec.get("floor"), f"{at}: what is wide is a thin ring on the floor and no disc"
        strength = re.match(r"(0\.\d+) \* ", spec["alpha"])
        assert strength and float(strength.group(1)) <= 0.55, at
    # A LIGHT IS SMALL AND SHORT: the burst's edge and where the tear opens.
    lights = {at: spec for at, spec in emitters.items() if spec["material"] == "MI_FX_Glow"}
    assert set(lights) == {("NS_VoidNexus_Bursts", "Edge"), ("NS_VoidNexus_Dies", "Opens")}
    assert all(spec["life"][1] <= 0.15 and spec["wide"][1] <= 300 for spec in lights.values())
    for (system, name), spec in emitters.items():
        if system in STAYS:
            continue
        # ONE THAT COMES LATER WITHIN ITS EFFECT (`staggered`) is seen from its own moment on.
        waits = re.search(r"Particles\.Age < .* \* ([\d.]+) \? 0\.0", spec["alpha"])
        assert spec["life"][1] + (float(waits.group(1)) if waits else 0.0) <= 0.9, (system, name)


def test_the_void_is_black_with_thin_violet_and_never_red(effects):
    for at, spec in its_emitters(effects).items():
        colours = re.findall(r"float3\(([\d.]+), ([\d.]+), ([\d.]+)\)", spec["colour"])
        assert colours, at
        for red, green, blue in (tuple(map(float, c)) for c in colours):
            assert red <= blue + 0.06 and green <= blue + 0.01, f"{at}: {red, green, blue} is warmer than the Void is"
        if "0.30, 0.13, 0.72" in spec["colour"] and not spec.get("floor") and spec["material"] != "MI_FX_Glow":
            assert spec["wide"][1] <= 5, f"{at}: violet is a thin thread"


def film_starter():
    sys.path.insert(0, str(ROOT / "tools"))
    pytest.importorskip("PIL")
    import void_nexus_film

    return void_nexus_film


def test_the_film_shows_every_movement_of_the_table_and_the_stills_from_the_approved_models_places():
    film = film_starter()
    game = (SOURCE / "Character/CataclysmVoidNexusFilm.cpp").read_text(encoding="utf-8")
    assert film.movements(ROOT) == list(the_games_table()[0])
    assert re.search(r'TArray<FString>\{TEXT\("fight"\), TEXT\("moves"\), TEXT\("stills"\), TEXT\("camera"\), TEXT\("cost"\)\}', game)
    assert film.OF == ("fight", "moves", "stills", "camera", "cost")
    stills = re.findall(r'\{TEXT\("(\w+)"\), (?:FVector::ZeroVector|\{([-\d., ]+)\}), (?:FVector::ZeroVector|\{([-\d., ]+)\}), ([\d.]+)f\}', game)
    assert tuple(name for name, *_ in stills) == film.STILLS
    # THE SAME PLACES AS THE APPROVED MODEL'S PICTURES, or the two laid beside each other show two different things.
    beside = (NEXUS / "nexus_beside.py").read_text(encoding="utf-8")
    drawn = {name: (tuple(map(float, a.split(","))), tuple(map(float, b.split(","))), float(wide))
             for name, a, b, wide in re.findall(r"(\w+)=\(\(([-\d, ]+)\), \(([-\d, ]+)\), (\d+)\)", beside)}
    assert set(drawn) == set(film.STILLS) - {"12m"} and len(film.STILLS) == 9
    # WHAT IS MEASURED AGAINST BLENDER is drawn there from the same two places, in the body's room.
    in_its_room = (NEXUS / "nexus_film.py").read_text(encoding="utf-8")
    for name in film.MEASURED:
        place, at, wide = drawn[name]
        assert f'"{name}": (({place[0]:.0f}, {place[1]:.0f}, {place[2]:.0f}), ({at[0]:.0f}, {at[1]:.0f}, {at[2]:.0f}), {wide:.0f})' in in_its_room, name
    for name, a, b, wide in stills[1:]:
        assert (tuple(map(float, a.split(","))), tuple(map(float, b.split(","))), float(wide)) == drawn[name], name
    assert 'room.shot(f"{T}{name}_{m}m.png"' in beside


def test_the_film_reads_what_the_game_names_and_holds_the_cost_against_the_orders_limits():
    film = film_starter()
    log = ("[x]LogCataclysm: Display: VOID NEXUS FILM: MOMENT Devour 2, 5 seals lit, 690\r\n[x]LogCataclysm: Display: VOID NEXUS FILM: BLOW fight 91\r\n"
           "[x]LogCataclysm: Display: VOID NEXUS FILM: MOMENT phase 2, it has grown 8 things, 1023\r\n[x]LogCataclysm: Display: VOID NEXUS FILM: MOMENT it dies 2460\r\n")
    assert film.named(log) == [("Devour 2, 5 seals lit", 690), ("fight", 91), ("phase 2, it has grown 8 things", 1023), ("it dies", 2460)]
    said = "VOID NEXUS FILM: COST in its room while it fights, at 59867 triangles near: with the boss graphics {} ms, game thread {} ms; without it 3.00 ms, 2.00 ms; the boss"
    assert film.cost("nothing") == ["the cost was not said"]
    assert film.cost(said.format("7.60", "5.70")) == []
    assert film.cost(said.format("7.61", "5.00")) == ["graphics 7.61 ms is over the order's 7.6 ms"]
    assert film.cost(said.format("4.00", "6.25")) == ["the game thread 6.25 ms is over the order's 5.7 ms"]
    # WHAT THE GAME SAYS IS WHAT IS READ: each line's beginning as the game's half writes it.
    game = (SOURCE / "Character/CataclysmVoidNexusFilm.cpp").read_text(encoding="utf-8")
    for words in ("MOMENT Devour %d, %d seals lit, %d", "MOMENT phase %d, it has grown %d things, %d", "MOMENT it dies %d", "BLOW fight %d", "BLOW %s %d",
                  "COST in its room while it fights, at %d triangles near: with the boss graphics %.2f ms, game thread %.2f ms"):
        assert words in game, words
    assert 'TEXT("VOID NEXUS FILM: done. %s")' in game and film.DONE == "VOID NEXUS FILM: done."


def test_a_colour_goes_into_the_engine_at_half_its_light(tmp_path):
    """The engine's fixed exposure draws a base colour about twice as bright as Blender draws its number."""
    np = pytest.importorskip("numpy")
    pytest.importorskip("PIL")
    from PIL import Image

    spec = importlib.util.spec_from_file_location("nexus_send", NEXUS / "nexus_send.py")
    send = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(send)
    grey = Image.new("RGB", (4, 4), (188, 128, 64))
    dark = np.asarray(send.darker(grey), float)[0, 0] / 255.0
    assert np.allclose(send.in_light(dark), 0.5 * send.in_light(np.array((188, 128, 64)) / 255.0), atol=0.004)
    light = tmp_path / "light"
    light.mkdir()
    for name in ("VoidNexus.fbx", "VoidNexus_Second.fbx", "VoidNexus_Third.fbx", "VoidNexus_Idle.fbx", "VoidNexus_clips.json", "nexus.npz"):
        (light / name).write_bytes(b"x")
    for one in send.SETS:
        for kind in ("colour", "normal", "rough_shade_glow"):
            grey.save(light / f"nexus_{one}_{kind}.png")
    send.main(light, tmp_path / "send")
    sent = {file.name for file in (tmp_path / "send").iterdir()}
    assert sent == {"VoidNexus.fbx", "VoidNexus_Second.fbx", "VoidNexus_Third.fbx", "VoidNexus_Idle.fbx", "VoidNexus_clips.json",
                    *(f"nexus_{one}_{kind}.png" for one in send.SETS for kind in ("colour", "normal", "rough_shade_glow"))}
    # ONLY THE COLOURS: a normal or a roughness at half its number is another surface.
    assert Image.open(tmp_path / "send" / "nexus_skin_normal.png").getpixel((0, 0)) == (188, 128, 64)
    assert Image.open(tmp_path / "send" / "nexus_skin_colour.png").getpixel((0, 0)) == tuple(round(v * 255) for v in dark)
    with pytest.raises(SystemExit):
        send.main(light, tmp_path / "send")


def test_no_call_in_the_import_names_a_setting_its_helper_does_not_take():
    """Python finds a wrong or a doubled keyword only when the line runs, and the import runs in the editor alone (Death's boss, 2027-01-01)."""
    import ast

    tree = ast.parse((MODELS / "void_nexus_import.py").read_text(encoding="utf-8"))
    shared = ast.parse((MODELS / "voidling_import.py").read_text(encoding="utf-8"))
    takes = {f.name: ({one.arg for one in f.args.args}, len(f.args.args), len(f.args.defaults)) for f in shared.body if isinstance(f, ast.FunctionDef)}
    calls = [c for c in ast.walk(tree) if isinstance(c, ast.Call) and isinstance(c.func, ast.Attribute) and isinstance(c.func.value, ast.Name) and c.func.value.id == "shared"]
    assert {c.func.attr for c in calls} >= {"pictures", "material", "body", "movement", "finish", "say"}
    for call in calls:
        names, most, optional = takes[call.func.attr]
        assert {k.arg for k in call.keywords} <= names, (call.lineno, call.func.attr)
        assert most - optional <= len(call.args) + len(call.keywords) and len(call.args) <= most, (call.lineno, call.func.attr)
        # GIVEN ONCE: by its place or by its name.
        placed = [one.arg for one in next(f for f in shared.body if isinstance(f, ast.FunctionDef) and f.name == call.func.attr).args.args][:len(call.args)]
        assert not set(placed) & {k.arg for k in call.keywords}, (call.lineno, call.func.attr)
    # NO HELPER OF ITS OWN TAKES A NAME THAT A MATERIAL NODE HAS AS A SETTING.
    own = [one.arg for f in ast.walk(tree) if isinstance(f, ast.FunctionDef) for one in f.args.args]
    assert not {"a", "b", "r", "g"} & set(own), own


def test_the_skin_is_measured_against_the_floor_in_the_same_boxes_of_two_shapes_of_picture(tmp_path):
    film = film_starter()
    from PIL import Image, ImageDraw

    skin, floor = film.MEASURED["near"]
    ratios = []
    for size in ((1920, 1080), (1600, 1000)):
        picture, half = Image.new("RGB", size, (10, 10, 10)), size[0] / 2
        for box, grey in ((skin, 40), (floor, 80)):
            ImageDraw.Draw(picture).rectangle((size[0] / 2 + box[0] * half, size[1] / 2 + box[1] * half, size[0] / 2 + box[2] * half, size[1] / 2 + box[3] * half), (grey,) * 3)
        picture.save(tmp_path / f"{size[1]}.png")
        ratios.append(film.skin_to_floor(tmp_path / f"{size[1]}.png", "near"))
        # BOTH BOXES LIE INSIDE BOTH SHAPES, the game's and Blender's.
        assert all(abs(v) * half <= size[1] / 2 for box in film.MEASURED.values() for pair in box for v in (pair[1], pair[3]))
    assert all(abs(ratio - 0.5) < 0.02 for ratio in ratios), ratios
    # A MOVEMENT'S GAME writes a log and a user folder of its own, and is told its one movement.
    one = film.command(ROOT, tmp_path, "moves", "Smash")
    assert "-CataclysmVoidNexusFilmOnly=Smash" in one and f'-abslog={tmp_path / "logs" / "Smash.log"}' in one and "users/Smash/" in one
    assert "FilmOnly" not in film.command(ROOT, tmp_path, "fight")
    assert 'FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidNexusFilmOnly="), Film.Only);' in (SOURCE / "Character/CataclysmVoidNexusFilm.cpp").read_text(encoding="utf-8")


def loaded(name, folder=NEXUS):
    spec = importlib.util.spec_from_file_location(name, folder / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {name: module}):               # a dataclass looks its own module up while it is made
        spec.loader.exec_module(module)
    return module


def test_a_corner_no_face_uses_is_left_out_and_no_face_moves():
    """A shape made lighter keeps every corner it had: the Nexus's came out with 460,869 corners for 59,867 triangles, and its export ran for
    ten minutes over them (2027-01-01)."""
    np = pytest.importorskip("numpy")
    hard = loaded("hard_parts", MODELS)
    corners = np.arange(27, dtype=float).reshape(9, 3)
    faces = np.array([[0, 2, 3], [2, 3, 4], [6, 7, 8]])
    shares = np.eye(9)[:, :4] + 0.1
    light, new, kept, parts = hard.without_unused(corners, faces, shares, [("skin", 5, 2), ("teeth", 4, 1)])
    assert np.array_equal(light[new], corners[faces]), "every face has the corners it had"
    assert np.array_equal(kept[new], shares[faces]), "and each corner its own shares"
    assert len(light) == 7 and parts == [("skin", 4, 2), ("teeth", 3, 1)], "corner 1 of the skin and corner 5 of the teeth are gone"
    # THE LIGHT BODY'S MAKER DOES IT BEFORE THE HARD PARTS ARE ROOTED: a corner alone is added to the piece before it, and roots it wrongly.
    maker = (MODELS / "light_body.py").read_text(encoding="utf-8")
    assert maker.index("without_unused(corners, faces, shares") < maker.index("shares = rooted(")


def test_the_pictures_are_dulled_and_the_eyes_glow_without_a_new_bake(tmp_path):
    """The bake takes most of an hour, and what it got wrong is arithmetic on its pictures: skin that shines like wet plastic, eyes without light."""
    np = pytest.importorskip("numpy")
    pytest.importorskip("PIL")
    from PIL import Image

    pictures = loaded("nexus_pictures")
    # One set, two faces: a triangle of skin on the left half, a triangle of an eye on the right half.
    uv = np.array([[[0.0, 0.0], [0.45, 0.0], [0.0, 1.0]], [[0.55, 0.0], [1.0, 0.0], [1.0, 1.0]], [[0.55, 1.0], [0.55, 0.6], [0.75, 1.0]]])
    np.savez(tmp_path / "nexus.npz", uv=uv, sheets=np.array(["mouth"]), sheet_of=np.zeros(3, int), parts=np.array([("maw", 3, 1), ("eyes", 3, 1), ("teeth", 3, 1)]))
    size = 32
    empty = [(15, 30), (16, 30), (15, 31), (16, 31)]                 # between the two islands the bake wrote nothing
    for kind, dot in (("colour", (120, 40, 230)), ("normal", (128, 200, 20)), ("rough_shade_glow", (51, 200, 0))):
        baked = Image.new("RGB", (size, size), dot)
        for place in empty:
            baked.putpixel(place, (128, 128, 255) if kind == "normal" else (0, 0, 0))      # the maker lays an empty normal flat
        baked.save(tmp_path / f"nexus_mouth_{kind}.png")
    skin, eye, tooth = (4, 20), (28, 20), (19, 2)                    # a dot in each triangle: the picture's first row is the top, V = 1
    for _ in range(2):                                               # the second run starts from the kept bake and not from its own result
        pictures.main(tmp_path)
        third = Image.open(tmp_path / "nexus_mouth_rough_shade_glow.png")
        normal = Image.open(tmp_path / "nexus_mouth_normal.png")
        assert third.getpixel(skin) == (round(255 * (pictures.DULL_FROM + pictures.DULL_SHARE * 0.2)), 200, 0), "the skin is duller and does not glow"
        assert third.getpixel(tooth) == (51, 200, 0) and normal.getpixel(tooth) == (128, 200, 20), "a tooth stays as it was baked"
        assert third.getpixel(eye) == (51, 200, pictures.IRIS_GLOWS), "a violet eye glows and is as smooth as it was"
        assert normal.getpixel(eye) == (128, 128, 255) and normal.getpixel(skin) == (128, 200, 20), "only an eye's normal that lies along the surface is laid flat"
        # NOTHING BLACK IS LEFT BETWEEN THE ISLANDS: reduced to 512 and 256 dots for the distance, it would be mixed into every seam.
        colour = Image.open(tmp_path / "nexus_mouth_colour.png")
        for x, y in empty:
            beside = [(x + i, y + k) for i in (-1, 0, 1) for k in (-1, 0, 1) if (x + i, y + k) not in empty and y + k < size]
            # In all three pictures it is the same written dot next to it: dulled skin, a lit eye, or a dot beside both that stayed as baked.
            assert any(all(one.getpixel((x, y)) == one.getpixel(near) for one in (colour, normal, third)) for near in beside), (x, y)
            assert third.getpixel((x, y)) != (0, 0, 0) and colour.getpixel((x, y)) == (120, 40, 230)
    assert Image.open(tmp_path / "nexus_mouth_rough_shade_glow_baked.png").getpixel(skin) == (51, 200, 0)

def test_an_iris_has_the_light_to_be_read_from_twelve_metres(tmp_path):
    """In the first engine runs of the Void's creatures the iris was darker than the floor at play distance. In the Nexus's own first run it was
    a white spot: it glows by how violet it is, so that its rays are seen, and never as much as a picture can say."""
    np = pytest.importorskip("numpy")
    pytest.importorskip("PIL")
    from PIL import Image

    pictures = loaded("nexus_pictures")
    assert pictures.IRIS_AT_LEAST == 150
    # One set and one face, an eye over the whole picture: its left half is iris as dark as the bake left it, its right half the white.
    uv = np.array([[[0.0, 0.0], [2.0, 0.0], [0.0, 2.0]]])
    np.savez(tmp_path / "nexus.npz", uv=uv, sheets=np.array(["mouth"]), sheet_of=np.zeros(1, int), parts=np.array([("eyes", 3, 1)]))
    size, iris, white = 16, (40, 16, 65), (51, 47, 46)
    for kind, dot in (("colour", white), ("normal", (128, 128, 255)), ("rough_shade_glow", (51, 200, 0))):
        baked = Image.new("RGB", (size, size), dot)
        if kind == "colour":
            baked.paste(iris, (0, 0, size // 2, size))
        baked.save(tmp_path / f"nexus_mouth_{kind}.png")
    violet = (65 - 40) / 255 * pictures.GLOW_FOR_VIOLET
    assert pictures.IRIS_FROM < violet < 1.0, "set-up: the dark iris counts as iris and is not the most violet there is"
    for _ in range(2):                                               # the second run starts from the kept bake and not from its own result
        pictures.main(tmp_path)
        third, colour = Image.open(tmp_path / "nexus_mouth_rough_shade_glow.png"), Image.open(tmp_path / "nexus_mouth_colour.png")
        glows = third.getpixel((3, 8))[2]
        assert glows == round(pictures.IRIS_GLOWS * violet), "the iris glows by how violet it is"
        assert 15 <= glows <= 80, "as its throat does, which is violet in the game: 38 of 255 in the middle and 82 at most"
        assert max(colour.getpixel((3, 8))) == pictures.IRIS_AT_LEAST, "and its colour is raised until it is light"
        shown = colour.getpixel((3, 8))
        assert shown[2] > shown[0] > shown[1] and abs(shown[0] / shown[2] - 40 / 65) < 0.02, "in the hue it had"
        assert colour.getpixel((12, 8)) == white and third.getpixel((12, 8)) == (51, 200, 0), "the white of the eye is left as it was baked"



def test_the_game_and_blender_give_each_set_the_same_sheen(moves):
    """The approved skin is nearly black and seen by its sheen alone: with Unreal's 0.5 the light body came out three times as light in Blender."""
    text = (MODELS / "void_nexus_import.py").read_text(encoding="utf-8")
    stated = dict((name, float(value)) for name, value in re.findall(r'"(\w+)": ([\d.]+)', re.search(r"^SHINES = \{(.*?)\}", text, re.M).group(1)))
    assert stated == moves.SHINES and set(stated) == {"skin", "mouth"}
    assert "wet(shining(skin, SHINES[name]), pictures, WET[name])" in text and "MP_SPECULAR" in text
    shows = dict((name, float(value)) for name, value in re.findall(r'"(\w+)": ([\d.]+)', re.search(r"^SHOWS = \{(.*?)\}", text, re.M).group(1)))
    assert shows["skin"] == 0.0 < shows["mouth"] <= 1.5 and "shows=SHOWS[name]" in text, "its teeth are seen in a mouth no light reaches, its skin stays black"
    film = dict((name, float(value)) for name, value in re.findall(r'"(\w+)": ([\d.]+)', re.search(r"^WET = \{(.*?)\}", text, re.M).group(1)))
    assert film["skin"] > 0.0 == film["mouth"] and "MP_EMISSIVE_COLOR" in text, "its black skin is seen by the highlights of its wet film"
    for script in ("nexus_beside.py", "nexus_film.py"):
        drawn = (NEXUS / script).read_text(encoding="utf-8")
        assert "nm.SHINES[str(sheet)]" in drawn and "vg.game_material(folder, f\"nexus_{sheet}\")" in drawn and drawn.count("game_look(folder, sheet)") == 2, script


def test_the_shot_is_known_by_its_outline_before_there_is_a_ball(moves):
    """The coordinator's order of 2027-01-01, in the pose's own numbers: shut, dark and reared by 0.6 s; thrown forward and torn open within
    a tenth of a second at the blow; the jaw hangs for 0.3 s; and the clip is as long as the fight's rule has it."""
    nr, row = moves.nr, moves.CLIPS["Shot"]
    assert (row.seconds, row.hit) == the_games_table()[0]["Shot"] == (1.9, 1.0)

    def at(t):
        return nr.pose_at("Shot", t)

    rest, shut, last, thrown, hangs = nr.Pose(), at(0.6), at(row.hit - 0.1), at(row.hit), at(row.hit + 0.3)
    for pose in (shut, last):
        assert pose.mouth == pytest.approx((1.0, 1.0)), "its mouth is shut wholly, both the lip and the deeper rings"
        assert pose.throat == pytest.approx(0.0), "the throat's light is out"
        assert max(pose.eyes) < 0.4, "its eyes are narrow"
        assert pose.forward < -45 and pose.rise > 30 and pose.trunk[0] < -15, "the trunk is up and back"
        assert pose.elbows > 0.8, "the elbows are out"
        assert pose.hand_l[2] < rest.hand_l[2] and pose.hand_r[2] < rest.hand_r[2], "both hands press down"
    # THE WIDEST THE MOUTH IS IN ANY MOVEMENT, and a tenth of a second after it was shut.
    widest = min(min(nr.pose_at(clip, one.seconds * k / 40).mouth) for clip, one in moves.CLIPS.items() for k in range(41))
    assert min(thrown.mouth) == pytest.approx(widest) and max(thrown.mouth) < -0.8
    assert thrown.forward > 80 and thrown.forward - last.forward > 130, "the trunk is thrown past where it stands"
    assert thrown.eyes[0] > 1.0 and thrown.throat > 0.0, "the eyes are wide"
    assert max(hangs.mouth) < -0.75 and hangs.forward > 70, "the jaw hangs and the trunk is still out"
    end = at(row.seconds)
    assert end.mouth == pytest.approx(rest.mouth) and end.forward == pytest.approx(0.0) and end.elbows == pytest.approx(0.0), "it ends as it stands"
    # NO OTHER MOVEMENT THROWS THE TRUNK OR TURNS THE ELBOWS: the new parts of a pose are the Shot's alone.
    for clip, one in moves.CLIPS.items():
        if clip != "Shot":
            assert all(nr.pose_at(clip, one.seconds * k / 20).forward == 0 and nr.pose_at(clip, one.seconds * k / 20).elbows == 0 for k in range(21)), clip


def test_a_limbs_skin_goes_back_to_its_own_bones_where_the_rooting_drew_it_onto_others():
    """A tooth between two tentacles took the skin of both along, and it was drawn out between them like a web."""
    np = pytest.importorskip("numpy")
    hard = loaded("hard_parts", MODELS)
    bones = ["trunk", "floor_1_1", "floor_1_2", "floor_2_1", "floor_2_2"]
    parts = [("body", 2, 0), ("floor_1", 4, 0), ("floor_2", 1, 0)]
    before = np.array([
        [1.0, 0, 0, 0, 0], [0.6, 0.4, 0, 0, 0],            # the body: it has no bones of its own
        [0, 1.0, 0, 0, 0], [0, 0.7, 0.3, 0, 0], [0, 1.0, 0, 0, 0], [0.2, 0.8, 0, 0, 0],          # the first tentacle
        [0, 0, 0, 1.0, 0],                                 # the second
    ])
    after = before.copy()
    after[1] = [0.2, 0.2, 0, 0.6, 0]                       # the body's corner went onto a tentacle: not a limb's, it stays
    after[2] = [0, 0.5, 0, 0.5, 0]                         # onto the OTHER tentacle: back
    after[3] = [0, 0.5, 0.5, 0, 0]                         # along its own, and still four fifths of what it was: it stays
    after[4] = [0, 0.1, 0.9, 0, 0]                         # along its own to another coil, a tenth of what it was: back
    after[5] = [0.25, 0.75, 0, 0, 0]                       # a little more of the trunk: it stays
    got, back = hard.on_its_own_limb(after, before, parts, bones)
    assert back == 2
    assert np.array_equal(got[[2, 4]], before[[2, 4]])
    assert np.array_equal(got[[0, 1, 3, 5, 6]], after[[0, 1, 3, 5, 6]])
    assert np.array_equal(after[2], [0, 0.5, 0, 0.5, 0]), "what it was given is not written over"
    # THE NEXUS ASKS FOR IT, and whoever does not ask gets the rooting as it was.
    light = (MODELS / "light_body.py").read_text(encoding="utf-8")
    assert "limbs=False, **foot" in light and "limbs=True" in (NEXUS / "nexus_light.py").read_text(encoding="utf-8")


def test_the_cameras_film_is_checked_against_the_rule_it_shows():
    """The same fourteen seconds twice, two leaps in them; the game says where the camera looks, and the starter holds that against the rule."""
    film = film_starter()
    game = (SOURCE / "Character/CataclysmVoidNexusFilm.cpp").read_text(encoding="utf-8")
    header = (SOURCE / "Character/CataclysmVoidNexusCharacter.h").read_text(encoding="utf-8")
    assert tuple(re.findall(r'TEXT\("(camera_\w+)"\)', game)) == film.CAMERA
    assert float(re.search(r"CameraLooksTowardItCm = ([\d.]+)f;", header).group(1)) == film.LOOKS_MOST_CM == 250.0
    assert re.search(r"CameraLooksTowardItShare = 1\.0f / 3\.0f;", header) and film.LOOKS_MOST_SHARE == pytest.approx(1 / 3)
    leaps_from = float(re.search(r"CameraLeapsFromSeconds = ([\d.]+)f;", game).group(1))
    assert max(film.CAMERA_MOMENTS) < leaps_from == 10.0 < min(film.CAMERA_LEAPS)
    assert max(film.CAMERA_LEAPS) < float(re.search(r"CameraSeconds = ([\d.]+)f;", game).group(1)) == 14.0

    def said(scene, second, beside, apart):
        return (f"LogCataclysm: Display: VOID NEXUS FILM: LOOKS {scene} at {second:.1f} s: {beside} cm beside the player, "
                f"who is seen {apart} cm from it\n")

    def leapt(scene, second):
        return f"LogCataclysm: Display: VOID NEXUS FILM: LEAP {scene} at {second:.1f} s: 600 cm in 0.5 s\n"

    good = (said("camera_without", 0, 0, 1100) + said("camera_without", 5, 0, 450) + said("camera_with", 0, 0, 1100) + said("camera_with", 2, 250, 1100)
            + said("camera_with", 5, 150, 450) + "".join(leapt(scene, second) for scene in film.CAMERA for second in (10.5, 12.0))
            # IN THE LEAP FROM 9 M TO 3 M the player is seen 780, 540 and 300 cm from it, and the look is a third of that or 250.
            + said("camera_with", 10.6, 250, 780) + said("camera_with", 10.8, 180, 540) + said("camera_with", 11.0, 100, 300)
            + said("camera_with", 10.7, 215, 660))
    assert film.looks(good) == []
    assert film.looks(good + said("camera_without", 6, 40, 450)) == ["camera_without at 6.0 s: the camera looks 40 cm beside the player, 0 is the rule"]
    assert film.looks(good + said("camera_with", 7, 250, 450)) == ["camera_with at 7.0 s: the camera looks 250 cm beside the player, 150 is the rule"]
    # THE FAULT OF 2027-01-01: measured from the landing place, 3 m from it, while the player is still seen 8 m from it.
    assert film.looks(good + said("camera_with", 10.6, 100, 780)) == ["camera_with at 10.6 s: the camera looks 100 cm beside the player, 250 is the rule"]
    assert film.looks(said("camera_without", 0, 0, 1100)) == [
        "camera_with said nothing of where the camera looks", "camera_without leapt 0 times, 2 is the film", "camera_with leapt 0 times, 2 is the film"]
    assert film.looks(good.replace(leapt("camera_with", 12.0), "")) == ["camera_with leapt 1 times, 2 is the film"]
    # THE GAME SAYS IT IN THESE WORDS, or the starter reads nothing and finds nothing wrong.
    assert 'TEXT("LOOKS %s at %.1f s: %.0f cm beside the player, who is seen %.0f cm from it")' in game
    assert 'TEXT("LEAP %s at %.1f s: %.0f cm in %.1f s")' in game
    # MEASURED FROM WHERE THE PLAYER IS SEEN, in the game and in what the film says of it.
    player = (SOURCE / "Character/CataclysmPlayerCharacter.cpp").read_text(encoding="utf-8")
    assert "(Toward->GetActorLocation() - IsSeenAt()) * FVector(1.0, 1.0, 0.0)" in player
    assert "return GetActorLocation() + (CameraBoom ? CameraBoom->TargetOffset : FVector::ZeroVector);" in player
    assert "FVector::Dist2D(Player.IsSeenAt(), Boss.GetActorLocation())" in game
