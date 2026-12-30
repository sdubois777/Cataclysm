"""The models of War's machines and of the common devices: the import script, the table and the picture script name the same."""
from __future__ import annotations

import ast
import importlib
import pathlib
import re
import struct
import sys
import types
import zlib
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import body_shots  # noqa: E402
import fbx_size  # noqa: E402

CODE = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"


def named_by_the_import(constant: str) -> set[str]:
    """Read out of the script's text: it runs only inside the editor."""
    for line in ast.parse((ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")).body:
        if isinstance(line, ast.Assign) and line.targets[0].id == constant:
            return {f"{thing}_{part}" for thing, parts in ast.literal_eval(line.value).items() for part in parts.split()}
    raise AssertionError(f"import_machines.py has no {constant}")


def named_in(files: list[str], macro: str) -> set[str]:
    return {name for file in files for name in re.findall(rf'{macro}\("(\w+)"\)', (CODE / file).read_text(encoding="utf-8"))}


def test_every_model_of_war_the_code_shows_is_imported_and_none_is_left_over():
    # THE PICTURE COMMAND SHOWS THE THREE THINGS no skill's code puts on the floor yet.
    shown = named_in(["CataclysmMinionBodiesWar.cpp", "CataclysmWarSpearLooks.cpp", "CataclysmBodyShots.cpp"], "CATACLYSM_WAR")
    assert shown == named_by_the_import("MACHINES")
    assert len(shown) == 79


def test_every_common_device_the_code_shows_is_imported_and_none_is_left_over():
    assert named_in(["CataclysmMinionBodiesCommon.cpp"], "CATACLYSM_DEVICE") == named_by_the_import("HAND_DEVICES")


def test_the_light_of_the_devices_has_the_name_the_code_sets():
    script = (ROOT / "tools" / "import_machines.py").read_text(encoding="utf-8")
    code = (CODE / "CataclysmMinionBodies.cpp").read_text(encoding="utf-8")
    name = re.search(r'LightParameter\(TEXT\("(\w+)"\)\)', code)
    assert name and f'LIGHT_PARAMETER = "{name[1]}"' in script


def test_the_models_are_in_the_packaged_game():
    config = (ROOT / "game" / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    assert '+DirectoriesToAlwaysCook=(Path="/Game/Models")' in config


def waited(plays_from: float) -> tuple[bool, float]:
    """Whether pictures may be taken, and after how many seconds that is known, when the game is started at `plays_from`."""
    clock = [0.0]

    def sleep(seconds: float) -> None:
        clock[0] += seconds

    return body_shots.nobody_plays_for_a_minute(lambda: clock[0] >= plays_from, lambda: clock[0], sleep), clock[0]


def test_pictures_are_taken_once_nobody_has_played_for_a_minute():
    assert waited(plays_from=100.0) == (True, 60.0)


def test_pictures_are_given_up_at_once_when_somebody_plays():
    assert waited(plays_from=0.0) == (False, 0.0)
    assert waited(plays_from=30.0) == (False, 30.0)


def test_the_game_never_asks_for_an_unpacked_clip():
    """Only an editor holds one. The owner's build of 2026-12-24 stopped as soon as a servant put on its body; no test of the editor could see it."""
    switches = re.compile(r"\bSet(?:DisableRetargeting|UseRAWData|UseSourceData)\s*\(")
    unpacked = re.compile(r"\bGetBoneTransform\s*\([^;]*?\btrue\s*\)\s*;")
    assert switches.search("GetRequiredBones().SetDisableRetargeting(true);")
    assert unpacked.search("Clip.GetBoneTransform(First, Bone,\n FAnimExtractContext(0.0), /*bUseRawData=*/true);")
    read, found = 0, []
    for file in sorted((ROOT / "game/Source").rglob("*")):
        if file.suffix not in (".cpp", ".h"):
            continue
        read += 1
        text = file.read_text(encoding="utf-8")
        # A TEST MAY READ THE UNPACKED CLIP to compare with it: tests are never packaged.
        if switches.search(text) or ("Tests" not in file.parts and unpacked.search(text)):
            found.append(file.name)
    assert read > 500
    assert not found, f"these stop the packaged game: {found}"


def an_fbx(corners: list[tuple[float, float, float]]) -> bytes:
    """A binary .fbx file with one mesh inside another node, as Blender writes it."""

    def node(at: int, name: bytes, holds: bytes, count: int, inner=None) -> bytes:
        begins = at + 25 + len(name) + len(holds)
        inside = inner(begins) + bytes(25) if inner else b""
        return struct.pack("<QQQB", begins + len(inside), count, len(holds), len(name)) + name + holds + inside

    numbers = [axis for corner in corners for axis in corner]
    packed = zlib.compress(struct.pack(f"<{len(numbers)}d", *numbers))
    vertices = b"d" + struct.pack("<III", len(numbers), 1, len(packed)) + packed
    begins = fbx_size.BEGINS + bytes(23 - len(fbx_size.BEGINS)) + struct.pack("<I", 7500)
    named = b"S" + struct.pack("<I", 4) + b"Mesh"
    return begins + node(27, b"Objects", named, 1, lambda at: node(at, b"Vertices", vertices, 1)) + bytes(25)


CORNERS = [(-10.0, -2.0, 0.0), (30.0, 5.0, 40.0), (0.0, 0.0, -1.0)]


def test_a_models_size_is_read_out_of_its_file(tmp_path):
    file = tmp_path / "Axe.fbx"
    file.write_bytes(an_fbx(CORNERS))
    assert fbx_size.corners(file) == ((-10.0, -2.0, -1.0), (30.0, 5.0, 40.0))
    assert fbx_size.in_unreal(*fbx_size.corners(file)) == ((-10.0, -5.0, -1.0), (30.0, 2.0, 40.0))
    file.write_bytes(b"; FBX 7.4.0 project file")
    with pytest.raises(ValueError, match="no binary"):
        fbx_size.corners(file)


@pytest.fixture
def imports(tmp_path, monkeypatch):
    """The import script with every file from Blender there and nothing in the game yet. `unreal` answers anything it is asked."""
    unreal = mock.MagicMock()
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.delitem(sys.modules, "import_machines", raising=False)
    script = importlib.import_module("import_machines")
    monkeypatch.setattr(script, "FROM", tmp_path)
    for folder, begins, third, parts in (("War", "war", "orm", script.MACHINES),
                                         ("Devices", "device", "rough_shade_glow", script.HAND_DEVICES)):
        (tmp_path / folder).mkdir()
        for name in ("colour", "normal", third):
            (tmp_path / folder / f"{begins}_{name}.png").write_bytes(b"")
        for name in script.names(parts):
            (tmp_path / folder / f"{name}.fbx").write_bytes(an_fbx(CORNERS))
    script.made = set()
    script.assets.does_asset_exist.side_effect = lambda path: path in script.made
    script.tools.create_asset.side_effect = lambda name, place, *_: script.made.add(f"{place}/{name}") or mock.MagicMock()
    script.box = types.SimpleNamespace(min=types.SimpleNamespace(x=-10.0, y=-5.0, z=-1.0),
                                       max=types.SimpleNamespace(x=30.0, y=2.0, z=40.4))

    def load(path):
        script.made.add(path)
        one = mock.MagicMock()
        one.get_bounding_box.return_value = script.box
        return one

    unreal.load_asset.side_effect = load
    yield script
    monkeypatch.delitem(sys.modules, "import_machines", raising=False)


def test_the_import_makes_every_file(imports):
    imports.main()
    assert len(imports.made) == 94


@pytest.mark.parametrize("file", ["War/Winch_drum.fbx", "Devices/device_normal.png"])
def test_the_import_ends_with_an_error_before_it_makes_anything_when_a_file_is_missing(imports, tmp_path, file):
    (tmp_path / file).unlink()
    with pytest.raises(RuntimeError, match=pathlib.Path(file).name):
        imports.main()
    assert not imports.made


def test_the_import_makes_nothing_again(imports):
    imports.made.add("/Game/Models/War/T_War_orm")
    with pytest.raises(RuntimeError, match="1 of 94 are there already"):
        imports.main()
    assert len(imports.made) == 1


def test_a_new_machine_comes_in_alone_when_all_else_is_there(imports):
    imports.main()
    bent = {one for one in imports.made if "ShieldWallRound" in one}
    imports.made -= bent
    imports.tools.reset_mock()
    imports.main()
    brought = imports.tools.import_asset_tasks.call_args_list
    assert len(bent) == len(brought) == 7
    assert bent <= imports.made
    # CONTROL: with one part of it there it is no new machine.
    imports.made -= set(sorted(bent)[1:])
    with pytest.raises(RuntimeError, match="88 of 94 are there already"):
        imports.main()


def test_the_import_ends_with_an_error_when_a_model_is_not_as_large_as_in_its_file(imports):
    imports.box.max.z = 41.1
    with pytest.raises(RuntimeError, match="85 models are not as large"):
        imports.main()
