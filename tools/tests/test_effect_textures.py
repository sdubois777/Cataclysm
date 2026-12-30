"""The pictures our own effects are drawn with are what their script makes, and have the two properties they need."""
import pathlib
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import generate_effect_textures as textures  # noqa: E402
from PIL import Image  # noqa: E402


@pytest.fixture(scope="module")
def made():
    return {name: textures.picture(name) for name in textures.PICTURES}


@pytest.mark.parametrize("name", sorted(textures.PICTURES))
def test_the_file_is_what_the_script_makes(made, name):
    path = textures.FOLDER / f"{name}.png"
    if path.read_bytes().startswith(b"version https://git-lfs"):
        pytest.skip(f"{path.name} is a Git LFS pointer in this checkout, not the picture")
    assert Image.open(path).tobytes() == made[name].tobytes()


@pytest.mark.parametrize("name", ["T_FX_Flame", "T_FX_Soft", "T_FX_Ember"])
def test_a_shape_is_black_all_round_its_edge(made, name):
    """A sprite whose picture is not black at its edge is seen as a square."""
    picture, last = made[name], textures.SIZE - 1
    edge = [picture.getpixel(at) for i in range(textures.SIZE) for at in ((i, 0), (i, last), (0, i), (last, i))]
    assert max(edge) == 0
    assert max(picture.tobytes()) > 200


@pytest.mark.parametrize("name", ["T_FX_Noise", "T_FX_Streaks"])
def test_a_noise_repeats_without_a_seam(made, name):
    """The step from the last column to the first is no larger than the largest step inside the picture."""
    picture, size = made[name], textures.SIZE

    def step(x, y, over, down):
        return abs(picture.getpixel((x, y)) - picture.getpixel(((x + over) % size, (y + down) % size)))

    for over, down in ((1, 0), (0, 1)):
        steps = {(x, y): step(x, y, over, down) for x in range(size) for y in range(size)}
        seam = max(value for (x, y), value in steps.items() if (x if over else y) == size - 1)
        inside = max(value for (x, y), value in steps.items() if (x if over else y) != size - 1)
        assert seam <= inside
    assert min(picture.tobytes()) > 30, "black in a noise makes holes that visibly slide"
