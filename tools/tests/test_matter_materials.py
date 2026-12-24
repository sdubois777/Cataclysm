"""The four pictures of smoke, slag, splashes and cracks are what their script draws, and the materials that wear them can be built."""
import pathlib
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import generate_effect_textures as drawing  # noqa: E402
import generate_matter_materials as matter  # noqa: E402
from PIL import Image  # noqa: E402
from test_enemy_effects import MATERIALS  # noqa: E402


@pytest.fixture(scope="module")
def made():
    with pytest.MonkeyPatch.context() as patch:
        patch.setattr(drawing, "PICTURES", matter.PICTURES)
        return {name: matter.picture(name) for name in matter.PICTURES}


@pytest.mark.parametrize("name", sorted(matter.PICTURES))
def test_the_file_is_what_the_script_draws(made, name):
    path = drawing.FOLDER / f"{name}.png"
    if path.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{path.name} is a Git LFS pointer in this checkout, not the picture")
    assert Image.open(path).tobytes() == made[name].tobytes()


@pytest.mark.parametrize("name", sorted(matter.PICTURES))
def test_a_shape_is_black_all_round_its_edge(made, name):
    picture, last = made[name], made[name].width - 1
    assert max(picture.getpixel(at) for i in range(last + 1) for at in ((i, 0), (i, last), (0, i), (last, i))) == 0


def test_the_materials_wear_these_pictures_and_change_only_what_the_parent_has():
    for name, (shape, noise, numbers) in matter.INSTANCES.items():
        assert shape in matter.PICTURES and noise in MATERIALS.PICTURES, name
        assert set(numbers) <= set(MATERIALS.SCALARS), name
    assert not set(matter.INSTANCES) & set(MATERIALS.INSTANCES) and not set(matter.PICTURES) & set(MATERIALS.PICTURES)


def test_about_a_third_of_the_lump_glows(made):
    """And the dark crust covers the other two."""
    body = [value for value in made["T_FX_Slag"].tobytes() if value > 20]
    assert 0.25 <= sum(value > 110 for value in body) / len(body) <= 0.4


def test_the_cracks_are_darker_the_farther_out(made):
    """The material eats the darkest parts first, so the cracks run out from the middle as the particle's alpha rises."""
    picture = made["T_FX_Break"]
    size, half = picture.width, picture.width / 2.0
    brightest = [0] * 10
    for spot, value in enumerate(picture.tobytes()):
        ring = int(((spot % size + 0.5 - half) ** 2 + (spot // size + 0.5 - half) ** 2) ** 0.5 / half * 10.0)
        if ring < 10:
            brightest[ring] = max(brightest[ring], value)
    # The first tenth is where they all begin, and no brighter than the next.
    rings = brightest[1:9]
    assert rings == sorted(rings, reverse=True), rings
    # BRIGHT ONLY NEAR THE MIDDLE, the outer third nearly dark, and still drawn to the edge: 2026-12-24, when they lay there like lightning.
    assert rings[0] >= 170 and 20 <= rings[7] <= rings[5] <= 90, rings
