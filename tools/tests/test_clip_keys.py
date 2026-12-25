"""How every clip of ours is written (`put_keys` in `tools/generate_own_movements.py`)."""
from __future__ import annotations

import pathlib
import re
import subprocess
import sys
import types

import pytest

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
#: A back fin of the Brute, which points straight down, as the editor's rest pose gives it: rounded, so its length is not 1.
FIN = (-0.2764, -0.65085, 0.2764, -0.65085)


def test_every_rotation_written_is_of_length_1(monkeypatch):
    """The engine stores three angles, and for a bone that points straight up or down it loses the tilt of a rotation that is a little longer or shorter:
    the fingers of the Void Nexus were drawn 597.74 cm from where they belong (2026-12-24)."""
    written, packed = {}, []
    control = types.SimpleNamespace(
        open_bracket=lambda *_: None, close_bracket=lambda *_: None, remove_all_bone_tracks=lambda *_: None, set_frame_rate=lambda *_: None,
        set_number_of_frames=lambda *_: None, add_bone_curve=lambda *_: True,
        set_bone_track_keys=lambda bone, places, turns, sizes, _: written.update({bone: (places, turns)}) or True)
    unreal = types.SimpleNamespace(
        Paths=types.SimpleNamespace(project_dir=lambda: "", convert_relative_path_to_full=lambda path: path),
        FrameRate=lambda *_: None, FrameNumber=lambda *_: None, Vector=lambda *parts: parts, Quat=lambda *parts: parts,
        CataclysmAnimationAuthoring=types.SimpleNamespace(pack_every_picture_of=lambda one: packed.append(one) or True))
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.delitem(sys.modules, "generate_own_movements", raising=False)
    import generate_own_movements
    monkeypatch.delitem(sys.modules, "generate_own_movements")
    clip = types.SimpleNamespace(get_editor_property=lambda name: control)
    generate_own_movements.put_keys(clip, "a clip", [{"fin": ((1.0, 2.0, 3.0), FIN)}] * 2)
    assert packed == [clip], "the game is given every picture of it"
    places, turns = written["fin"]
    assert sum(part * part for part in FIN) != pytest.approx(1.0, abs=1e-6)
    assert places == [(1.0, 2.0, 3.0)] * 2
    for turn in turns:
        assert sum(part * part for part in turn) == pytest.approx(1.0, abs=1e-12)
        assert turn == pytest.approx(FIN, abs=1e-4)


@pytest.mark.parametrize("missing", [("/Game/EnemyMovementsFromPacks", "/Game/PlayerMovementsFromPacks"), ()])
def test_the_packing_script_takes_every_folder_that_is_there(monkeypatch, missing):
    """Two of its folders are made from art packs and are not in git: one that is missing is no error, and one that is there is taken."""
    class Clip:
        def get_play_length(self):
            return 1.0
    looked, packed = [], []
    library = types.SimpleNamespace(
        does_directory_exist=lambda folder: folder not in missing, list_assets=lambda folder, recursive: looked.append(folder) or [folder + "/A"],
        save_loaded_asset=lambda clip, only_if_is_dirty: True)
    monkeypatch.setitem(sys.modules, "unreal", types.SimpleNamespace(
        AnimSequence=Clip, EditorAssetLibrary=library, load_asset=lambda path: Clip(), log=lambda text: None,
        CataclysmAnimationAuthoring=types.SimpleNamespace(pack_every_picture_of=lambda one: packed.append(one) or True)))
    monkeypatch.delitem(sys.modules, "pack_every_picture", raising=False)
    import pack_every_picture
    monkeypatch.delitem(sys.modules, "pack_every_picture")
    pack_every_picture.main()
    assert looked == [folder for folder in pack_every_picture.FOLDERS if folder not in missing]
    assert len(packed) == len(looked) == 4 - len(missing)


def test_the_game_is_given_every_picture_of_our_clips():
    """The files say at which rate a clip was made and at which it is packed. 268 of ours were packed at half of it until 2026-12-24, so what the game
    showed was up to 26 cm off at a hand and 2.5 m at the tip of an axe, for one picture."""
    rate = re.compile(rb"(Source|Target) Frame Rate\x00.{4}([\d.]+)\x00", re.DOTALL)
    listed = subprocess.run(["git", "ls-files", "game/Content"], cwd=TOOLS.parent, capture_output=True, text=True, check=True).stdout.splitlines()
    read, halved = 0, []
    for name in listed:
        if name.endswith(".uasset") and (path := TOOLS.parent / name).stat().st_size > 1000:  # smaller: git's stand-in for the file
            rates = dict(rate.findall(path.read_bytes()))
            read += len(rates) == 2
            if len(rates) == 2 and rates[b"Source"] != rates[b"Target"]:
                halved.append(name)
    if not read:
        pytest.skip("the clips are not fetched here")
    assert not halved, f"{len(halved)} of {read} clips, the first {halved[:3]}: tools/pack_every_picture.py corrects them"


def test_nobody_else_writes_a_clips_keys():
    """A second place that writes them would need the same care."""
    those = [path.name for path in sorted(TOOLS.glob("*.py")) if ".set_bone_track_keys(" in path.read_text(encoding="utf-8")]
    assert those == ["generate_own_movements.py"]
