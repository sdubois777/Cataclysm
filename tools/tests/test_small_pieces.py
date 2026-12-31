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
