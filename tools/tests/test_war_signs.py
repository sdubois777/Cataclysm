"""The models of War's signs and gear are light, large enough to be seen from the game's camera, and carry what their material needs to move them."""

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import war_gear  # noqa: E402
import war_signs  # noqa: E402


@pytest.fixture(scope="module")
def made():
    return {name: pile for name, (pile, _) in (war_signs.signs() | war_gear.gear()).items()}


def test_every_sign_is_light(made):
    most = war_signs.MOST | war_gear.MOST
    assert set(made) == set(most)
    for name, pile in made.items():
        assert pile.triangles() <= most[name] < 8000, name


def test_every_corner_of_every_face_is_told_its_piece(made):
    for name, pile in made.items():
        _, faces, _, _ = pile.done()
        assert [len(face) for face in faces] == [len(told) for told in pile.pieces], name
        numbers = {told[0, 0] for told in pile.pieces}
        assert numbers == set(range(len(numbers))), f"{name}: the pieces are counted from 0 without a gap"
        for told in pile.pieces:
            assert (told[:, 0] == told[0, 0]).all() and (told[:, 2:] == told[0, 2:]).all(), f"{name}: one face, one piece"


def test_a_piece_hangs_where_it_is(made):
    """The place where it hangs lies within the piece or at most 3 cm outside it, or it would turn about a point in the air."""
    for name, pile in made.items():
        corners, faces, _, _ = pile.done()
        for number in {told[0, 0] for told in pile.pieces}:
            mine = [(face, told) for face, told in zip(faces, pile.pieces, strict=True) if told[0, 0] == number]
            own = corners[sorted({j for face, _ in mine for j in face})]
            for hangs in {tuple(told[0, 2:5] * 100) for _, told in mine}:
                assert (own.min(0) - 3 <= hangs).all() and (own.max(0) + 3 >= hangs).all(), (name, number, hangs)


@pytest.mark.parametrize("kind", ["Iron", "Hide", "Shell"])
def test_there_are_eight_plates_large_enough_to_be_seen(made, kind):
    pile = made["Plates" + kind]
    corners, faces, _, _ = pile.done()
    for piece in range(8):
        own = corners[sorted({j for face, told in zip(faces, pile.pieces, strict=True) if told[0, 0] == piece for j in face})]
        assert 12 <= np.ptp(own, 0).max() <= 30


def test_the_first_five_clods_reach_the_ankle_and_the_rest_the_knee(made):
    pile = made["EarthShin"]
    corners, faces, _, _ = pile.done()

    def top(first, last):
        return max(corners[j, 2] for face, told in zip(faces, pile.pieces, strict=True) if first <= told[0, 0] <= last for j in face)

    assert 10 <= top(0, 4) <= 24
    assert 35 <= top(5, 11) <= 58
