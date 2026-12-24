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
        return {name: drawing.picture(name) for name in matter.PICTURES}


@pytest.mark.parametrize("name", sorted(matter.PICTURES))
def test_the_file_is_what_the_script_draws(made, name):
    path = drawing.FOLDER / f"{name}.png"
    if path.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{path.name} is a Git LFS pointer in this checkout, not the picture")
    assert Image.open(path).tobytes() == made[name].tobytes()


@pytest.mark.parametrize("name", sorted(matter.PICTURES))
def test_a_shape_is_black_all_round_its_edge(made, name):
    picture, last = made[name], drawing.SIZE - 1
    assert max(picture.getpixel(at) for i in range(drawing.SIZE) for at in ((i, 0), (i, last), (0, i), (last, i))) == 0


def test_the_materials_wear_these_pictures_and_change_only_what_the_parent_has():
    for name, (shape, noise, numbers) in matter.INSTANCES.items():
        assert shape in matter.PICTURES and noise in MATERIALS.PICTURES, name
        assert set(numbers) <= set(MATERIALS.SCALARS), name
    assert not set(matter.INSTANCES) & set(MATERIALS.INSTANCES) and not set(matter.PICTURES) & set(MATERIALS.PICTURES)


def test_about_a_third_of_the_lump_glows(made):
    body = [value for value in made["T_FX_Slag"].tobytes() if value > 20]
    assert 0.25 <= sum(value > 110 for value in body) / len(body) <= 0.5


def test_the_cracks_are_darker_the_farther_out(made):
    """The material eats the darkest parts first, so the cracks run out from the middle as the particle's alpha rises."""
    picture, half = made["T_FX_Break"], drawing.SIZE / 2.0

    def brightest(low, high):
        return max(picture.getpixel((x, y)) for x in range(drawing.SIZE) for y in range(drawing.SIZE)
                   if low <= ((x + 0.5 - half) ** 2 + (y + 0.5 - half) ** 2) ** 0.5 / half < high)
    rings = [brightest(n / 10, (n + 1) / 10) for n in range(9)]
    assert rings == sorted(rings, reverse=True) and rings[-1] > 70, rings
