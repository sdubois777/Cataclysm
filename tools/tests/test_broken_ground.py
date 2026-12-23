"""The ground that a hammer breaks (`tools/models/broken_ground.py`), at a quarter of its size so that the test stays short."""

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
pytest.importorskip("PIL")

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import broken_ground  # noqa: E402


@pytest.fixture(scope="module", params=["crater", "crack_1"])
def made(request):
    ground = broken_ground.Ground(**{**broken_ground.LOOKS[request.param], "size": 512, "rubble": 300})
    return request.param, ground, *broken_ground.pictures(ground)


def test_the_same_name_gives_the_same_ground():
    look = {**broken_ground.LOOKS["crack_2"], "size": 256, "rubble": 60}
    assert np.array_equal(broken_ground.Ground(**look).down, broken_ground.Ground(**look).down)


def test_what_is_broken_stays_inside_what_is_hit(made):
    """What is drawn is what is hit: only hair cracks go further, and those at most a tenth of the radius."""
    _, ground, _, a, _ = made
    assert ground.down[ground.out > 1.02 * ground.radius].max() < 4
    assert a[..., 3][ground.out > 1.11 * ground.radius].max() == 0


def test_nothing_reaches_the_border_of_a_picture(made):
    _, _, deep, a, _ = made
    for picture in (deep, a[..., 1], a[..., 3]):
        assert max(picture[0].max(), picture[-1].max(), picture[:, 0].max(), picture[:, -1].max()) == 0


def test_the_pieces_are_of_very_different_size_and_small_where_the_hammer_hit():
    ground = broken_ground.Ground(**{**broken_ground.LOOKS["crater"], "size": 512, "rubble": 0})
    x, y = ground.x.ravel(), ground.y.ravel()
    sizes, far = [], []
    for where, sinks in ground.pieces:
        if sinks == 2 and len(where) > 12:
            sizes.append(np.sqrt(len(where)) * ground.step)
            far.append(np.hypot(x[where].mean(), y[where].mean()) / ground.radius)
    sizes, far = np.array(sizes), np.array(far)
    assert np.percentile(sizes, 95) > 4 * np.percentile(sizes, 10)
    assert np.median(sizes[far < 0.2]) * 2 < np.median(sizes[far > 0.5])


def test_every_slab_has_one_number_and_those_further_out_a_larger_one():
    ground = broken_ground.Ground(**{**broken_ground.LOOKS["crater"], "size": 512, "rubble": 0})
    order = ground.order.ravel()
    for where, _ in ground.pieces:
        assert not len(where) or np.ptp(order[where]) == 0
    near, wide = ground.out < 0.2 * ground.radius, (ground.out > 0.7 * ground.radius) & (ground.out < ground.radius)
    assert ground.order[near].mean() < 0.3 < 0.6 < ground.order[wide].mean()


def test_it_is_hot_only_in_a_small_part_and_not_near_its_edge(made):
    _, ground, _, a, _ = made
    hit = ground.out < ground.radius
    assert 0.002 < (a[..., 1][hit] > 0.25).mean() < 0.12
    assert a[..., 1][ground.out > 0.8 * ground.radius].max() == 0


def test_a_good_part_of_the_craters_rim_has_no_wall():
    """Round the rim, how far the ground falls within 25 cm: the floor bends down in one place and breaks off in another."""
    ground = broken_ground.Ground(**{**broken_ground.LOOKS["crater"], "size": 1024, "rubble": 0})
    turn, fall = np.arctan2(ground.y, ground.x), []
    edge = ground.edge.reshape(ground.x.shape)
    for start in np.arange(-np.pi, np.pi, np.pi / 36):
        part = (turn > start) & (turn < start + np.pi / 36) & (edge < 1e5)
        ring = part & (ground.out < edge - 12) & (ground.out > edge - 25)
        fall.append(np.median(ground.down[ring]))
    low = np.mean(np.array(fall) < 9)
    assert 0.25 < low < 0.8, f"{low:.0%} of the rim has no wall"


def test_the_edge_of_the_pit_does_not_jump_on_the_left_where_the_angle_does():
    """The coordinator, 2026-12-23, on the first pictures: edges there were "long, straight and exactly level with the picture"."""
    for name in ("crater", "bowl"):
        ground = broken_ground.Ground(**{**broken_ground.LOOKS[name], "size": 512, "rubble": 0})
        edge, half = ground.edge.reshape(ground.x.shape), 256
        left = np.nonzero((ground.out[half] > 0.5 * ground.radius) & (ground.x[half] < 0) & (ground.out[half] < 1.1 * ground.radius))[0]
        assert np.abs(edge[half - 1, left] - edge[half, left]).max() < 0.04 * ground.radius, name


@pytest.mark.parametrize("name", ["crack_1", "crack_2", "crack_3"])
def test_no_bit_of_a_crack_lies_alone_in_the_floor(name):
    ground = broken_ground.Ground(**{**broken_ground.LOOKS[name], "size": 512, "rubble": 0})
    before = ground.down.copy()
    ground.only_what_hangs_together()
    assert ground.taken_out == 0 and np.array_equal(before, ground.down)
