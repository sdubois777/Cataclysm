"""Death's silent village in the game: the one baked floor the game reads, that the game's reader and the baker mean the same
file, and that the materials' script and the game call the same things by the same names.

Nothing here starts Unreal. What the engine does with the file is `Cataclysm.DeathVillage.` in the game's own tests."""

import ast
import pathlib
import re
import struct
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
FLOOR = ROOT / "game" / "Content" / "Dungeons" / "Village" / "hamlets_41_1.cvf"
DUNGEON = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
#: The order of 2026-12-30: one packed file a floor, and above this size it has to be said what is stored coarser.
MOST_BYTES = 300 * 1024


@pytest.fixture(scope="module")
def baker():
    sys.path.insert(0, str(TOOLS))
    try:
        import bake_village_floor
    finally:
        sys.path.remove(str(TOOLS))
    return bake_village_floor


@pytest.fixture(scope="module")
def committed():
    data = FLOOR.read_bytes()
    if data.startswith(b"version https://git-lfs"):
        pytest.skip(f"{FLOOR.name} is an LFS pointer in this checkout: the floor's bytes were not fetched")
    return data


@pytest.fixture(scope="module")
def parts(baker, committed):
    return baker.unpacked(committed)


@pytest.fixture(scope="module")
def made(baker):
    """The floor made again from its seed: the plan, its land, and the file's bytes. Ten seconds."""
    plan = baker.vp.make(41, 1, True, "hamlets")
    ground = baker.vl.land(plan)
    return plan, ground, baker.packed(plan, ground)


def source(name: str) -> str:
    return (DUNGEON / name).read_text(encoding="utf-8")


def top_level(path: pathlib.Path) -> dict:
    """The values a script gives its names at its top, unread: the script itself starts only inside the editor."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    return {n.targets[0].id: n.value for n in tree.body if isinstance(n, ast.Assign) and len(n.targets) == 1 and isinstance(n.targets[0], ast.Name)}


def words_of(node) -> str:
    return "".join(c.value for c in ast.walk(node) if isinstance(c, ast.Constant) and isinstance(c.value, str))


def head(parts) -> dict:
    seed, floor, cells, points, cell, step, mound = struct.unpack_from("<iiiifff", parts["HEAD"])
    return {"seed": seed, "floor": floor, "cells": cells, "points": points, "cell": cell, "step": step, "mound": mound,
            "outline": parts["HEAD"][29 : 29 + parts["HEAD"][28]].decode("ascii")}


def layers(parts) -> dict:
    data, out, at = parts["LAYR"], {}, 1
    for _ in range(data[0]):
        name = data[at + 1 : at + 1 + data[at]].decode("ascii")
        at += 1 + data[at]
        (side,) = struct.unpack_from("<H", data, at)
        out[name] = np.frombuffer(data, np.uint8, side * side, at + 2).reshape(side, side)
        at += 2 + side * side
    assert at == len(data), "the layers' part is as long as its layers"
    return out


def test_the_floor_is_one_packed_file_under_300_kb(committed):
    assert committed[:4] == b"CVF1"
    assert len(committed) <= MOST_BYTES, f"{len(committed):,} bytes: over 300 KB it has to be said which layers are stored coarser"
    # CONTROL: unpacked it is many times that, so the limit is kept by how it is stored and not by there being little in it.
    assert struct.unpack("<I", committed[4:8])[0] > 10 * len(committed)


def test_the_committed_floor_is_what_the_baker_writes_today(baker, parts, made):
    again = baker.unpacked(made[2])
    assert list(again) == list(parts), "the same parts in the same order"
    different = [name for name in parts if again[name] != parts[name]]
    assert not different, f"the baker now writes other bytes for {different}: bake the floor again, or say why it changed"


def test_the_game_reads_every_part_the_baker_writes(parts):
    reader = source("CataclysmVillageFile.cpp")
    read = set(re.findall(r'Part == TEXT\("([A-Z]{4})"\)', reader))
    assert read == set(parts), "the game's reader and the baker name the same parts"
    needed = set(re.findall(r'TEXT\("([A-Z]{4})"\)', reader[reader.index("for (const TCHAR* Needed") :].split("\n", 1)[0]))
    assert needed and needed <= set(parts), "every part the game refuses a floor without is written"
    assert next(iter(parts)) == "HEAD", "the head is the first part: the game sizes the grids by it"


def test_each_part_is_as_long_as_the_game_takes_it_to_be(parts):
    told = head(parts)
    cells, points = told["cells"], told["points"]
    assert (told["seed"], told["floor"], told["outline"]) == (41, 1, "hamlets")
    assert (cells, points, told["cell"], told["step"]) == (68, 545, 4.0, 0.5)
    assert (points - 1) * told["step"] == cells * told["cell"], "the cells and the land's points cover the same ground"
    metres = round(cells * told["cell"])
    assert len(parts["WALK"]) == cells * cells
    assert len(parts["BILT"]) == metres * metres
    assert len(parts["HIGH"]) == 2 * points * points
    assert len(parts["HOLE"]) == (points - 1) ** 2
    assert len(parts["LANE"]) == 4 * points * points
    # Two bytes and six numbers of four for a piece, seven numbers for what stops a body, a byte and six numbers for a lamp.
    assert len(parts["PIEC"]) == 4 + 26 * struct.unpack_from("<I", parts["PIEC"])[0]
    assert len(parts["STOP"]) == 4 + 28 * struct.unpack_from("<I", parts["STOP"])[0]
    assert len(parts["LAMP"]) == 2 + 25 * struct.unpack_from("<H", parts["LAMP"])[0]
    assert len(parts["ROAD"]) == 4 + 8 * struct.unpack_from("<I", parts["ROAD"])[0]
    found = layers(parts)
    reader = source("CataclysmVillageFile.h")
    assert list(found) == re.search(r"/\*\* ([a-z, ]+)\. \*/\n\tTMap<FName, FCataclysmVillageLayer> Layers;", reader).group(1).split(", ")
    for name, values in found.items():
        assert len(values) in (points, (points + 1) // 2), f"{name}: at every point of the land, or at every second"


def test_a_piece_names_a_model_and_stands_on_the_floor(parts):
    (names,) = struct.unpack_from("<H", parts["NAME"])
    (pieces,) = struct.unpack_from("<I", parts["PIEC"])
    side = head(parts)["cells"] * head(parts)["cell"]
    rows = [struct.unpack_from("<Hffffff", parts["PIEC"], 4 + 26 * k) for k in range(pieces)]
    assert pieces > 500 and names > 50
    assert all(row[0] < names for row in rows), "every piece names one of the file's models"
    assert all(0 <= row[1] <= side and 0 <= row[2] <= side for row in rows), "every piece stands on the floor"
    assert all(row[5] > 0 for row in rows), "every piece has a size"
    lighter = sum(row[6] > 1.0 for row in rows)
    assert 0 < lighter < pieces / 4, "fresh wood is lighter in the coffin makers' yard, and only there"


def test_heights_come_back_from_their_differences_as_the_game_sums_them(baker, parts, made):
    _, ground, _ = made
    points = head(parts)["points"]
    stored = np.frombuffer(parts["HIGH"], "<i2").reshape(points, points).astype(np.int64)
    # `FCataclysmVillageFile::Read`: summed across a row, then from row to row.
    summed = stored.cumsum(axis=1).cumsum(axis=0)
    assert np.array_equal(summed, np.round(ground.z * baker.HIGH_UNITS).astype(np.int64))
    assert f"/ {baker.HIGH_UNITS:.1f}f" in source("CataclysmVillageFile.cpp"), "the game divides a height by the baker's units"
    # CONTROL: summed the other way first it is the same land, and unsummed it is not the land at all.
    assert np.array_equal(summed, stored.cumsum(axis=0).cumsum(axis=1)) and not np.array_equal(summed, stored)
    walked = np.frombuffer(parts["WALK"], np.uint8).reshape(68, 68).astype(bool)
    per_cell = (points - 1) // 68
    on_walked = np.kron(walked, np.ones((per_cell, per_cell), bool))
    assert not summed[:-1, :-1][on_walked].any(), "walked ground is flat at nought: the unseen blocks under it rely on it"
    assert summed.min() < -5 * baker.HIGH_UNITS, "CONTROL: off it the land breaks off deep"


def test_a_hedge_that_stands_alone_in_the_open_is_not_set_down(baker, made):
    plan, ground, _ = made
    lone = baker.alone(plan)
    assert lone, "CONTROL: this floor has hedges that stand alone"
    placed = baker.set_down(plan, ground)
    assert len(placed) == len(baker.vl.placed(plan, ground)), "no piece is lost: stones lie where the hedge stood"
    at_lone = [name for name, x, y, *_ in placed if (x, y) in lone]
    assert len(at_lone) >= len(lone) and all(name in baker.INSTEAD for name in at_lone if name.startswith(("hedge", "stones")))
    assert not [name for name in at_lone if name.startswith("hedge")]
    assert [name for name, x, y, *_ in placed if name.startswith("hedge")], "CONTROL: hedges that border something stay"


def test_every_number_of_a_material_is_given_and_used():
    script = top_level(TOOLS / "generate_village.py")
    numbers = ast.literal_eval(script["GROUND_PARTS"]) | {"FROSTED": ast.literal_eval(script["FROSTED"]), "MOSS": ast.literal_eval(script["MOSS"])}
    shaders = {name: re.sub(r"//[^\n]*", "", words_of(script[name])) for name in ("TURNS", "GROUND", "TUFT", "PIECE", "SEEN_FROM")}
    unused = [name for name in numbers if not any(re.search(rf"\b{name}\b", words) for words in shaders.values())]
    assert not unused, f"numbers no shader names: {unused}"
    for name, words in shaders.items():
        for number, value in numbers.items():
            words = re.sub(rf"\b{number}\b", value, words)
        left = sorted(set(re.findall(r"\b[A-Z][A-Z_0-9]{2,}\b", words)))
        assert not left, f"{name} names numbers nobody gives, which the shader compiler would stop at: {left}"
    # CONTROL: before the numbers are put in, the ground's shader does name them.
    assert re.search(r"\bRUTS_SOFT\b", shaders["GROUND"])


def test_the_game_tells_the_materials_the_floor_by_the_names_they_ask_for(parts):
    script = top_level(TOOLS / "generate_village.py")
    floor = ast.literal_eval(script["FLOOR"])
    ground = source("CataclysmVillageGround.cpp")
    told = ground[ground.index("void ACataclysmVillageGround::TellTheFloor") : ground.index("void ACataclysmVillageGround::MakeThePictures")]
    assert set(re.findall(r'SetScalarParameterValue\(TEXT\("(\w+)"\)', told)) == set(floor)
    pictures = re.search(r"const TCHAR\* Names\[\] = \{([^}]+)\}", ground).group(1)
    asked = words_of(script["GROUND"])
    for name in re.findall(r'TEXT\("(\w+)"\)', pictures):
        assert re.search(rf"\b{name}\.SampleLevel\(", asked), f"the ground's shader reads the picture {name} the game gives it"
    # What the script draws its samples with is this floor's own measure.
    told_by_file, wide = head(parts), layers(parts)["cold"]
    assert floor["Step"] == told_by_file["step"] * 100 and floor["Points"] == told_by_file["points"]
    assert floor["WidePoints"] == len(wide) and floor["WideStep"] == told_by_file["cells"] * told_by_file["cell"] * 100 / (len(wide) - 1)


def test_the_game_asks_for_what_the_script_makes():
    script = (TOOLS / "generate_village.py").read_text(encoding="utf-8")
    game = source("CataclysmVillageGround.cpp")
    for material in set(re.findall(r'TEXT\("M_Village_(\w+)"\)', game)):
        assert f'begun("{material}"' in script, f"the script makes M_Village_{material}"
    assert 'TEXT("/Game/Models/Village/%s.%s")' in game and 'HERE = "/Game/Models/Village"' in script
    assert 'TEXT("SM_Village_")' in game and "SM_Village_{" in script
    # A piece says how light its wood is in its place by the first number of its own, which the material reads as `Lighter`.
    assert "SetNumCustomDataFloats(1)" in game and "SetCustomDataValue(Place, 0," in game
    assert re.search(r'"Lighter":[^\n]*PerInstanceCustomData', script)


@pytest.fixture(scope="module")
def film():
    pytest.importorskip("PIL")
    sys.path.insert(0, str(TOOLS))
    try:
        import village_film
    finally:
        sys.path.remove(str(TOOLS))
    return village_film


def test_the_film_takes_the_places_the_baker_names(film, parts):
    game = source("CataclysmVillageFilm.cpp")
    views = game[game.index("const FView Views[]") : game.index("const TCHAR* const Ways[]")]
    assert tuple(re.findall(r'\{TEXT\("(\w+)"\)', views)) == film.VIEWS
    data, named, at = parts["VIEW"], [], 2
    for _ in range(struct.unpack_from("<H", data)[0]):
        named.append(data[at + 1 : at + 1 + data[at]].decode("ascii"))
        at += 1 + data[at] + 8
    assert set(film.VIEWS) | {"walk_ends"} == set(named), "every place the film stands at is in the floor's file, and no other"


def test_the_film_script_reads_what_the_game_says_and_notices_what_spoils_a_picture(film):
    log = "\n".join((
        "[2026.12.30-20.00.00:000][  1]LogCataclysm: Display: VILLAGE FILM: Death's village hamlets, seed 41",
        "[2026.12.30-20.00.01:000][ 90]LogCataclysm: Display: VILLAGE LIGHT: try 1, the moon and the sky 1.000 times the code's",
        "[2026.12.30-20.00.01:000][ 90]LogCataclysm: Display: VILLAGE LIGHT: try 1, the moon and the sky 1.000 times the code's",
        "[2026.12.30-20.00.02:000][180]LogCataclysm: Display: VILLAGE COST: the walk, no pictures taken: 9.1 ms a frame",
        "[2026.12.30-20.00.03:000][181]LogCataclysm: Display: MEMORY: 5120 MB used, 5300 MB at most",
        "[2026.12.30-20.00.04:000][182]LogTemp: Display: nothing of ours",
    ))
    assert film.said(log) == ["VILLAGE FILM: Death's village hamlets, seed 41", "VILLAGE LIGHT: try 1, the moon and the sky 1.000 times the code's",
                              "VILLAGE COST: the walk, no pictures taken: 9.1 ms a frame", "MEMORY: 5120 MB used, 5300 MB at most"]
    assert film.broken(log) == [], "CONTROL: a clean log spoils nothing"
    for spoiled in ("LogMaterial: Error: Failed to compile Material /Game/Models/Village/M_Village_Ground.M_Village_Ground",
                    "LogCataclysm: Warning: Death's village hamlets ... MISSING, AND LEFT OUT: SM_Village_house_1 (3 places).",
                    "LogCataclysm: Error: VILLAGE LIGHT: NOT REACHED. The floor is 31.0 of 255"):
        assert film.broken(log + "\n" + spoiled) == [spoiled]
    # A dungeon played through its place: the village, the town or the battlefield.
    played = ["DUNGEON FILM: ended with 1362 pictures", "DUNGEON COST: among twelve creatures on floor 2: 7.6 ms on the graphics card"]
    assert film.said("\n".join(f"LogCataclysm: Display: {line}" for line in played)) == played
    assert film.broken("LogCataclysm: Error: DUNGEON FILM: the player is stuck") == ["LogCataclysm: Error: DUNGEON FILM: the player is stuck"]
    for words in ("DUNGEON FILM: ended with", "DUNGEON COST: ", 'TEXT("boss.png")', 'Equals(TEXT("town")', 'Equals(TEXT("field")', 'Equals(TEXT("village")'):
        assert words in source("CataclysmVillageDungeonFilm.cpp")
    # The game's own words, so that the script and the game do not drift apart.
    game = source("CataclysmVillageFilm.cpp") + source("CataclysmVillageGround.cpp")
    for words in ("VILLAGE FILM: ended with", "VILLAGE COST: ", "VILLAGE MEMORY: ", "VILLAGE VIEW: ", "VILLAGE LIGHT: ", "MISSING, AND LEFT OUT"):
        assert words in game


def test_a_damaged_file_is_refused_by_the_sum_in_its_head_on_both_sides(baker, committed):
    assert struct.unpack("<I", committed[8:12])[0] == baker.sum_of(committed[4:8] + committed[12:])
    assert baker.sum_of(b"") == 0x811C9DC5 and baker.sum_of(b"a") == 0xE40C292C, "FNV-1a of 32 bits, by its published values"
    for name, spoiled in (("cut off", committed[: len(committed) // 2]),
                          ("damaged", committed[:90000] + bytes([committed[90000] ^ 0x5A]) + committed[90001:]),
                          ("another length", committed[:7] + b"\x7f" + committed[8:])):
        with pytest.raises(ValueError, match="the sum in its head"):
            baker.unpacked(spoiled)
        assert name
    # The game works the same sum out, over the same bytes, and asks it before it unpacks.
    game = source("CataclysmVillageFile.cpp")
    sum_of = game[game.index("uint32 FCataclysmVillageFile::SumOf") : game.index("bool FCataclysmVillageFile::Read")]
    assert f"{0x811C9DC5}u" in sum_of and f"{0x01000193}u" in sum_of
    assert "Index = 4" in sum_of and "Index < 8 || Index >= 12" in sum_of, "the length's four bytes and all after the sum's own four"
    read = game[game.index("bool FCataclysmVillageFile::Read") :]
    assert read.index("Sum != SumOf(Bytes)") < read.index("UncompressMemory"), "the sum is asked before anything is unpacked"
    assert "Bytes.GetData() + 12, Bytes.Num() - 12" in read


# THE SMALL SCENE: the drawing's small sheet, baked, brought into the game and laid beside the drawing (2026-12-30) ---------------


@pytest.fixture
def small_made(monkeypatch):
    """`generate_village_small.py` with an editor that answers anything: the script itself starts only inside the editor."""
    from unittest import mock

    before = set(sys.modules)
    monkeypatch.setitem(sys.modules, "unreal", mock.MagicMock())
    monkeypatch.syspath_prepend(str(TOOLS))
    import generate_village_small

    yield generate_village_small
    for name in set(sys.modules) - before:
        if name.startswith("generate_"):
            del sys.modules[name]


def test_the_night_is_the_small_scenes_accepted_night(small_made):
    """The night the owner accepted on the small scene (2026-12-30) is the whole village's since 2026-12-31: the moon's and the
    sky light's strength and the sky light's colour are the small scene's own numbers, not a share of the dungeons' light."""
    small = small_made
    header = source("CataclysmVillageGround.h")
    moon = float(re.search(r"MoonIntensity = ([\d.]+)f", header).group(1))
    night = float(re.search(r"SkyIntensity = ([\d.]+)f", header).group(1))
    assert (moon, night) == (small.MOON, small.SKY)
    colour = re.search(r"SkyColour\(\) \{ return FLinearColor\(([\d.]+)f, ([\d.]+)f, ([\d.]+)f\); \}", header)
    assert colour, "the sky light's colour is written as three numbers"
    assert tuple(float(v) for v in colour.groups()) == small.SKY_COLOUR
    # THE LANTERN that stands where the plan has candles is the small scene's too.
    lamp = {key: float(re.search(rf"{name} = ([\d.]+)f", header).group(1))
            for key, name in (("strength", "LanternStrength"), ("reach", "LanternReachCm"), ("exponent", "LanternExponent"), ("source", "LanternFlameRadiusCm"))}
    assert lamp == {key: small.LAMP[key] for key in lamp}
    # THE MOON STANDS 38 DEGREES UP: its light's fall is the sine of that.
    x, y, z = (float(v) for v in re.search(r"MoonGoes\(\) \{ return FVector\(([-\d.]+), ([-\d.]+), ([-\d.]+)\); \}", header).groups())
    assert (x * x + y * y + z * z) ** 0.5 == pytest.approx(1.0, abs=0.002)
    assert -z == pytest.approx(np.sin(np.radians(38.0)), abs=0.002)


def declared_in(words: str) -> list:
    """The names a shader's words make themselves, each as often as it is made: `float3 A = ..., B = ...;` makes A and B."""
    out = []
    for statement in words.split(";"):
        found = re.match(r"\s*(?:float[234]?|FTurned)\s+(.*)", statement, re.S)
        if not found:
            continue
        depth, item, items = 0, "", []
        for letter in found.group(1):
            depth += (letter == "(") - (letter == ")")
            if letter == "," and depth == 0:
                items.append(item)
                item = ""
            else:
                item += letter
        out += [name.group(1) for name in (re.match(r"\s*(\w+)", one) for one in (*items, item)) if name]
    return out


@pytest.mark.parametrize("small", [False, True])
def test_every_material_of_the_village_is_given_what_its_words_name(small, monkeypatch):
    """With the small scene's look and without it (2026-12-31): words that name something they are not given do not compile, and
    that is seen only in a machine turn."""
    from unittest import mock

    class Library:
        def __init__(self):
            self.numbers, self.pictures = {}, {}

        def set_material_instance_scalar_parameter_value(self, one, key, value):
            self.numbers[key] = value

        def get_material_instance_scalar_parameter_value(self, one, key):
            return self.numbers[key]

        def set_material_instance_texture_parameter_value(self, one, key, picture):
            self.pictures.setdefault(key, []).append(picture)

        def __getattr__(self, name):
            return lambda *given, **more: None

    before = set(sys.modules)
    monkeypatch.setitem(sys.modules, "unreal", mock.MagicMock())
    monkeypatch.syspath_prepend(str(TOOLS))
    import generate_village as village

    try:
        written, editor = [], mock.MagicMock()
        editor.LIBRARY = Library()
        monkeypatch.setattr(village, "fx", editor)
        monkeypatch.setattr(village, "begun", lambda name, tangent: (mock.MagicMock(), mock.MagicMock()))
        monkeypatch.setattr(village, "finish", lambda *given, **more: None)
        monkeypatch.setattr(village, "there", lambda path: path)
        monkeypatch.setattr(village, "replace", lambda path: None)
        monkeypatch.setattr(village, "code", lambda g, words, asked, returns, extra=(): written.append((words, set(asked), {name for name, _ in extra})) or mock.MagicMock())
        village.ground_material(small)
        village.piece_material(small)
        village.small_materials(small)
        if small:
            village.card_material()
        turns = village.TURNS
    finally:
        for name in set(sys.modules) - before:
            if name.startswith("generate_"):
                del sys.modules[name]
    assert len(written) == (8 if small else 7), "the ground; a piece and from where it is seen; the tuft, the stone, the flame, the prints; and the card"
    engine = {"Parameters", "Turned"}
    for words, asked, more in written:
        words = re.sub(r"//[^\n]*", "", words.replace(turns, ""))
        named = set(re.findall(r"(?<![\w.])([A-Z]\w*)", words))
        samplers = {name for name in named if name.endswith("Sampler")}
        assert {name.removesuffix("Sampler") for name in samplers} <= asked, "a picture is read through a picture's own sampler"
        made = declared_in(words)
        assert named - samplers - set(made) - asked - more - engine == set(), "the words name only what they are given or have made themselves"
        assert sorted(made) == sorted(set(made)) and not set(made) & asked, "no name is made twice, and none that is given is made again"
        assert not re.findall(r"\b[A-Z][A-Z_0-9]{2,}\b", words), "every number is put in"
    ground = written[0][0]
    pictures = editor.LIBRARY.pictures["Colour"]
    if small:
        assert "GrassC.Sample" in ground and "FrostedC.Sample" in ground and "RutM.SampleBias" in ground and "EarthA" not in ground
        assert sum("/Small/T_Small_old_wood_colour" in one for one in pictures) == 1, "boards take the small scene's old wood"
        assert sum("/Small/T_Small_bark_colour" in one for one in pictures) == 2, "bark: on the first trees beyond the fence, and on the small scene's own tree"
    else:
        assert "EarthA.Sample" in ground and "GrassC" not in ground
        assert not any("/Small/" in one for one in pictures)
    # CONTROL: a name nobody gives is noticed.
    assert declared_in("float3 A = lerp(B, C, 0.5), Deep = Nobody; A = B; float A = 1") == ["A", "Deep", "A"]


def test_every_look_of_the_small_scene_is_given_what_its_words_name(small_made, monkeypatch):
    """A material whose words name something it is not given does not compile, and that is seen only in a machine turn."""
    from unittest import mock

    written = []
    monkeypatch.setattr(small_made, "fx", mock.MagicMock())
    monkeypatch.setattr(small_made, "begun", lambda name, tangent, **more: (mock.MagicMock(), mock.MagicMock()))
    monkeypatch.setattr(small_made, "finish", lambda *given, **more: None)
    monkeypatch.setattr(small_made, "instance", lambda *given, **more: None)
    monkeypatch.setattr(small_made, "there", lambda path: path)
    monkeypatch.setattr(small_made, "code", lambda g, words, asked, returns, extra=(): written.append((words, set(asked), {name for name, _ in extra})) or mock.MagicMock())
    rows = {name: {"frost": frost} for name, frost in (("tree", 0.5), ("grass", "x"), ("road", 0.42), ("lantern", 0.3), ("board", 0.45))}
    small_made.materials(rows, {"twig": ((0, 0, 0), (1, 1, 1), 0.9)}, (6, 0.0))
    assert len(written) == 6, "the floor, the road, the unfolded forms, the plain looks, the card and the lamp's bars"
    road = written[1][0]
    assert "M.g" in road and "IceC.Sample" in road and "Inside" in road, "the ice is the road's own, where the masks' green says water stood: no form with a rim of its own"
    engine = {"Parameters", "TangentToWorld", "TransformTangentVectorToWorld", "Sample"}
    for words, asked, more in written:
        words = re.sub(r"//[^\n]*", "", words)
        declared = set(re.findall(r"\bfloat[234]?\s+([A-Z]\w*)", words))
        named = set(re.findall(r"(?<![\w.])([A-Z]\w*)", words))
        samplers = {name for name in named if name.endswith("Sampler")}
        assert {name.removesuffix("Sampler") for name in samplers} <= asked, "a picture is read through a picture's own sampler"
        assert named - samplers - declared - asked - more - engine == set(), "the words name only what they are given or have made themselves"
        assert asked <= named, "nothing is given that the words do not use"
        for out in more:
            assert re.search(rf"\b{out} = ", words), f"{out} is set"
        assert re.search(r"\breturn [^;]+;\s*$", words), "the words end by answering the colour"
        assert set(re.findall(r"\b(\w+)\.Sample\(", words)) <= asked


def test_the_small_scenes_list_is_what_the_game_reads(small_made):
    told = {"game_camera": {"before_the_tree_cm": 230.0},
            "models": {"tree_a_bark": {"look": "bark"}, "row_tree_tufts": {"look": "card"}, "lantern_horn": {"look": "horn"}, "lantern_iron": {"look": "iron"}, "row_road_strip": {"look": "road"}},
            "rows": {"tree": {"models": ["tree_a_bark", "row_tree_tufts"], "frost": 0.5, "large": {"eye": (-240, -520, 300), "at": (10, 0, 135), "wide": 62.0}, "person": (150, -60, 0)},
                     "road": {"models": ["row_road_strip"], "frost": 0.42, "large": {"eye": (-25, -235, 200), "at": (10, -40, 0), "wide": 62.0}, "person": (-5, 150, 0)},
                     "lantern": {"models": ["lantern_iron", "lantern_horn"], "frost": 0.3, "large": {"eye": (35, -150, 105), "at": (0, 0, 17), "wide": 52.0}, "person": (150, 30, 0),
                                 "lamp": (0.0, 0.0, 14.5)}}}
    made = small_made.game_list(told)
    tree, road, lantern = made["rows"]
    # THE DRAWING'S UP THE SCREEN IS THE WORLD'S X AND ITS RIGHT THE WORLD'S Y, as the village itself lies; a row every 40 m.
    assert small_made.placed(1, (30.0, 200.0, 5.0)) == [54200.0, 30.0, 5.0]
    assert made["turn"] == 90.0 and tree["at"] == [50000.0, 0.0, 0.0] and lantern["at"] == [58000.0, 0.0, 0.0]
    assert tree["views"][0] == {"name": "tree_large", "eye": [49480.0, -240.0, 300.0], "at": [50000.0, 10.0, 135.0], "wide": 62.0}
    assert tree["views"][1] == {"name": "tree_game", "body": [49770.0, 150.0, 0.0]}, "the body stands before the tree, where the drawing's own view looks"
    assert road["views"][1]["body"] == [54150.0, -5.0, 0.0]
    assert [one["look"].rsplit(".", 1)[1] for one in tree["models"]] == ["MI_Small_Floor_tree", "MI_Small_bark", "M_Small_Card"] and road["models"][1]["look"].endswith("MI_Small_Road")
    assert [one["shadow"] for one in lantern["models"]] == [False, True, False], "the horn round the flame casts no shadow, or no light would get out"
    assert "lamp" not in tree and lantern["lamp"]["at"] == [58000.0, 0.0, 14.5] and lantern["lamp"]["reach"] == 350.0
    # THE FLAME HAS A SIZE, its bars' shades are painted into its light, and it casts no shadow of this project's one hardness.
    assert lantern["lamp"]["source"] == 2.0 and lantern["lamp"]["function"].endswith("M_Small_Bars") and "shadows" not in lantern["lamp"]
    # THREE NIGHTS IN ONE RUN: the sum's, a quarter darker and a quarter lighter. The sky's light is a picture of the sky the moon
    # lights, so only the moon's strength differs.
    assert [(night["name"], night["moon"]) for night in made["lights"]] == [("dim", 0.39), ("sum", 0.52), ("bright", 0.65)]
    assert {(night["sky"], tuple(night["sky_colour"]), tuple(night["moon_colour"])) for night in made["lights"]} == {(25.1, (1.0, 0.605, 0.446), (0.86, 0.93, 1.0))}
    assert made["carries"] == [800.0, 800.0, 50.0], "the unseen block under a row is as wide as the row's floor"

    def keys(thing) -> set:
        if isinstance(thing, dict):
            return set(thing) | {key for value in thing.values() for key in keys(value)}
        return {key for value in thing for key in keys(value)} if isinstance(thing, list) else set()

    game = source("CataclysmVillageSmallFilm.cpp")
    read = set(re.findall(r'(?:Field|PlaceOf)\((?:\*?\w+, )?TEXT\("(\w+)"\)', game))
    assert read == keys(made), "the game reads every word of the list, and no word that is not in it"


def test_a_picture_from_the_players_camera_shows_the_place_it_is_named_for():
    """In the first run nothing carried the body: it fell, and five pictures 'from the player's distance' showed another place."""
    game = source("CataclysmVillageSmallFilm.cpp")
    assert 'SetCollisionProfileName(TEXT("BlockAll"))' in game and "Carries / 50.0" in game, "an unseen block under every row carries, its top the row's ground"
    assert "BodyMayBeOff = 5.0;" in game and "Off.Size() > BodyMayBeOff" in game
    refused = game[game.index("Off.Size() > BodyMayBeOff") :]
    assert refused.index("bFailed = true;") < refused.index("RequestScreenshot"), "no picture is asked for while the body stands elsewhere, and the run fails"
    assert "DisableMovement" not in game, "the body stands on the block as on any floor; it is not held in the air"
    assert "SetGameCameraCutThisFrame()" in game, "nothing of the frames before a jump stays in a picture"
    assert "SetLightFunctionMaterial(Bars)" in game and "SetCastShadows(false)" in game


def test_the_roads_strip_has_round_clods_and_ice_without_an_edge():
    np = pytest.importorskip("numpy")
    sys.path[:0] = [str(TOOLS), str(TOOLS / "models")]
    try:
        import village_small_bake as bake
    finally:
        del sys.path[:2]
    high, dark, is_road, ice = bake.rut_strip()
    step = bake.RUT[0][0] / bake.RUT[1][0]
    down, across = np.gradient(high, step)
    assert np.hypot(down, across).max() < 2.5, "no lump or rut has a wall: the height is smoothed before its slopes are made"
    assert high.max() < 5.5 and high.min() > -6.5, "a clod is at most 3 cm, on a shoulder of 1.3 and uneven ground"
    assert abs(high[0] - high[-1]).max() < 0.8, "the strip comes again along the road without a step"
    # THE ICE: only in the deeper right rut, level, and thinning out over at least 3 cm at its sides, so no line stands round it.
    rows, columns = np.nonzero(ice > 0.02)
    assert 0.002 < (ice > 0.02).mean() < 0.01 and (columns * step - bake.RUT[0][0] / 2).min() > 40 and (columns * step - bake.RUT[0][0] / 2).max() < 90
    widest = np.argmax((ice > 0.98).sum(1))
    thin = ((ice[widest] > 0.02) & (ice[widest] < 0.98)).sum() * step / 2
    assert 3.0 <= thin <= 5.0, "its last 3 to 5 cm thin out"
    assert np.abs(np.gradient(ice, step, axis=1)).max() < 0.6 and np.abs(np.gradient(ice, step, axis=0)).max() < 0.6, "the ice has no edge"
    assert np.abs(across[ice > 0.999]).max() < 0.05 and np.abs(down[ice > 0.999]).max() < 0.3, "its top is level from side to side and sinks gently towards a puddle's ends"


def test_the_floor_round_the_lantern_is_measured_where_it_lies():
    pytest.importorskip("PIL")
    from PIL import Image, ImageDraw

    sys.path.insert(0, str(TOOLS))
    try:
        import village_small
    finally:
        del sys.path[0]
    # A FLOOR OF 110 within a metre and a half of the lantern and of 75 beyond it, as the player's camera shows a round place.
    picture = Image.new("RGB", (2560, 1080), (75, 75, 75))
    paint = ImageDraw.Draw(picture)
    paint.ellipse((1040 - 240, 540 - 208, 1040 + 240, 540 + 208), fill=(110, 110, 110))
    paint.rectangle((1034, 522, 1046, 534), fill=(255, 255, 255))
    near, far = village_small.round_the_lamp(picture)
    assert "1 m from the lantern: (110, 110, 110), on average 110 of 255" in near and "2 m from the lantern: (75, 75, 75), on average 75 of 255" in far


def test_the_small_scene_is_cut_as_the_drawing_shows_it():
    pytest.importorskip("PIL")
    from PIL import Image

    sys.path[:0] = [str(TOOLS), str(TOOLS / "models")]
    try:
        import village_small
        import village_small_sheet as drawn
    finally:
        del sys.path[:2]
    assert village_small.DRAWN == drawn.LARGE and village_small.PART == drawn.PART
    game = source("CataclysmVillageSmallFilm.cpp")
    assert f"DrawnWide = {drawn.LARGE[0]}.0;" in game and f"DrawnHigh = {drawn.LARGE[1]}.0;" in game
    # A PICTURE WHOSE RED IS HOW FAR ACROSS A POINT LIES and whose green how far down, each of 255.
    screen = Image.new("RGB", drawn.SCREEN)
    screen.putdata([(x * 255 // drawn.SCREEN[0], y * 255 // drawn.SCREEN[1], 0) for y in range(drawn.SCREEN[1]) for x in range(drawn.SCREEN[0])])
    near, far = village_small.cut(screen, True), village_small.cut(screen, False)
    assert near.size == far.size == drawn.LARGE
    # NEAR: the whole height, and the middle 1553 of 2560 across.
    assert near.getpixel((0, 0))[0] == pytest.approx(255 * (2560 - 1553) / 2 / 2560, abs=2) and near.getpixel((869, 604))[1] >= 252
    # FROM THE PLAYER'S DISTANCE: the drawing's own part of the screen, point for point.
    assert far.getpixel((0, 0))[:2] == (845 * 255 // 2560, 238 * 255 // 1080) and far.getpixel((869, 604))[:2] == (1714 * 255 // 2560, 841 * 255 // 1080)
    found = village_small.seen(Image.new("RGB", (40, 40), (60, 70, 80)))
    assert tuple(found["lit"]) == (60, 70, 80) and found["blue"] == pytest.approx(80 / 60)
