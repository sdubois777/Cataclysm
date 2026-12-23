"""The three ideas for the Skeletal Mage's staff keep to the sizes agreed with the session that puts him into the game."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import death_servant_shapes as shapes  # noqa: E402
import death_staff_shapes as staffs  # noqa: E402


@pytest.mark.parametrize("name", staffs.IDEAS)
def test_a_staff_is_190_long_from_its_foot_to_its_top_and_the_zero_point_lies_in_the_grip(name):
    one, lights = staffs.made(name)
    low, high = one.open.min(0), one.open.max(0)
    assert abs(low[2] - staffs.FOOT) < 2 and abs(high[2] - staffs.TOP) < 3
    # THE HEAD is found from above, up to 45 cm wide and not mirrored.
    head = one.open[one.open[:, 2] > 30]
    assert 38 < max(np.ptp(head[:, 0]), np.ptp(head[:, 1])) < 51
    mirrored = head * (1, -1, 1)
    apart = np.linalg.norm(head[:, None] - mirrored[None], axis=2).min(1)
    assert apart.mean() > 1.0
    # WHERE THE HAND CLOSES the haft is thin, and lies round the zero point.
    held = one.open[np.abs(one.open[:, 2]) < 5]
    assert len(held) and np.linalg.norm(held[:, :2], axis=1).max() < 4.6
    # The two lights lie in the head, one at each side, and look where +X is.
    a, b = (np.asarray(k) for k in lights)
    assert min(a[2], b[2]) > 30 and 4 < np.linalg.norm(a - b) < 14


@pytest.mark.parametrize("name", staffs.IDEAS)
def test_a_staff_keeps_to_1500_triangles_and_wears_the_servants_pictures(name):
    one, _ = staffs.made(name)
    assert one.triangles() <= staffs.MOST_TRIANGLES
    assert np.isfinite(one.open).all() and 0 <= one.fold.min() and one.fold.max() <= 1
    for places in one.places:
        u, v = np.mean(places, axis=0)
        assert any(x <= u <= x + w and y <= v <= y + h for x, y, w, h in shapes.BOXES.values())
