"""How every clip of ours is written (`put_keys` in `tools/generate_own_movements.py`)."""
from __future__ import annotations

import pathlib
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
    written = {}
    control = types.SimpleNamespace(
        open_bracket=lambda *_: None, close_bracket=lambda *_: None, remove_all_bone_tracks=lambda *_: None, set_frame_rate=lambda *_: None,
        set_number_of_frames=lambda *_: None, add_bone_curve=lambda *_: True,
        set_bone_track_keys=lambda bone, places, turns, sizes, _: written.update({bone: (places, turns)}) or True)
    unreal = types.SimpleNamespace(
        Paths=types.SimpleNamespace(project_dir=lambda: "", convert_relative_path_to_full=lambda path: path),
        FrameRate=lambda *_: None, FrameNumber=lambda *_: None, Vector=lambda *parts: parts, Quat=lambda *parts: parts)
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.delitem(sys.modules, "generate_own_movements", raising=False)
    import generate_own_movements
    monkeypatch.delitem(sys.modules, "generate_own_movements")
    clip = types.SimpleNamespace(get_editor_property=lambda name: control)
    generate_own_movements.put_keys(clip, "a clip", [{"fin": ((1.0, 2.0, 3.0), FIN)}] * 2)
    places, turns = written["fin"]
    assert sum(part * part for part in FIN) != pytest.approx(1.0, abs=1e-6)
    assert places == [(1.0, 2.0, 3.0)] * 2
    for turn in turns:
        assert sum(part * part for part in turn) == pytest.approx(1.0, abs=1e-12)
        assert turn == pytest.approx(FIN, abs=1e-4)


def test_nobody_else_writes_a_clips_keys():
    """A second place that writes them would need the same care."""
    those = [path.name for path in sorted(TOOLS.glob("*.py")) if ".set_bone_track_keys(" in path.read_text(encoding="utf-8")]
    assert those == ["generate_own_movements.py"]
