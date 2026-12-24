"""The six pictures of smoke, slag, drops and cracks are what their script draws, and the materials that wear them can be built."""
import math
import pathlib
import re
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
    # Of a picture of three numbers, the one that says how much is there.
    picture, last = made[name].getchannel(0), made[name].width - 1
    assert max(picture.getpixel(at) for i in range(last + 1) for at in ((i, 0), (i, last), (0, i), (last, i))) == 0


def test_the_materials_wear_these_pictures_and_change_only_what_the_parent_has():
    for name, (shape, noise, numbers) in matter.INSTANCES.items():
        assert shape in matter.PICTURES and noise in MATERIALS.PICTURES, name
        assert set(numbers) <= set(MATERIALS.SCALARS), name
    assert {shape for shape, *_ in [*matter.INSTANCES.values(), *matter.WORDS.values()]} == set(matter.PICTURES), "a picture nothing wears"
    assert not set(matter.INSTANCES) & set(MATERIALS.INSTANCES) and not set(matter.PICTURES) & set(MATERIALS.PICTURES)


def test_about_a_third_of_the_lump_glows(made):
    """And the dark crust covers the other two."""
    body = [value for value in made["T_FX_Slag"].tobytes() if value > 20]
    assert 0.25 <= sum(value > 110 for value in body) / len(body) <= 0.4


def bends(corners):
    turns = [math.atan2(by - ay, bx - ax) for (ax, ay), (bx, by) in zip(corners, corners[1:], strict=False)]
    return [abs((after - before + math.pi) % math.tau - math.pi) for before, after in zip(turns, turns[1:], strict=False)]


def test_an_area_breaks_in_a_star_of_a_few_bent_cracks_and_not_in_lightning():
    """The coordinating session, 2026-12-24: 5 to 7 of them to 85 to 100% of the radius, a hard bend of 20 to 50 degrees every 30 to 60 cm, at
    most two short side cracks each."""
    lines = matter.star()
    cracks, sides = [one for one in lines if len(one) > 2], [one for one in lines if len(one) == 2]
    assert 5 <= len(cracks) <= 7 and lines == cracks + sides
    for corners in cracks:
        assert math.hypot(*corners[0]) <= 10.0 and 0.85 <= math.hypot(*corners[-1]) / matter.RADIUS_CM <= 1.0
        assert all(20.0 <= math.degrees(bend) <= 50.0 for bend in bends(corners))
        assert all(30.0 <= math.dist(a, b) <= 60.0 for a, b in zip(corners, corners[1:-1], strict=False)) and math.dist(*corners[-2:]) <= 92.0
        assert sum(side[0] in corners for side in sides) <= 2
    assert all(any(side[0] in corners for corners in cracks) and math.dist(*side) <= 36.0 for side in sides)


def test_the_rims_are_seen_along_the_whole_crack_and_the_glow_only_in_its_inner_half(made):
    rims, opening, glow = (channel.tobytes() for channel in made["T_FX_Crack"].split())
    size = made["T_FX_Crack"].width
    cm = matter.RADIUS_CM / matter.REACHES * 2.0 / size

    def across(channel, corners, how_far):
        """How many centimetres of a line across this crack are bright, at a share of the radius."""
        far = how_far * matter.RADIUS_CM
        a, b = next((a, b) for a, b in zip(corners, corners[1:], strict=False) if math.hypot(*a) <= far <= math.hypot(*b))
        t = (far - math.hypot(*a)) / (math.hypot(*b) - math.hypot(*a))
        x, y, turn = a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), math.atan2(b[1] - a[1], b[0] - a[0])
        spots = [(x - d * cm * math.sin(turn), y + d * cm * math.cos(turn)) for d in range(-round(14 / cm), round(14 / cm) + 1)]
        return sum(channel[int(size / 2 - py / cm) * size + int(size / 2 + px / cm)] > 110 for px, py in spots) * cm

    cracks = [one for one in matter.star() if len(one) > 2]
    for corners in cracks:
        for how_far, least, most in ((0.3, 6.0, 12.0), (0.8, 1.5, 6.5)):
            wide = across(opening, corners, how_far)
            assert least <= wide <= most and across(rims, corners, how_far) >= wide + 4.0, (how_far, wide)
    assert 1.5 <= sum(across(glow, one, 0.3) for one in cracks) / len(cracks) <= 3.5
    # The size of a spot's place from the middle, in the radius.
    out = [math.hypot(spot % size + 0.5 - size / 2, spot // size + 0.5 - size / 2) * cm / matter.RADIUS_CM for spot in range(size * size) if glow[spot] > 25]
    assert max(out) <= 0.55


def test_the_rims_go_last_and_all_is_gone_at_eight_tenths_of_a_second():
    words = matter.WORDS["M_FX_Crack"][1]
    ends = {name: float(re.search(rf"{name} = .*smoothstep\([\d.]+, ([\d.]+), T\)", words)[1]) for name in ("Open", "Rim")}
    glow = float(re.search(r"A\.b \* Here \* \(1 - smoothstep\([\d.]+, ([\d.]+), T\)", words)[1])
    assert glow <= 0.2 < ends["Open"] < ends["Rim"] <= matter.CRACK_LASTS == 0.8
    # A RIM LETS A QUARTER OF THE FLOOR'S BRIGHTNESS THROUGH, as a picture shows it: a twentieth of its light.
    assert 0.9 <= float(re.search(r"Rim = A\.r \* ([\d.]+)", words)[1]) <= 0.97


def test_the_smoke_is_lit_from_one_side(made):
    """The upper left of each puff, where the dungeons' sun stands for the game's camera, is much lighter than its lower right."""
    there, light, _ = made["T_FX_Puff"].split()
    cell = there.width // 2
    for which in range(4):
        lit, shaded = [], []
        for spot in range(cell * cell):
            x, y = spot % cell, spot // cell
            at = (which % 2 * cell + x, which // 2 * cell + y)
            if there.getpixel(at) > 128:
                toward = matter.SUN[0] * (x / cell - 0.5) - matter.SUN[1] * (y / cell - 0.5)
                if abs(toward) > 0.12:
                    (lit if toward > 0 else shaded).append(light.getpixel(at))
        assert sum(lit) / len(lit) >= 2.0 * sum(shaded) / len(shaded), which


def test_a_third_of_the_drops_are_lumps_a_third_threads_and_a_third_blobs(made):
    """The pictures of 2026-12-24: each was the same lens with two tips, and together they looked like petals."""
    picture = made["T_FX_Drop"]
    cell = picture.width // 3
    for spot in range(9):
        column, row = spot % 3, spot // 3
        body = [(x, y) for y in range(cell) for x in range(cell) if picture.getpixel((column * cell + x, row * cell + y)) > 60]
        wide, tall = (max(one[n] for one in body) - min(one[n] for one in body) + 1 for n in (0, 1))
        rows = [sum(one[1] == y for one in body) for y in range(min(one[1] for one in body), max(one[1] for one in body) + 1)]
        if column == matter.LUMP:
            assert 0.8 <= wide / tall <= 1.25 and len(body) >= 0.68 * wide * tall
        elif column == matter.THREAD:
            quarter = len(rows) // 4
            assert 4.0 <= tall / max(rows) <= 8.0
            assert sum(rows[:quarter]) >= 2.0 * sum(rows[-quarter:]), "thick in front, which is above, and thin behind"
        else:
            assert len(body) <= 0.8 * wide * tall


def test_a_drop_on_the_floor_is_a_round_patch_without_a_tip(made):
    picture, half = made["T_FX_Splash"], made["T_FX_Splash"].width / 2.0
    edge = []
    for turn in range(72):
        way = turn / 72 * math.tau
        edge.append(max(far for far in range(int(0.62 * half)) if picture.getpixel((int(half - 0.06 * half + far * math.cos(way)), int(half - 0.05 * half - far * math.sin(way)))) > 30))
    assert max(edge) <= 1.9 * min(edge) and max(edge) >= 1.1 * min(edge)
    assert max(abs(a - b) for a, b in zip(edge, edge[1:] + edge[:1], strict=True)) <= 0.12 * half
