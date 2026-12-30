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


@pytest.mark.parametrize("name", ["T_FX_Arc", "T_FX_ArcEdge", "T_FX_ArcThin", "T_FX_ArcLine"])
def test_an_arc_is_one_surface_with_a_clean_outer_edge(made, name):
    """Rows of strokes were rows of drops (the Greatsword's film of 2026-12-30). Along the arc nothing may rise again, and its outer edge is a circle."""
    import math
    picture = made[name]
    size = picture.size[0]
    half = size / 2.0

    def at(out: float, degrees: float) -> int:
        turn = math.radians(degrees)
        return picture.getpixel((round(half - 0.5 + math.sin(turn) * out * half), round(half - 0.5 - math.cos(turn) * out * half)))
    # THE OUTER EDGE: nothing beyond 0.96 of the half picture, and something just inside it, the whole tail long.
    for degrees in range(2, int(textures.ARC_TAIL) - 12, 4):
        assert at(0.975, degrees) == 0 and at(0.94, degrees) > 0, degrees
    # ALONG IT IT ONLY COOLS, at every distance from the middle: no value is higher than the one before it. Asked of the shape itself, because a
    # dot of the picture lies a little nearer or farther than the place asked for.
    band = {"T_FX_Arc": 0.30, "T_FX_ArcEdge": 0.10, "T_FX_ArcThin": 0.13, "T_FX_ArcLine": 0.05}[name]
    for out in (0.955, 0.94, 0.96 * (1.0 - band / 2.0)):
        along = [textures.arc_at(band, math.sin(math.radians(degrees)) * out, math.cos(math.radians(degrees)) * out)
                 for degrees in range(0, int(textures.ARC_TAIL) + 20)]
        assert all(later <= earlier for earlier, later in zip(along, along[1:], strict=False)) and along[0] > 0.3 and along[-1] == 0.0, out
    # AND NOTHING LIES AHEAD OF THE HEAD OR ON THE OTHER HALF.
    assert all(at(0.94, degrees) == 0 for degrees in range(-170, -8, 6))
    edge = [picture.getpixel(place) for i in range(size) for place in ((i, 0), (i, size - 1), (0, i), (size - 1, i))]
    assert max(edge) == 0

