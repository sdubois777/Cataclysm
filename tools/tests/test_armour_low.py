"""The rest of the first set (`tools/models/player_armour_low.py`): skirt and sleeves, belt, leg plates, iron boots.

No body is read here: the places are a made-up leg, arm and hip of plain rounds, so what is checked is the nets themselves.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import player_armour  # noqa: E402
import player_armour_low as low  # noqa: E402
import player_body  # noqa: E402


def places(thigh: float = 8.5, hip: float = 18.0) -> dict:
    """The trial's places with a round leg, forearm and hips: `thigh` and `hip` are their radii, cm."""
    m = player_armour.with_mail(dict(player_armour.TRIAL_PLACES))
    m["bones"] = {"thigh_l": np.array((10.0, -2.5, 93.5)), "calf_l": np.array((12.3, -2.6, 50.3)), "foot_l": np.array((14.1, 1.0, 8.2))}
    m.update(thigh_reach=np.full((len(low.THIGH), low.TURNS), thigh + 1.0), thigh_skin=np.full((len(low.THIGH), low.TURNS), thigh),
             shin_reach=np.full((len(low.SHIN), low.TURNS), 6.0), shin_skin=np.full((len(low.SHIN), low.TURNS), 5.5),
             fore_reach=np.full((len(low.FORE), low.TURNS), 4.2),
             hip_z=np.linspace(m["waist"] - 6.0, m["crotch"] - low.SKIRT_ENDS - 2.0, low.HIP_ROWS), hip_y=np.zeros(low.HIP_ROWS),
             hip_reach=np.full((low.HIP_ROWS, low.HIP_TURNS), hip), foot_y=np.linspace(-14.0, 10.0, 10),
             foot_rows=np.tile(np.array((9.0, 19.0, 9.0)), (10, 1)))
    return m


def pieces(m) -> dict:
    return {piece["name"]: piece for piece in player_armour.whole(m).pieces}


def test_a_body_measured_for_them_wears_seven_slots_and_one_without_them_four():
    assert {piece["slot"] for piece in player_armour.whole(places()).pieces} == set(player_armour.SLOTS) | set(low.SLOTS)
    assert {piece["slot"] for piece in player_armour.whole(dict(player_armour.TRIAL_PLACES)).pieces} == set(player_armour.SLOTS)


def test_every_new_piece_has_the_same_points_on_a_thin_and_a_heavy_body():
    thin, heavy = pieces(places(7.0, 16.0)), pieces(places(11.0, 22.0))
    assert list(thin) == list(heavy)
    for name, piece in thin.items():
        assert len(piece["corners"]) == len(heavy[name]["corners"]) and piece["faces"] == heavy[name]["faces"], name
        assert np.isfinite(piece["corners"]).all(), name


def test_the_leg_plates_lie_on_the_leg_and_grow_with_it():
    for thigh in (7.0, 11.0):
        m = places(thigh)
        net = low.cuisse_net(low.limbs(m))
        a, b = m["bones"]["thigh_l"], m["bones"]["calf_l"]
        along = (b - a) / np.linalg.norm(b - a)
        off = net.reshape(-1, 3) - a
        far = np.linalg.norm(off - along * (off @ along)[:, None], axis=1)
        assert far.min() >= thigh + low.CUISSE[4] - 1e-6 and far.max() < thigh + low.CUISSE[4] + 0.8      # room for pressed cloth, never a barrel


def test_the_leg_plates_end_on_the_shin_line_and_the_boot_begins_above_the_wraps():
    m = places()
    lame, shin = low.knee_lame_net(m, low.limbs(m)), low.shin_net(m, low.limbs(m))
    assert abs(lame[:, -1, 2].mean() - (m["bones"]["calf_l"][2] - player_body.SHIN_UNDER)) < 0.6
    assert shin[:, 0, 2].min() > 42.5 and lame[:, -1, 2].max() < shin[:, 0, 2].min()        # the lame's edge lies over the boot's top


def test_the_skirt_is_open_at_both_sides_and_hangs_without_a_bell():
    m = places()
    skirt = pieces(m)["skirt"]
    net = low.skirt_net(m)
    whole = low.SKIRT_TURNS * (net.shape[1] - 1)
    assert len(skirt["faces"]) == whole - 2 * (net.shape[1] - 3)            # two openings from the hips to the hem
    far = np.hypot(net[:, :, 0], net[:, :, 1])
    assert far[:, -1].mean() - far[:, 0].mean() < 2.5                        # the hem stands less than 2.5 cm further out than the top
    assert np.ptp(far[:, -1]) > 2.0 > np.ptp(far[:, 0])                      # folds at the hem, none under the waist's lames
    assert abs(net[:, -1, 2].mean() - (m["crotch"] - low.SKIRT_ENDS)) < 1.0


def test_a_table_with_holes_is_filled_from_its_neighbours():
    table = np.full((4, 8), 5.0)
    table[1, 2:4], table[2, :] = np.nan, np.nan
    assert np.allclose(low.filled(table), 5.0)


def test_cloth_that_stands_outside_a_leg_plate_is_laid_under_it():
    m = places()
    made = player_armour.whole(m).pieces
    limb = low.limbs(m)["thigh"]
    outside = np.array([limb.at(0.6, 20.0, low.CUISSE[4] + 1.5), limb.at(0.6, 200.0, 3.0)])      # one before the plate, one behind the thigh
    laid, count = low.under_plates(m, outside, made)
    assert count == 1 and np.allclose(laid[1], outside[1])
    assert np.linalg.norm(laid[0] - limb.at(0.6, 20.0, 0.0)) < low.CUISSE[4] + 0.45 - low.PRESSED + 0.3


def test_a_skirt_that_stands_through_a_waist_lame_is_laid_under_it():
    m = places()
    net = low.skirt_net(m)
    # A LAME TIGHTER THAN THE SKIRT: a ring 0.5 cm inside the skirt's first row, from above it to just above its second row.
    turns = 2 * np.pi * np.arange(40) / 40
    far = float(np.hypot(net[:, 0, 0], net[:, 0, 1]).min()) - 0.5
    ring = np.stack([np.stack((far * np.sin(turns), -far * np.cos(turns), np.full(40, z)), 1) for z in (net[0, 1, 2] + 0.4, net[0, 0, 2] + 3.0)], 1)
    corners, faces = player_armour.grid(ring, True)
    lame = {"name": "fauld lame 3", "kind": "plate", "corners": corners, "faces": faces}
    laid, count, most = low.under_lames(m, net, [lame])
    assert count >= 2 * low.SKIRT_TURNS - 4 and 0.5 < most < 3.0             # the first row, and the second, which hangs just under the rim
    assert np.hypot(laid[:, :2, 0], laid[:, :2, 1]).max() <= far - 0.3 + 1e-6      # at least 0.3 under the lame
    assert np.array_equal(laid[:, 2:], net[:, 2:]) and np.array_equal(laid[..., 2], net[..., 2])      # the free rows hang as they hung, and no point changes its height
    assert low.under_lames(m, net, [])[1] == 0


def test_the_iron_shoe_s_closed_toe_and_heel_look_out_of_it():
    """The engine shades a face that looks inward black: there was a hole at the toe of every boot (2026-12-31)."""
    for side in ("left", "right"):
        shoe = pieces(places())[f"sabaton {side} foot"]
        caps = [face for face in shoe["faces"] if len(face) > 4]
        assert len(caps) == 2
        middle = shoe["corners"].mean(axis=0)
        for face in caps:
            points = shoe["corners"][list(face)]
            across = sum(np.cross(points[k] - points[0], points[k + 1] - points[0]) for k in range(1, len(points) - 1))
            assert across @ (points.mean(axis=0) - middle) > 0, (side, points.mean(axis=0))
