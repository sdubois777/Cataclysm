"""Nobody sees the floor through a head: neither through an eye socket nor through the open mouth."""

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import imp_shapes  # noqa: E402
import openings  # noqa: E402
import sentinel_shapes  # noqa: E402
from field import Cone  # noqa: E402

#: Square centimetres. A dot of the outline is 0.7 cm wide: one alone at an edge is no window. The Sentinel's head is three times as long, and one gap as
#: wide as a finger stays between its front teeth.
MOST, MOST_OF_THE_SENTINEL = 1.0, 2.5
#: FEW VIEWS HERE, to be quick. `creature_export.py` asks the finished triangles from 300 and stops if one is wider.
VIEWS = 40


@pytest.fixture(scope="module")
def pack():
    return [(imp_shapes.made(one).field, imp_shapes.Head(one.head)) for one in imp_shapes.pack(10, 5)]


@pytest.mark.parametrize("number", range(10))
def test_no_imps_head_lets_the_floor_show_through(pack, number):
    assert openings.head_windows(*pack[number], **imp_shapes.HEAD_LOOKED_AT, count=VIEWS).max() <= MOST


def test_the_sentinels_head_neither():
    assert openings.head_windows(sentinel_shapes.made().flesh, sentinel_shapes.Head(), **sentinel_shapes.HEAD_LOOKED_AT, count=VIEWS).max() <= MOST_OF_THE_SENTINEL


def test_a_hole_bored_from_a_socket_through_the_skull_is_found(pack):
    flesh, h = pack[5]
    before = flesh.d.copy()
    flesh.cut(Cone(h(5, 14, 3), h(1, -8, 1), 1.6, 1.6), 0.2)
    found = openings.head_windows(flesh, h, **imp_shapes.HEAD_LOOKED_AT, count=VIEWS)
    flesh.d = before
    assert found.max() > MOST


def test_the_views_lie_within_the_angle_they_are_asked_for():
    ways = openings.views((0, -1, 0), (0, 0, 1), 300, 60)
    assert len(ways) == 300 and np.allclose(np.linalg.norm(ways, axis=1), 1)
    assert (ways @ (0, -1, 0)).min() >= np.cos(np.radians(60)) - 1e-9
