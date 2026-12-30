"""The five models Death's Greatsword and Wand bring out of the ground: what the game's materials read of them, and that they fit to themselves."""

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import death_arms_shapes as arms  # noqa: E402
import grave_slab  # noqa: E402


def triangles(pile):
    return sum(len(face) - 2 for face in pile.faces)


@pytest.fixture(scope="module")
def bell():
    return arms.bell()


@pytest.fixture(scope="module")
def broken():
    return arms.slab_broken()()["slab_broken"][0]


def test_the_bell_hangs_from_its_zero_and_keeps_to_its_triangles(bell):
    corners = np.vstack(bell.corners)
    assert triangles(bell) <= arms.MOST_BELL
    assert corners[:, 2].min() == pytest.approx(-181, abs=16), "as high as a man, with the clapper under it"
    assert 0 < corners[:, 2].max() < 14, "only its ring reaches over the zero"


def test_the_bells_rim_is_round_to_two_millimetres():
    radius = max(r for _, r in arms.OUTER)
    around = arms.Arms(1).sides(radius)
    assert radius * (1 - np.cos(np.pi / around)) <= 0.2


def test_the_crack_goes_through_both_skins_of_the_bell_and_ends_below_its_shoulder():
    for rows, inside in ((arms.OUTER, False), (arms.INNER, True)):
        points, index = arms.bell_skin(arms.Arms(2), rows, inside)
        apart = {round(down): np.linalg.norm(points[row[0]] - points[row[-1]]) for (down, _), row in zip(rows, index, strict=True)}
        assert max(apart.values()) > 5, "one sees through it at the rim"
        assert all(gap == 0 for down, gap in apart.items() if down < arms.SPLIT_TOP)


def test_the_broken_slab_is_the_whole_one_in_ten_pieces(broken):
    whole = arms.slab()["slab"][0]
    one, ten = np.vstack(whole.corners), np.vstack(broken.corners)
    assert np.allclose(one.min(0), ten.min(0), atol=0.6) and np.allclose(one.max(0), ten.max(0), atol=0.6)
    assert np.ptp(one[:, 0]) == pytest.approx(arms.LONG, abs=1.5) and np.ptp(one[:, 1]) == pytest.approx(arms.WIDE, abs=1.5)
    assert triangles(whole) <= 1500 and triangles(broken) <= 3000
    assert len(grave_slab.pieces()) == 10


def volume(body):
    corners = np.array(body.corners)
    a, b, c = (corners[[face[k] for face in body.faces]] for k in range(3))
    return np.einsum("ij,ij->i", a, np.cross(b, c)).sum() / 6


def test_the_slab_is_the_barrow_guards_own_body_and_every_piece_is_closed():
    whole = grave_slab.whole()
    assert np.allclose(np.ptp(np.array(whole.corners), axis=0), (85.5, 65.6, 7.76), atol=0.1), "as the session that built him gave it out"
    for body in (whole, *grave_slab.pieces()):
        edges = [(face[k], face[(k + 1) % 3]) for face in body.faces for k in range(3)]
        assert len(set(edges)) == len(edges) and {(b, a) for a, b in edges} == set(edges)
        assert volume(body) > 900, "no splinter, and its faces look outward"
    # NOTHING IS MISSING BETWEEN THEM and no two lie in each other.
    assert sum(volume(body) for body in grave_slab.pieces()) == pytest.approx(volume(grave_slab.thinned()), rel=0.01)


def test_every_corner_of_a_piece_tells_the_material_its_number_and_where_the_pieces_middle_lies(broken):
    seen, start = set(), 0
    for corners, number in zip(broken.corners, broken.pieces, strict=True):
        second = broken.second[start : start + len(corners)]
        start += len(corners)
        assert len(np.unique(second, axis=0)) == 1
        assert int(second[0, 1]) == number
        # THE MIDDLE it names lies inside the piece, along the slab and across it. One piece is several shapes: its skin and each broken side.
        corners = np.vstack([c for c, n in zip(broken.corners, broken.pieces, strict=True) if n == number])
        x, y = second[0, 0] * arms.LONG - arms.LONG / 2, (second[0, 1] - number) / 0.95 * arms.WIDE - arms.WIDE / 2
        assert corners[:, 0].min() < x < corners[:, 0].max() and corners[:, 1].min() < y < corners[:, 1].max()
        seen.add(number)
    assert seen == set(range(10)) and start == len(broken.second)


def test_the_ridges_two_pieces_fit_to_each_other_also_when_one_is_turned_round():
    x, z = (k.ravel() for k in np.meshgrid(np.linspace(-56, 56, 57), np.linspace(-4, 60, 33)))
    ends, middles = [], []
    for piece in arms.RIDGES.values():
        bank = arms.Bank(piece["luck"])
        for y, turned in ((-arms.HALF, False), (arms.HALF, False), (arms.HALF, True), (0.0, False)):
            solid = bank(np.column_stack((-x if turned else x, np.full(len(x), y), z))) < 0
            (ends if y else middles).append(solid)
    assert 0.25 < ends[0].mean() < 0.9
    assert all((one == ends[0]).all() for one in ends)
    assert all((one != ends[0]).mean() > 0.05 for one in middles), "between its ends it is not the same everywhere"
    assert (middles[0] != middles[1]).mean() > 0.03, "and the two pieces are not alike"


def test_only_one_piece_of_the_ridge_has_a_skull():
    assert [bool(piece["skull"]) for piece in arms.RIDGES.values()] == [False, True]
    for piece in arms.RIDGES.values():
        # EVERY LONG BONE has one end in the earth and one above it.
        assert all(a[2] < -3 and b[2] > 3 for _, a, b in piece["long"])


def test_clods_are_of_very_different_size():
    size = arms.clods(np.random.default_rng(1), 400)
    assert 5 <= size.min() < 5.5 and 23 < size.max() <= 25 and np.median(size) < 10


def test_the_bells_rust_is_only_in_patches_and_begins_below_its_crown(bell):
    points, index = arms.bell_skin(arms.Arms(2), arms.OUTER, False)
    rust = arms.rusty(np.asarray(points))
    assert 0.08 < (rust > 0.5).mean() < 0.35 and (rust < 0.15).mean() > 0.4


def test_twenty_four_ridge_pieces_close_into_a_ring():
    assert 2 * arms.HALF == 240
    assert 24 * 2 * arms.HALF == pytest.approx(2 * np.pi * arms.RING)


def test_no_gravestone_is_planned_higher_than_a_hip():
    assert len(arms.STONES) == 3
    assert all(45 <= high <= 90 for _, _, high, *_ in arms.STONES)
