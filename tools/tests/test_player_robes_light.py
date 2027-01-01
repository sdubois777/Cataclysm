"""The robes' light meshes and what the export of gear is told of them: arithmetic only, nothing of the bodies' files is read."""

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import gear_look_robes as robes  # noqa: E402
import gear_look_robesbare as bare  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_robes_bake as baked  # noqa: E402
import player_robes_items as items  # noqa: E402
import player_robes_laid as laid  # noqa: E402
import player_robes_light as light  # noqa: E402
import player_robes_worn as worn  # noqa: E402
import player_skin_places as places  # noqa: E402


def test_above_the_sash_nothing_goes_with_the_legs():
    """What a player sees first in a run: a breast that is pulled out by the knee. Its weights go to the pelvis and none is lost."""
    high = np.array([worn.SASH_AT["Man"] + d for d in (30.0, 1.0, -1.5, -4.0, -30.0)])
    given = np.tile((0.4, 0.1, 0.5), (5, 1))                     # spine, pelvis, thigh
    out = worn.still_above(given, high, worn.SASH_AT["Man"], [2], 1)
    assert out[:2, 2] == pytest.approx(0) and out[:2, 1] == pytest.approx(0.6)
    assert 0 < out[2, 2] < 0.5
    assert out[3:] == pytest.approx(given[3:]) and out.sum(1) == pytest.approx(1)


def tube(rows=9, columns=16):
    a, z = np.linspace(0, 2 * np.pi, columns, endpoint=False), np.linspace(0, 40, rows)
    return np.array([(5 * np.cos(t), 5 * np.sin(t), h) for h in z for t in a]), laid.grid_faces(rows, columns, closed=True)


def test_a_back_tail_lifts_with_a_bent_knee_and_has_no_kink():
    knee, down = 50.0, np.arange(0.0, 60.0, 0.5)
    share = worn.shins_share(knee + 40 - down, knee)
    assert (share[down <= 15] == 0).all(), "the shin moves the tail higher than 25 cm above the knee"
    assert share[down == 40][0] > 0.35, "at the knee the tail stays on the thigh: the shin comes out through it"
    assert np.diff(share).min() >= 0 and np.diff(share).max() < 0.02, "the tail kinks where the shin's share begins"


def test_a_light_net_lies_on_the_grid_it_is_taken_from_and_closes_where_that_closes():
    points, faces = tube()
    assert light.shape_of(points, np.asarray(faces)) == (9, 16, True)
    q, grid = light.sampled(points, np.asarray(faces), light.spread(5), light.once_round(8))
    assert grid.shape == (5, 9) and (grid[:, 0] == grid[:, -1]).all() and len(q) == 40
    assert np.linalg.norm(q[:, :2], axis=1) == pytest.approx(5) and np.unique(q[:, 2].round(6)).tolist() == [0, 10, 20, 30, 40]


def test_every_triangle_keeps_its_place_and_none_is_flat():
    points, faces = tube()
    q, grid = light.sampled(points, np.asarray(faces), light.spread(5), light.once_round(8))
    net = light.Net("tube", "Hands", light.SOFT, q, [light.Chart("tube", grid)], ("tube",))
    corners, which, where = light.corners_of(net)
    assert len(corners) == 2 * 4 * 8 and set(which) == {0}
    assert (grid[where[..., 0], where[..., 1]] == corners).all()                      # row and column of each corner are its own point's
    wide, tall = light.sizes(net)["tube"]
    assert tall == pytest.approx(40) and wide == pytest.approx(8 * 10 * np.sin(np.pi / 8))


def test_the_looks_name_seven_slots_their_bases_and_places_of_the_skin_that_exist():
    assert tuple(robes.ITEMS) == export.SLOTS and set(robes.HIDES) == set(export.SLOTS)
    named = [place for look in (robes, bare) for told in (look.HIDES, look.COVERED) for some in told.values() for place in some]
    assert set(named) <= set(places.PLACES) and len(named) == len(set(named))
    assert set(robes.COVERED) == set(robes.COVERS)
    cells = items.cells()
    assert cells["Chest_Vestment"] == (2, 3) and cells["Belt_Sash"] == (2, 1) and all(base in cells for base in robes.ITEMS.values())
    assert bare.ITEMS["Hands"] == robes.ITEMS["Hands"] and bare.TAKEN["Hands"] != robes.TAKEN["Hands"]


def test_a_ray_that_met_nothing_is_counted_and_filled(tmp_path):
    """Cycles writes a flat normal and a full alpha there: 4 % of the handwraps were black holes and the count said 0.02 %."""
    side = 32
    seen = {what: np.full((side, side, 4), 0.5, np.float32) for what in baked.PASSES}
    seen["normal"][..., 2] = 1.0
    for what in ("colour", "orm", "wear", "gilt"):
        seen[what][8:12, 8:12, :3] = 0
    own = baked.covered(np.array([[(0, 0), (1, 0), (1, 1)], [(0, 0), (1, 1), (0, 1)]], float), side)
    assert own.all()
    assert baked.saved(tmp_path, "bake", seen, own) == pytest.approx(16 / side ** 2)
    assert baked.filled(seen["colour"], np.ones((side, side), bool)).min() == pytest.approx(0.5), "the hole stayed black"
