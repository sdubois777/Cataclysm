"""The models of War's Axe and Fist and the shader words that move them: they compile, they are light, and what the player reads from them is there in numbers."""
import pathlib
import re
import subprocess
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import test_war_sign_moves as signs  # noqa: E402
import war_close_gear as gear  # noqa: E402
import war_close_moves as moves  # noqa: E402
import war_windings  # noqa: E402

LOOKS = pathlib.Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/AbilitySystem/CataclysmWarCloseLooks.cpp"


@pytest.fixture(scope="module")
def made():
    return {name: pile for name, (pile, _) in gear.gear().items()}


@pytest.mark.parametrize("name", moves.ALL)
def test_the_words_compile(name, tmp_path, monkeypatch):
    compilers = sorted(signs.KITS.glob("*/x64/dxc.exe"))
    if not compilers:
        pytest.skip(f"no dxc.exe under {signs.KITS}")
    monkeypatch.setattr(signs, "moves", moves)
    file = tmp_path / f"{name}.hlsl"
    file.write_text(signs.words(name), encoding="utf-8")
    ran = subprocess.run([str(compilers[-1]), "-T", "ps_6_0", "-E", "main", "-WX", "-Fo", str(tmp_path / "out"), str(file)], capture_output=True, text=True, check=False)
    assert ran.returncode == 0, ran.stderr[:3000]
    assert not re.search(r"[^\x00-\x7f]", moves.ALL[name][1]), "the shader compiler takes plain letters only"


def test_every_model_is_light_and_has_words(made):
    assert set(made) == set(gear.MOST) == {model for models, *_ in moves.ALL.values() for model in models}
    for name, pile in made.items():
        assert pile.triangles() <= gear.MOST[name] <= 7000, name


def test_every_corner_is_told_its_piece_and_hangs_on_it(made):
    for name, pile in made.items():
        corners, faces, _, _ = pile.done()
        assert [len(face) for face in faces] == [len(told) for told in pile.pieces], name
        numbers = {told[0, 0] for told in pile.pieces}
        assert numbers == set(range(len(numbers))), f"{name}: the pieces are counted from 0 without a gap"
        for number in numbers:
            mine = [(face, told) for face, told in zip(faces, pile.pieces, strict=True) if told[0, 0] == number]
            own = corners[sorted({j for face, _ in mine for j in face})]
            hangs = mine[0][1][0, 2:5] * 100
            assert all((told[:, 2:] == mine[0][1][0, 2:]).all() for _, told in mine), (name, number)
            assert (own.min(0) - 3 <= hangs).all() and (own.max(0) + 3 >= hangs).all(), (name, number, hangs)


def test_what_goes_round_the_chest_leaves_room_for_it(made):
    """Shoulders 38 cm apart: a chest 27 cm deep and 36 cm wide over its clothes, narrower at the waist."""
    for name in ("IronBands", "ChainChest"):
        corners = made[name].done()[0]
        chest = corners[(corners[:, 2] > 6) & (corners[:, 2] < 44)]
        inside = (chest[:, 0] / (gear.DEEP * 0.84)) ** 2 + (chest[:, 1] / (gear.HALF_WIDE * 0.84)) ** 2
        assert inside.min() > 0.9, name
        assert np.abs(chest[:, 1]).max() < 28 and np.abs(chest[:, 0]).max() < 26, name


def test_the_cords_round_two_legs_lie_outside_them(made):
    pile = made["BolasWound"]
    corners, faces, _, _ = pile.done()
    cords = corners[sorted({j for face, told in zip(faces, pile.pieces, strict=True) if told[0, 0] == 0 for j in face})]
    thick, apart = war_windings.legs(cords[:, 2])
    for side in (-1, 1):
        assert (np.hypot(cords[:, 0], cords[:, 1] - side * apart) - thick).min() > -0.3
    # AND THE LEGS THEY ARE MADE FOR reach no farther out than they do.
    assert np.abs(cords[:, 1]).max() < 24 and cords[:, 2].min() > 8


def test_the_game_keeps_each_as_long_as_its_words_need():
    code = LOOKS.read_text(encoding="utf-8-sig")
    for name, seconds in moves.CLOSING.items():
        found = set(re.findall(rf"LOOK_OF\(\"{name}\"\), ([\d.]+)f", code))
        assert {float(one) for one in found} == {seconds}, name


def test_the_game_shows_every_model_with_the_words_that_move_it():
    code = LOOKS.read_text(encoding="utf-8-sig")
    shown = {(model, material) for model, material in re.findall(r'MODEL_OF\("(\w+)"\), LOOK_OF\("(\w+)"\)', code)}
    assert shown == {(model, material) for material, (models, *_) in moves.ALL.items() for model in models}
