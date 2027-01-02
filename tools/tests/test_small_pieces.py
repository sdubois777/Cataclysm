"""The rings, necklaces and relics: a recipe and a picture for every base, and no two pictures alike in outline."""

from __future__ import annotations

import itertools
import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
Image = pytest.importorskip("PIL.Image")
TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(TOOLS), str(TOOLS / "models")]

import item_pictures  # noqa: E402
import small_pieces  # noqa: E402


def bases():
    return [row for row in item_pictures.rows() if row.startswith(("Ring_", "Necklace_", "Relic_"))]


def outline(base):
    """Where the piece covers its cell, at 48 dots."""
    picture = item_pictures.SOURCE / f"{item_pictures.name_for(base)}.png"
    if picture.read_bytes()[:7] == b"version":
        pytest.skip("git LFS has not fetched the pictures, so there is only a pointer to each")
    whole = Image.open(picture).getchannel("A")
    return np.asarray(whole.resize((48, 48))) > 100


def shared(a, b):
    return (a & b).sum() / (a | b).sum()


def test_every_ring_necklace_and_relic_has_a_recipe_and_a_picture():
    assert len(bases()) >= 18
    assert sorted(small_pieces.RECIPES) == sorted(bases())
    missing = [base for base in bases() if not (item_pictures.SOURCE / f"{item_pictures.name_for(base)}.png").exists()]
    assert not missing


def test_no_two_of_them_share_an_outline():
    drawn = {base: outline(base) for base in bases()}
    alike = {(a, b): round(float(shared(drawn[a], drawn[b])), 2) for a, b in itertools.combinations(drawn, 2)}
    print(sorted(alike.items(), key=lambda pair: -pair[1])[:5])
    assert not {pair: much for pair, much in alike.items() if much > 0.75}


def test_every_piece_has_a_true_size_and_every_part_a_material():
    """A unit of a recipe is so many centimetres, and a part's look is a photograph's, a solid metal's or a stone's."""
    import re

    import small_surface

    for base in bases():
        cm = small_pieces.CM.get(base, small_pieces.CM[base.split("_")[0]])
        assert 2.0 <= 10 * cm <= 25.0, f"{base} would be {10 * cm} cm high"
    code = (TOOLS / "models" / "small_kit.py").read_text(encoding="utf-8")
    clear = set(re.findall(r'"([a-z ]+)": \(\(', code.partition("CLEAR = {")[2].partition("_MADE")[0]))
    known = set(small_surface.LOOKS) | set(small_surface.ALLOYS) | clear | {"pearl", "moonstone", "pane"}
    recipes = (TOOLS / "models" / "small_pieces.py").read_text(encoding="utf-8")
    parts = re.findall(r'\b(?:hoop|sweep|rope|lathe|mesh|disc|carved|box|panel|stone|strands)\(f?"[^"]*", "([^"]+)"', recipes)
    assert len(parts) > 100
    assert not set(parts) - known


def test_an_old_metal_is_darker_in_its_corners_and_paler_where_it_is_rubbed():
    import small_surface

    light = lambda colour: 0.2126 * colour[0] + 0.7152 * colour[1] + 0.0722 * colour[2]  # noqa: E731
    for look, colour in small_surface.ALLOYS.items():
        assert light(small_surface.GROWN[look]) < 0.35 * light(colour) < light(colour) < light([a * b for a, b in zip(colour, small_surface.PALER[look], strict=True)])
