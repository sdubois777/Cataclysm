"""The mail's rings: what a distance leaves of them is what the engine would leave, and real mail's rules hold."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import mail_rings as mr  # noqa: E402


def test_a_shorter_normal_makes_the_metal_rougher_as_the_engine_reckons_it():
    # CompositeNormalLengthToRoughness, by the way of specular powers its shorter sum stands for
    for rough, length in ((0.3, 0.95), (0.45, 0.79), (0.7, 0.9)):
        power = 2 / rough ** 4 - 2
        lost = 1 / length - 1
        power = power / (1 + lost * power)
        assert mr.roughened(rough, length) == pytest.approx((2 / (power + 2)) ** 0.25, abs=1e-6)
    assert mr.roughened(0.45, 1.0) == pytest.approx(0.45)


def test_levels_keep_what_was_lost_instead_of_making_the_normal_long_again():
    ways = np.zeros((4, 4, 7))
    ways[::2, :, 0], ways[1::2, :, 0], ways[..., 2] = 0.6, -0.6, 0.8        # rows leaning to and fro
    last = mr.levels(ways)[-1][0, 0]
    assert np.linalg.norm(last[:3]) == pytest.approx(0.8)


def test_from_the_games_camera_a_ring_is_smaller_than_a_dot_and_its_relief_is_gone():
    dot = 1.08                          # cm: a person 135 dots high
    assert mr.level_for(dot) > 7.5      # the tile is under six dots wide there, a ring under one
    assert mr.level_for(0.004) == 0.0


def test_every_ring_reaches_through_the_rows_above_and_below_it_and_the_tile_closes():
    hole = mr.OUT / 2 - mr.WIDE
    wire = mr.OUT / 2 - mr.WIDE / 2
    assert 2 * hole > 2 * mr.THICK                                         # four others pass through one
    assert abs(mr.DOWN - wire) + mr.WIDE / 2 < hole                        # the next row's wire lies inside this ring's hole
    assert mr.ROWS % 2 == 0 and mr.ACROSS * mr.COLUMNS == pytest.approx(mr.SIDE)
