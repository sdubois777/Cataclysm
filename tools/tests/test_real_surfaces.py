"""Real surfaces (`tools/models/real_surfaces.py`): what of it is plain arithmetic and file finding. The materials themselves lie
outside the repository (`C:/mat` or `CATACLYSM_MATERIALS`); the one test that reads them skips with the path when they are absent.
What a surface looks like is judged on pictures, not here.
"""

from __future__ import annotations

import pathlib
import sys

import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(MODELS))

import real_surfaces as rs  # noqa: E402


def test_a_pristine_piece_is_worn_nowhere_and_a_beaten_one_wherever_wear_begins():
    for how_early in (0.0, 0.3, 0.7, 1.0):
        assert rs.worn_at(1.0, how_early) == 0.0
    assert rs.worn_at(0.0, 0.0) == 0.0                      # a place that never wears stays clean on the most beaten piece
    assert rs.worn_at(0.0, 0.3) == pytest.approx(1.0) and rs.worn_at(0.0, 1.0) == 1.0
    assert rs.worn_at(0.6, 0.6) == 0.0 < rs.worn_at(0.6, 0.75) < rs.worn_at(0.6, 0.9) == pytest.approx(1.0)


def test_wear_grows_as_the_condition_falls():
    for how_early in (0.2, 0.5, 0.8, 1.0):
        worn = [rs.worn_at(condition / 10, how_early) for condition in range(11)]
        assert all(a >= b for a, b in zip(worn, worn[1:], strict=False)), (how_early, worn)


def test_a_materials_pictures_are_found_under_both_libraries_names(tmp_path, monkeypatch):
    for name in ("Leather014_2K-JPG_Color.jpg", "Leather014_2K-JPG_Roughness.jpg", "Leather014_2K-JPG_Displacement.jpg", "Leather014_2K-JPG_NormalGL.jpg"):
        (tmp_path / "ambientcg" / "Leather014").mkdir(parents=True, exist_ok=True)
        (tmp_path / "ambientcg" / "Leather014" / name).write_bytes(b"")
    for name in ("brown_leather_albedo_2k.jpg", "brown_leather_rough_2k.jpg", "brown_leather_disp_2k.jpg", "brown_leather_ao_2k.jpg", "brown_leather_nor_gl_2k.jpg"):
        (tmp_path / "polyhaven" / "brown_leather").mkdir(parents=True, exist_ok=True)
        (tmp_path / "polyhaven" / "brown_leather" / name).write_bytes(b"")
    monkeypatch.setattr(rs, "HOME", tmp_path)
    first, second = rs.files("Leather014"), rs.files("brown_leather")
    assert {what: path.name for what, path in first.items()} == {"colour": "Leather014_2K-JPG_Color.jpg", "rough": "Leather014_2K-JPG_Roughness.jpg", "height": "Leather014_2K-JPG_Displacement.jpg"}
    assert set(second) == {"colour", "rough", "height", "occlusion"} and second["colour"].name == "brown_leather_albedo_2k.jpg"


def test_a_material_that_is_not_there_is_named_with_the_folder(tmp_path, monkeypatch):
    monkeypatch.setattr(rs, "HOME", tmp_path)
    with pytest.raises(FileNotFoundError, match="Leather014"):
        rs.files("Leather014")
    (tmp_path / "ambientcg" / "Leather014").mkdir(parents=True)
    (tmp_path / "ambientcg" / "Leather014" / "Leather014_2K-JPG_Color.jpg").write_bytes(b"")
    with pytest.raises(FileNotFoundError, match="rough"):
        rs.files("Leather014")


def test_no_mask_and_no_colour_comes_out_of_clouds():
    # the one chance in it is which way a panel is turned; clouds of noise are what made every surface look made up
    text = (MODELS / "real_surfaces.py").read_text(encoding="utf-8")
    for clouds in ('"TexNoise"', '"TexVoronoi"', '"TexMusgrave"', '"TexWave"', '"TexMagic"'):
        assert clouds not in text, clouds
    assert text.count('"TexWhiteNoise"') == 1


def test_a_look_wears_as_leather_cloth_or_steel_and_keeps_what_the_bake_reads():
    assert rs.Look("Leather014").kind == "leather" and rs.Look("Leather014").size == 1.0
    assert set(rs.LABELS) == {"clean colour", "clean rough", "clean metal", "height", "wear", "Condition"}
    text = (MODELS / "real_surfaces.py").read_text(encoding="utf-8")
    for label in rs.LABELS:
        assert f'"{label}"' in text.split("def surface(")[1], label


def test_every_material_on_the_disk_that_has_a_size_has_its_three_pictures():
    if not rs.HOME.is_dir():
        pytest.skip(f"the materials are not here: {rs.HOME} is missing (they are kept outside the repository)")
    here = {folder.name for source in rs.HOME.iterdir() if source.is_dir() for folder in source.iterdir()}
    sized = sorted(here & set(rs.TILE))
    assert len(sized) >= 12
    for name in sized:
        assert {"colour", "rough", "height"} <= set(rs.files(name)), name
