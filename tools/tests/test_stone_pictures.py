"""The stone floor and wall: that they repeat without a seam and keep to the brightness that was ordered. Worked out small, without Blender."""

from __future__ import annotations

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import stone_pictures as stone  # noqa: E402

SMALL = 256


@pytest.fixture(scope="module", params=["floor", "wall"])
def made(request):
    return request.param, stone.pictures(request.param, SMALL)


def test_the_right_side_goes_on_at_the_left_one_and_the_top_at_the_bottom(made, monkeypatch):
    """Worked out with its edges in the middle of the stone, it is the same picture moved: so nothing in it knows where the edges are."""
    kind, pictures = made
    line = np.arange(SMALL) + 0.5
    monkeypatch.setattr(stone, "grid", lambda size: np.meshgrid((line + SMALL // 2) / size, (line + SMALL // 4) / size))
    for here, there in zip(pictures, stone.pictures(kind, SMALL), strict=True):
        moved = np.roll(here, (-(SMALL // 4), -(SMALL // 2)), (0, 1))
        # A dot that lies exactly on a border may fall to either side.
        assert np.mean(np.abs(moved - there).max(-1) > 0.02) < 0.004


@pytest.mark.parametrize(("many", "up"), [(9, 9), (40, 40), (110, 3)])
def test_the_noise_goes_round(many, up):
    u, v = np.random.default_rng(1).uniform(0, 1, (2, 500))
    here = stone.noise(u, v, many, up, 5)
    assert np.allclose(here, stone.noise(u + 1, v, many, up, 5), atol=1e-4) and np.allclose(here, stone.noise(u, v - 1, many, up, 5), atol=1e-4)
    assert here.std() > 0.15


def test_the_pictures_hold_what_they_promise(made):
    kind, (colour, normal, third) = made
    for picture in (colour, normal, third):
        assert picture.shape == (SMALL, SMALL, 3) and np.isfinite(picture).all() and picture.min() >= 0 and picture.max() <= 1
    # MEDIUM GREY: not darker than the light floor of our own pictures, whose stone reflects about a tenth to a fifth of the light.
    light = np.where(colour <= 0.04045, colour / 12.92, ((colour + 0.055) / 1.055) ** 2.4).mean((0, 1))
    assert 0.11 < light.mean() < 0.20 and np.ptp(light) < 0.03
    assert normal[..., 2].mean() > 0.9 and abs(normal[..., :2].mean() - 0.5) < 0.02
    assert np.percentile(third[..., 2], 1) < 0.5 < np.percentile(third[..., 2], 60)
