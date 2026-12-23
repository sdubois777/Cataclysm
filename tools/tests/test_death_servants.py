"""`tools/generate_death_servants.py`: the light of a servant's eyes, and which servants it dresses. No editor is started."""
from __future__ import annotations

import pathlib
import sys
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]


@pytest.fixture
def servants(monkeypatch):
    monkeypatch.syspath_prepend(str(ROOT / "tools"))
    before = set(sys.modules)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        import generate_death_servants
        yield generate_death_servants
    for name in set(sys.modules) - before:
        del sys.modules[name]


def eyes(right_x=-3.2):
    return {"eye_l": {"bone": "head", "at": [3.2, 9.463, 169.775]}, "eye_r": {"bone": "head", "at": [right_x, 9.463, 169.775]}}


def test_only_what_is_near_an_eye_shines(servants):
    said = servants.with_eyes(eyes())
    assert "float3(abs(P.x) - 3.200, P.y - 9.463, P.z - 169.775)" in said
    assert not any(word in said for word in ("SIDE", "AHEAD", "UP)"))
    assert servants.SCALARS["Deep"] == 0.9
    assert servants.SCALARS["Least"] == pytest.approx(1 / 3, abs=0.01)
    assert "float Eye = Near * smoothstep(0.55, 0.95, Told.z)" in said


def test_eyes_that_do_not_stand_opposite_each_other_are_refused(servants):
    with pytest.raises(ValueError, match="opposite"):
        servants.with_eyes(eyes(right_x=-3.0))


def test_only_the_servants_whose_body_is_there_are_dressed(servants, monkeypatch, tmp_path):
    (tmp_path / "servant_places.json").write_text('{"sockets": {}}', encoding="utf-8")
    monkeypatch.setenv("CATACLYSM_MODEL_FOLDER", str(tmp_path))
    monkeypatch.setattr(servants, "look", lambda places: "the material")
    dressed = []
    monkeypatch.setattr(servants.signs, "found", lambda path: dressed.append(path) or mock.MagicMock(get_editor_property=lambda name: [mock.MagicMock()]))
    monkeypatch.setattr(servants.fx, "save", lambda body: None)
    there = {f"{servants.HERE}/SK_Husk", f"{servants.HERE}/SK_BoneReaper"}
    monkeypatch.setattr(servants.unreal.EditorAssetLibrary, "does_asset_exist", lambda path: path in there)
    servants.build()
    assert set(dressed) == there
    there.clear()
    monkeypatch.setattr(servants.fx, "stop", mock.Mock(side_effect=SystemExit))
    with pytest.raises(SystemExit):
        servants.build()
    assert "none of the servants" in servants.fx.stop.call_args[0][0]
