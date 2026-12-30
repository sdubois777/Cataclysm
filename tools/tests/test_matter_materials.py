"""The eight pictures of smoke, slag, drops and cracks are what their script draws, and the materials that wear them can be built."""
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
    assert {shape for shape, *_ in matter.INSTANCES.values()} | {shape for shapes, _ in matter.WORDS.values() for shape in shapes.values()} == set(matter.PICTURES), "a picture nothing wears"
    assert not set(matter.INSTANCES) & set(MATERIALS.INSTANCES) and not set(matter.PICTURES) & set(MATERIALS.PICTURES)


def test_about_a_third_of_the_lump_glows(made):
    """And the dark crust covers the other two."""
    body = [value for value in made["T_FX_Slag"].tobytes() if value > 20]
    assert 0.25 <= sum(value > 110 for value in body) / len(body) <= 0.4


def bends(corners):
    turns = [math.atan2(by - ay, bx - ax) for (ax, ay), (bx, by) in zip(corners, corners[1:], strict=False)]
    return [abs((after - before + math.pi) % math.tau - math.pi) for before, after in zip(turns, turns[1:], strict=False)]


@pytest.mark.parametrize("name", sorted(matter.STARS))
def test_an_area_breaks_in_a_star_of_a_few_bent_cracks_and_not_in_lightning(name):
    """The coordinating session, 2026-12-24: 5 to 7 of them, 9 to 11 in a large area, to 85 to 100% of the radius, a hard bend of 20 to 50 degrees
    every 30 to 60 cm, at most two short side cracks each."""
    radius, count, begin = matter.STARS[name]
    cracks, sides, _ = matter.star(name)
    assert len(cracks) == count and (5 <= count <= 7 if radius < 300.0 else 9 <= count <= 11 if radius < 800.0 else count == 16)
    for corners in cracks:
        assert 0.7 * begin <= math.hypot(*corners[0]) <= 1.35 * begin and 0.85 <= math.hypot(*corners[-1]) / radius <= 1.0
        assert all(20.0 <= math.degrees(bend) <= 50.0 for bend in bends(corners))
        assert all(30.0 <= math.dist(a, b) <= 60.0 for a, b in zip(corners, corners[1:-1], strict=False)) and math.dist(*corners[-2:]) <= 100.0
        assert sum(side[0] in corners for side in sides) <= 2
    assert all(any(side[0] in corners for corners in cracks) and sum(map(math.dist, side, side[1:])) <= 45.0 for side in sides)


def test_no_picture_of_cracks_is_stretched_more_than_one_and_six_tenths():
    """Up to the largest area a skill strikes, 15 metres. Each picture is taken from where the one before it stops."""
    drawn_for = [radius for radius, *_ in matter.STARS.values()]
    assert drawn_for == sorted(drawn_for) and matter.STRETCHES <= 1.6 and drawn_for[-1] * matter.STRETCHES >= 1500.0
    words = matter.WORDS["M_FX_Crack"][1]
    for name in list(matter.STARS)[:-1]:
        assert words.count(f"Radius < {round(matter.STARS[name][0] * matter.STRETCHES, 1)}") == 2, name


@pytest.mark.parametrize("name", sorted(matter.STARS))
def test_a_crack_narrows_evenly_to_a_point_and_glows_only_in_its_inner_half(made, name):
    """10 cm wide where it begins, 2 to 3 shortly before its end. Its edge is where the first number is a half."""
    near, _, glow = (channel.tobytes() for channel in made[name].split())
    radius, size = matter.STARS[name][0], made[name].width
    cm = radius / matter.REACHES * 2.0 / size

    def across(channel, corners, share, least):
        whole = sum(map(math.dist, corners, corners[1:]))
        left = share * whole
        for a, b in zip(corners, corners[1:], strict=False):
            long = math.dist(a, b)
            if left <= long:
                break
            left -= long
        turn = math.atan2(b[1] - a[1], b[0] - a[0])
        x, y = a[0] + left * math.cos(turn), a[1] + left * math.sin(turn)
        tenths = [(x - d / 4 * math.sin(turn), y + d / 4 * math.cos(turn)) for d in range(-44, 45)]
        return sum(channel[int(size / 2 - py / cm) * size + int(size / 2 + px / cm)] > least for px, py in tenths) / 4

    cracks, _, _ = matter.star(name)
    middling = {share: sum(across(near, one, share + beside, 127) for one in cracks for beside in (-0.02, 0.0, 0.02)) / len(cracks) / 3
                for share in (0.12, 0.35, 0.6, 0.85)}
    assert 8.0 <= middling[0.12] <= 11.0 and 1.7 <= middling[0.85] <= 4.2, middling
    assert middling[0.12] > middling[0.35] > middling[0.6] > middling[0.85], middling
    assert max(across(near, one, 0.997, 127) for one in cracks) <= 2.0, "it ends in a point"
    assert 0.8 <= sum(across(glow, one, 0.25, 60) for one in cracks) / len(cracks) <= 3.0
    out = [math.hypot(spot % size + 0.5 - size / 2, spot // size + 0.5 - size / 2) * cm / radius for spot in range(size * size) if glow[spot] > 25]
    assert max(out) <= 0.55


def test_floor_is_seen_in_the_middle_of_a_struck_circle(made):
    """Three or four loose slabs and no black blob (2026-12-24)."""
    for name, (radius, count, begin) in matter.STARS.items():
        near, size = made[name].getchannel(0), made[name].width
        cm = radius / matter.REACHES * 2.0 / size
        reach = int(0.75 * begin / cm)
        inside = [near.getpixel((size // 2 + x, size // 2 + y)) for y in range(-reach, reach + 1) for x in range(-reach, reach + 1) if math.hypot(x, y) <= reach]
        assert sum(value < 128 for value in inside) >= 0.55 * len(inside), name
        assert len(matter.star(name)[2]) == count + 5, "a seam from crack to crack, one in the middle and four from it: four slabs"


def test_the_glow_goes_first_and_all_is_gone_at_eight_tenths_of_a_second():
    words = matter.WORDS["M_FX_Crack"][1]
    stays = float(re.search(r"Stays = 1 - smoothstep\([\d.]+, ([\d.]+), T\)", words)[1])
    glow = float(re.search(r"A\[0\]\.b \* In\.x \* \(1 - smoothstep\([\d.]+, ([\d.]+), T\)", words)[1])
    assert glow <= 0.2 < 0.7 <= stays <= matter.CRACK_LASTS == 0.8
    # THE EDGE TOWARD THE SUN IS A LITTLE LIGHTER than the floor and no lamp.
    assert max(map(float, re.findall(r"0\.\d+", matter.LIP))) <= 0.06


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


def test_the_drops_on_the_floor_have_nine_shapes(made):
    """The coordinating session, 2026-12-24: at least four. Any two differ in a sixth of what they cover together, however they are turned by a quarter."""
    picture = made["T_FX_Spot"]
    cell = picture.width // 3
    small = [picture.crop((n % 3 * cell, n // 3 * cell, (n % 3 + 1) * cell, (n // 3 + 1) * cell)).resize((40, 40)) for n in range(9)]
    shapes = [[{at for at, value in enumerate(one.rotate(90 * turn).tobytes()) if value > 40} for turn in range(4)] for one in small]
    for n, first in enumerate(shapes):
        assert len(first[0]) >= 200, n
        for other in shapes[n + 1:]:
            assert min(len(first[0] ^ turned) / len(first[0] | turned) for turned in other) >= 0.17, n
