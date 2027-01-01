"""The embroidered robes: the patterns and counts that do not need Blender (`tools/models/player_robes*.py`)."""

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import player_robes as robes  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_worn as worn  # noqa: E402


def test_a_border_is_a_pattern_on_a_ground_and_not_a_metal_strip():
    """The gold of a 4.2 cm border is thread with cloth between: neither nearly all nor hardly any of it, along its whole length."""
    s, u = np.meshgrid(np.arange(0, 60, 0.1), np.linspace(0, 4.2, 49), indexing="ij")
    high, told = worn.border(s, u, 4.2, 3)
    gold = told[..., 0]
    share = gold.reshape(6, 100, 49).mean((1, 2))
    assert (share > 0.25).all() and (share < 0.75).all(), share
    assert high.max() < 0.45 and gold.min() >= 0 and gold.max() <= 1


def test_the_star_has_seven_long_rays_of_eight_centimetres():
    a = np.linspace(0, 2 * np.pi, 7000, endpoint=False)
    reach = worn.star_reach(a, 7, 8.0, 1.9)
    tips = (reach > np.roll(reach, 1)) & (reach > np.roll(reach, -1))
    assert tips.sum() == 7
    assert reach.max() == pytest.approx(8.0, abs=0.01) and reach.min() == pytest.approx(1.9, abs=0.02)


def test_the_mantle_has_seven_rays_the_same_on_both_sides():
    assert len(worn.RAYS) == 7
    assert sorted(np.round(worn.RAYS, 6)) == sorted(np.round(-worn.RAYS, 6))


def test_the_same_height_of_the_sash_in_both_files():
    assert worn.SASH_AT == robes.SASH_AT
    assert laid.TAILS == robes.TAILS


def test_a_fold_only_grows_where_its_zone_is():
    turn = np.linspace(0, 2 * np.pi, 80, endpoint=False)
    ring = np.column_stack([16 * np.sin(turn), -11 * np.cos(turn)])
    zones = ((100.0, 110.0, 2, lambda front, back, side: 0.08 + 0 * side, 0.0),)
    more, out = robes.folds(zones, ring, 105.0, 1)
    none, flat = robes.folds(zones, ring, 130.0, 1)
    assert more.min() > 0.03 and more.max() < 0.12 and out.max() > 0.3
    assert not none.any() and not flat.any()


def test_a_finer_net_keeps_its_grids_and_its_rim():
    """Every quad in four: a grid of the coarse net is a grid of the fine one, corner on corner, and a flat square stays one."""
    import player_robes_folds as folds

    n = np.arange(20).reshape(4, 5)
    flat = np.array([(x, y, 0.0) for y in range(4) for x in range(5)])
    faces = laid.grid_faces(4, 5)
    fine, split, grids, grow = folds.finer(flat, faces, {"whole": n}, (), np.arange(20.0))
    assert len(split) == 4 * len(faces) and grids["whole"].shape == (7, 9)
    q = fine[grids["whole"]]
    assert np.allclose(q[1:-1:2, 1:-1:2, :2], np.stack(np.meshgrid(np.arange(4) + 0.5, np.arange(3) + 0.5), -1))
    assert q[..., 2].max() == q[..., 2].min() == 0 and q[..., 0].max() == 4 and grow.max() == 19
    corners = np.stack([grids["whole"][:-1, :-1], grids["whole"][:-1, 1:], grids["whole"][1:, 1:], grids["whole"][1:, :-1]], -1).reshape(-1, 4)
    assert {tuple(sorted(f)) for f in corners.tolist()} == {tuple(sorted(f)) for f in split.tolist()}


def test_the_threads_of_a_border_are_a_millimetre_apart_and_run_across_its_cords():
    """Which thread a place is on grows by one each `THREAD` along a cord, so the picture draws single threads and not a gold strip."""
    s = np.arange(0, 6, 0.01)[:, None]
    _, told = worn.border(s, np.full_like(s, 0.42), 4.2, 3)
    steps = np.diff(told[:, 0, 1])
    assert np.median(steps) * worn.THREAD == pytest.approx(0.01, rel=0.2)


def test_the_circlets_points_are_low():
    source = pathlib.Path(worn.__file__).read_text(encoding="utf-8")
    highs = [float(v) for v in source.split("highs = np.array([")[1].split("]")[0].split(",")]
    assert len(highs) == 7 and max(highs) <= 1.5 and min(highs) >= 1.2


def test_a_single_stray_point_of_the_fall_is_laid_back_and_a_fold_is_not():
    import player_robes_folds as folds

    x, y = np.meshgrid(np.arange(24.0), np.arange(20.0))
    flat = np.stack([x, y, 1.2 * np.sin(x / 2.0)], -1).reshape(-1, 3)
    snagged = flat.copy()
    snagged[10 * 24 + 11, 2] -= 2.2
    back, count = folds.unsnagged(snagged, laid.grid_faces(20, 24))
    assert count == 1 and np.abs(back - flat).max() < 0.25
    assert folds.unsnagged(flat, laid.grid_faces(20, 24))[1] == 0
