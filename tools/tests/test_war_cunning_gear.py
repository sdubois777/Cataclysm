"""The models of War's Dagger and Whip and the shader words that move them: they compile, they are light, and what the player reads from them is there in numbers."""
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
import war_cunning_gear as gear  # noqa: E402
import war_cunning_moves as moves  # noqa: E402

LOOKS = pathlib.Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/AbilitySystem/CataclysmWarCunningLooks.cpp"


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
        assert pile.triangles() <= gear.MOST[name] <= 5000, name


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


def test_what_winds_round_the_legs_leaves_room_for_them(made):
    pile = made["WoundLash"]
    corners = pile.done()[0]
    # AT ITS TIGHTEST too: five seconds, a turn tighter each.
    each = float(re.search(r"Tight = 1 - ([\d.]+) \* Steps", moves.WOUND)[1])
    drawn = corners * (1 - 5 * each, 1 - 5 * each, 1)
    thick, apart = gear.legs(corners[:, 2])
    for side in (-1, 1):
        inside = thick - np.hypot(drawn[:, 0], drawn[:, 1] - side * apart)
        assert inside.max() < 0.3, f"it runs {inside.max():.1f} cm deep through a leg"
    # AND IT IS NO CAGE: on the outer sides half of it lies within 5 cm of the leg.
    worn = corners[np.abs(corners[:, 1]) > 10.5]
    thick, apart = gear.legs(worn[:, 2])
    assert np.median(np.hypot(worn[:, 0], np.abs(worn[:, 1]) - apart) - thick) < 5
    assert corners[:, 2].min() > 0 and corners[:, 2].max() < 120, "it is not round hips and legs"


def test_the_bladed_lash_is_as_long_as_the_storm_reaches(made):
    corners = made["BladedLash"].done()[0]
    assert 680 < np.hypot(corners[:, 0], corners[:, 1]).max() < 740


def test_the_smoke_lies_no_higher_than_a_knee(made):
    corners = made["LyingSmoke"].done()[0]
    assert corners[:, 2].max() < 50 and np.isclose(np.hypot(corners[:, 0], corners[:, 1]).max(), 100, atol=1)
    # WHAT IT HIDES: three sheets of at most 0.36 each, and the thickest of them only at the rim of a hole.
    assert "0.36" in moves.SMOKE_SKIN and moves.SEEN_THROUGH == ("Smoke",)


def test_the_game_keeps_each_as_long_as_its_words_need():
    code = LOOKS.read_text(encoding="utf-8-sig")
    for name, seconds in moves.CLOSING.items():
        found = set(re.findall(rf"LOOK_OF\(\"{name}\"\), ([\d.]+)f", code))
        assert {float(one) for one in found} == {seconds}, name


def test_the_game_shows_every_model_with_the_words_that_move_it():
    code = LOOKS.read_text(encoding="utf-8-sig")
    shown = {(model, material) for model, material in re.findall(r'MODEL_OF\("(\w+)"\), LOOK_OF\("(\w+)"\)', code)}
    assert shown == {(model, material) for material, (models, *_) in moves.ALL.items() for model in models}


def test_a_pot_bursts_as_it_arrives_at_the_enemy():
    """The model hops from its hole to the enemy it strikes round, and what bursts waits as long."""
    bodies = (LOOKS.parent / "CataclysmMinionBodiesWar.cpp").read_text(encoding="utf-8")
    told = (pathlib.Path(__file__).resolve().parents[1] / "generate_war_cunning.py").read_text(encoding="utf-8")
    game, effect = re.search(r"HopsInSeconds = ([0-9.]+)f", bodies), re.search(r"^HOPS = ([0-9.]+)", told, re.M)
    assert float(game[1]) == float(effect[1]) <= 0.12
    assert bodies.count(".bSetOffToTheEnemy = true") == 3, "the mine's pot, and the knife pot with its knives"
