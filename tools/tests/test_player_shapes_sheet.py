"""What tools/models/player_shapes_sheet.py promises without Blender: which shapes it lays beside which, and where it refuses to work.
NOTHING IN THIS FILE SAYS THAT A SHAPE LOOKS RIGHT: that is what the sheet is for.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))

import player_shapes_sheet as sheet  # noqa: E402


def files(folder: pathlib.Path, name: str, parts=("Body", "Head")) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    for part in parts:
        (folder / f"{name}_{part}.fbx").write_bytes(b"x")


def test_each_shape_to_choose_from_stands_beside_the_build_as_it_stands_today(tmp_path):
    before = tmp_path / "today"
    for letter in ("B", "A"):
        files(tmp_path / "shapes" / f"WomanLean_{letter}", f"WomanLean_{letter}")
    files(tmp_path / "shapes" / "ManHeavy_B", "ManHeavy_B")
    files(tmp_path / "shapes" / "WomanAthletic_A", "WomanAthletic_A", parts=("Body",))          # a shape without its head is no shape
    files(before / "WomanLean", "WomanLean")
    found = sheet.which_of(tmp_path, before)
    assert list(found) == ["ManHeavy", "WomanLean"]
    assert list(found["WomanLean"]) == ["today", "A, limbs free", "B, limbs told"]
    assert found["WomanLean"]["today"] == (before / "WomanLean" / "WomanLean_Body.fbx", before / "WomanLean" / "WomanLean_Head.fbx")
    assert list(found["ManHeavy"]) == ["B, limbs told"]                                         # nothing of today lies there: no such column
    assert sheet.plain("B, limbs told") == "B,_limbs_told" and list(sheet.VIEWS) == ["front", "three quarters", "side", "back"]
    assert sheet.CELL[0] >= 300                                                                # four whole figures in a row, each wide enough to judge


def test_it_works_only_outside_every_repository_and_says_when_there_are_no_shapes(tmp_path, capsys, monkeypatch):
    import subprocess

    monkeypatch.setattr(subprocess, "run", lambda *_, **__: (_ for _ in ()).throw(AssertionError("Blender was started")))
    assert sheet.main([str(tmp_path)]) == 1 and "NO SHAPES" in capsys.readouterr().out
    (tmp_path / ".git").mkdir()
    files(tmp_path / "in" / "shapes" / "WomanLean_A", "WomanLean_A")
    assert sheet.main([str(tmp_path / "in")]) == 2 and "REFUSED" in capsys.readouterr().out
    assert sheet.main([]) == 2
