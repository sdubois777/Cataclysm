"""The things that dungeon modifiers put into the world: what can be checked of them without Blender.

The supply wagon is made of numbers alone, so its triangles and sizes are checked here. The stone of the three Demonic altars is thinned by Blender;
of those this file checks what goes in: the stone before thinning, its cracks, and the pictures' strips.
"""

import pathlib
import re
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import altar_heads  # noqa: E402
import altar_shapes  # noqa: E402
import dark_seal  # noqa: E402
import demon_parts  # noqa: E402
import demon_surfaces  # noqa: E402
import flat_shapes  # noqa: E402
import gate_shapes  # noqa: E402
import psyker_shapes  # noqa: E402
import relic_shapes  # noqa: E402
import stair_threads  # noqa: E402
import wagon_parts  # noqa: E402
import wagon_shapes  # noqa: E402
import wagon_surfaces  # noqa: E402
import war_things_surfaces  # noqa: E402
from field import sides_for  # noqa: E402


@pytest.fixture(scope="module")
def wagon():
    return {name: make() for name, (make, _) in wagon_shapes.STATES.items()}


#: A coarse grid is enough to measure a stone, and thirteen times quicker than the one it is made with.
COARSE = 4.5


def corners_of(parts, without=()):
    return np.vstack([np.vstack(pile.corners) + at for name, (pile, at, _) in parts.items() if name not in without])


def test_no_state_of_the_wagon_has_more_triangles_than_the_order_allows(wagon):
    for name, parts in wagon.items():
        assert sum(pile.triangles() for pile, *_ in parts.values()) <= wagon_shapes.MOST, name


def test_a_broken_board_ends_in_uneven_splinters_and_a_sawn_one_does_not():
    ends = []
    for place in range(6):
        pile = wagon_parts.Stack(5)
        pile.board((0, 20.0 * place, 0), (100, 20.0 * place, 0), 18, 3, torn=(0, 12))
        # THE BOARD ITSELF is added last, after its splinters.
        reach = [c[:, 0].max() - 100 for c in pile.corners[:-1]]
        ends.append(np.array(reach))
        assert np.vstack(pile.corners)[:, 0].min() > -3, "the other end is sawn"
        # A LONG ONE stands out, at most twice as far as asked; the others lie well apart from it and from each other.
        assert 1.2 * 12 - 1 < max(reach) <= 2 * 12 + 1
        assert np.ptp(reach) > 6
    # NO TWO BOARDS break alike.
    assert len({tuple(np.round(np.sort(one), 1)) for one in ends}) == 6


def test_the_wagon_has_the_size_of_the_page_of_looks(wagon):
    # 3.5 m long without the ropes that the soldiers hold, 1.8 m wide, 2.2 m high.
    size = np.ptp(corners_of(wagon["whole"], ("rope_right", "rope_left")), axis=0)
    assert size == pytest.approx((350, 180, 215), abs=12)


def test_the_wagon_stands_on_the_floor_in_every_state(wagon):
    for name, parts in wagon.items():
        low = corners_of(parts)[:, 2].min()
        # The damaged one rolls on what is left of a wheel, so its rim goes a little into the floor; of the wreck a few splinters do.
        assert {"whole": -3, "damaged": -20, "broken": -8}[name] < low <= 0.5, (name, low)


def test_the_damaged_wagon_stands_on_three_wheels_and_its_fourth_hangs_in_the_air(wagon):
    low = {}
    for name, (pile, at, tilt) in wagon["damaged"].items():
        if name.startswith("wheel"):
            corners = np.vstack(pile.corners)
            for axis, degrees in zip(np.eye(3), tilt, strict=True):
                corners = wagon_shapes.turn(corners, axis, degrees)
            low[name] = (corners + at)[:, 2].min()
    for name in ("wheel_back_right_broken", "wheel_back_left", "wheel_front_right"):
        assert -3 < low[name] < 2, (name, low)
    assert low["wheel_front_left"] > 8, low


@pytest.mark.parametrize("state, body", [("whole", "body"), ("damaged", "body_damaged")])
def test_the_ropes_are_tied_to_the_drawbar(wagon, state, body):
    body = np.vstack(wagon[state][body][0].corners)
    for side in ("right", "left"):
        rope, at, _ = wagon[state][f"rope_{side}"]
        assert np.linalg.norm(body - at, axis=1).min() < 4, side
        # AND THICK ENOUGH TO BE SEEN from the game's camera: at least 3 cm all along.
        corners = np.vstack(rope.corners)
        assert corners[:, 0].max() == pytest.approx(wagon_shapes.ROPE_LONG, abs=1.5)
        assert min(np.ptp(corners[abs(corners[:, 0] - x) < 6][:, 2]) for x in range(20, 110, 10)) > 3, side


def test_each_wheel_is_a_part_of_its_own_and_turns_about_its_middle(wagon):
    for state in ("whole", "damaged"):
        wheels = {name: part for name, part in wagon[state].items() if name.startswith("wheel_")}
        assert len(wheels) == 4
        for name, (pile, at, _) in wheels.items():
            corners = np.vstack(pile.corners)
            far = np.hypot(corners[:, 0], corners[:, 2]).max()
            radius = wagon_shapes.AXLES[name.split("_")[1]][1]
            assert radius - 1 < far < radius + (14 if "broken" in name else 1), name
            if state == "whole":
                assert at[2] == pytest.approx(radius), name
    assert "wheel_back_right_broken" in wagon["damaged"]


def test_a_part_with_the_same_name_is_the_same_model_in_every_state(wagon):
    seen = {}
    for parts in wagon.values():
        for name, (pile, *_) in parts.items():
            corners = np.vstack(pile.corners)
            if name in seen:
                assert np.array_equal(seen[name], corners), name
            seen[name] = corners
    assert len(seen) > 8


def test_the_wagon_comes_out_the_same_every_time(wagon):
    again = wagon_shapes.STATES["damaged"][0]()
    for name, (pile, *_) in wagon["damaged"].items():
        assert np.array_equal(np.vstack(pile.corners), np.vstack(again[name][0].corners)), name


def test_every_corner_of_the_wagon_has_its_place_and_its_colour(wagon):
    for parts in wagon.values():
        for name, (pile, *_) in parts.items():
            _, faces, places, colours = pile.done()
            assert len(faces) == len(places) == len(colours), name
            for face, spot, colour in zip(faces, places, colours, strict=True):
                assert len(face) == len(spot) == len(colour), name
                assert spot[:, 1].min() >= 0 and spot[:, 1].max() <= 1, name
                # War has nothing that glows: alpha stays 1.
                assert colour.min() >= 0 and colour.max() <= 1 and (colour[:, 3] == 1).all(), name


@pytest.mark.parametrize("module", [demon_surfaces, wagon_surfaces, war_things_surfaces])
def test_the_strips_of_a_set_of_pictures_fill_it_without_a_gap(module):
    ends = sorted(module.STRIPS.values())
    assert ends[0][0] == 0 and ends[-1][1] == 1
    assert all(a[1] == b[0] for a, b in zip(ends[:-1], ends[1:], strict=True))
    assert set(module.STRIPS) == set(module.SURFACES)


@pytest.mark.parametrize("make, size", [(altar_shapes.altar_stone, (240, 240, 95)), (altar_shapes.pact_stone, (150, 170, 170)), (altar_shapes.blood_stone, (120, 260, 110))])
def test_an_altars_stone_is_one_piece_of_the_size_of_the_page_of_looks(make, size):
    rock = make(step=COARSE)
    inside = rock.field.d < 0
    # NOTHING REACHES THE BOX'S SIDES, or the stone would be cut off there. Below the floor it may.
    for side in (inside[0], inside[-1], inside[:, 0], inside[:, -1], inside[..., -1]):
        assert not side.any()
    spots = rock.points[inside & (rock.points[..., 2] > 0)]
    assert np.ptp(spots, axis=0) == pytest.approx(size, rel=0.13)


def test_the_two_cracks_part_the_rifts_altar_in_four_large_pieces():
    rock, (one, two) = altar_shapes.altar_stone(step=COARSE), altar_shapes.altar_cracks()
    whole = (rock.field.d < 0).sum()
    share = [(rock.piece((one, a), (two, b)).field.d < 0).sum() / whole for a in (1, -1) for b in (1, -1)]
    assert min(share) > 0.12
    assert 0.9 < sum(share) <= 1


def test_heat_is_written_into_alpha_and_iron_stays_cold():
    p = demon_parts.Dark(1)
    p.chain([(0, 0, 0), (60, 0, 0)])
    iron = len(p.faces)
    p.embers((0, 0, 0), 30)
    alpha = [colour[:, 3] for colour in p.colours]
    assert all((a == 1).all() for a in alpha[:iron])
    assert min(a.min() for a in alpha[iron:]) < 0.1


def test_the_blood_rises_from_the_basins_bottom_to_its_brim():
    assert altar_shapes.DRY < altar_shapes.HALF_FULL < altar_shapes.FULL <= altar_shapes.BASIN[2]
    assert altar_shapes.FULL - altar_shapes.HALF_FULL >= 7, "a hand higher: that, not a brighter red, says that it is full"
    rock = altar_shapes.blood_stone(step=COARSE)
    # THE SURFACE'S EDGE lies inside the stone at every height, so that no gap shows as it rises.
    a = np.linspace(0, 2 * np.pi, 40, endpoint=False)
    for high in np.linspace(altar_shapes.HALF_FULL - 8, altar_shapes.FULL, 6):
        rim = np.column_stack((50 * np.cos(a), 50 * np.sin(a), np.full(40, high)))
        assert (rock.field.at(rim) < 1.5).mean() > 0.85, high


def test_the_full_altars_blood_is_as_dark_as_the_half_full_ones_and_only_wetter():
    rock, half, full = altar_shapes.blood_stone(step=COARSE), demon_parts.Dark(1), demon_parts.Dark(1)
    altar_shapes.surface_of_blood(half)
    altar_shapes.surface_of_blood(full, rock=rock, wet=1.0)
    half_red, full_red = np.vstack(half.colours), np.vstack(full.colours)
    assert np.allclose(half_red[:, [0, 2, 3]], full_red[:, [0, 2, 3]]) and full_red[:, 2].max() < 0.7
    assert (half_red[:, 1] == 0).all() and (full_red[:, 1] == 1).all()
    # WHERE THE RIM is lower than the blood, its edge reaches the stone: nobody sees under it.
    flat, bent = half.corners[0], full.corners[0]
    edge = np.hypot(flat[:, 0], flat[:, 1]) > altar_shapes.ROUND + 2.9
    assert np.allclose(flat[~edge], bent[~edge]) and (bent[edge, 2] < -1).any()
    assert (rock.field.at(bent[edge] + (*altar_shapes.BASIN[:2], altar_shapes.FULL)) < 0.6).all()


# the things of the Psyker's room and of the dungeon modifiers -----------------------------------------------------------------


@pytest.mark.parametrize("cracked", [False, True])
def test_the_soul_anchors_iron_and_soul_leave_room_for_the_stone_at_its_foot(cracked):
    pile = demon_parts.Dark(1)
    psyker_shapes.anchor_iron(pile, cracked)
    psyker_shapes.soul(pile)
    # THE STAKE ITSELF AND THE STONE at its foot come from Blender: at most 2,500 more.
    assert pile.triangles() + 2500 <= psyker_shapes.MOST_ANCHOR
    assert 280 <= psyker_shapes.WAY[-1][2] <= 320, "the page says three metres high"


def test_the_soul_anchors_stake_is_bent_twice_and_stands_upright_nowhere():
    ways = np.diff(psyker_shapes.WAY, axis=0)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    # HOW FAR EACH PIECE of it leans, and which way: over, back and over again.
    assert (np.degrees(np.arccos(ways[:, 2])) > 9).all()
    turns = np.degrees(np.arccos((ways[:-1] * ways[1:]).sum(1)))
    assert (turns[:2] > 35).all()


def test_each_chain_of_the_soul_anchor_runs_as_real_links_from_the_collar_to_its_peg():
    pile = demon_parts.Dark(1)
    psyker_shapes.chained(pile, [(20, 0, 226), (148, 0, 15)], 11)
    links = pile.corners
    assert len(links) > 20
    long = [np.linalg.norm(c[:, None] - c[None], axis=-1).max() for c in links]
    assert min(long) > 16 and max(long) < 18.5
    middles = np.array([c.mean(0) for c in links])
    # EACH HANGS IN THE NEXT: their middles are nearer than a link is long. The chain sags below the straight line.
    assert np.linalg.norm(np.diff(middles, axis=0), axis=1).max() < min(long) - 2 * psyker_shapes.IRON
    straight = 226 + (middles[:, 0] - 20) * (15 - 226) / 128
    assert 4 < (straight - middles[:, 2]).max() < 25


def test_the_beacon_is_within_its_limits_and_as_high_as_the_page_says():
    parts = gate_shapes.beacon()
    assert sum(pile.triangles() for pile, *_ in parts.values()) <= gate_shapes.MOST
    low, high = parts["basket"][0].size()
    assert 265 <= high[2] <= 295 and -8 <= low[2] <= 0


def test_the_beacons_coals_stand_higher_than_its_rim_so_that_the_games_camera_sees_them():
    parts = gate_shapes.beacon()
    coal, at, _ = parts["coal"]
    assert at[2] + coal.size()[1][2] > gate_shapes.BED[2] + 32 + 5


def heat_of(pile, faces):
    return np.array([(1 - pile.colours[k][:, 3]).max() for k in faces])


def test_the_tear_of_the_abyssal_rift_is_as_large_as_it_is_seen_and_not_evenly_hot():
    pile = gate_shapes.tear()
    low, high = pile.size()
    assert 400 <= high[2] <= 460
    first, last = (demon_parts.STRIPS["worn"][k] for k in (0, 1))
    depth = [k for k, spot in enumerate(pile.places) if first < np.mean(spot[:, 1]) < last]
    heat = heat_of(pile, depth)
    assert heat.max() > 0.7 and np.mean(heat < 0.45) > 0.25, "white-hot here, dark there"


def test_the_blood_of_the_gates_is_hidden_first_and_runs_from_the_signs_outer_ends_to_the_bolts():
    for sign in (1, -1):
        # THE SHEETS come first, one for each stroke, then what ran over the edge.
        pieces = gate_shapes.blood_in_the_sign(sign).corners
        corners, runs = np.vstack(pieces[: len(gate_shapes.SIGN)]), pieces[len(gate_shapes.SIGN) :]
        assert len(runs) == len(gate_shapes.RUNS[sign])
        for run in runs:
            assert run[:, 2].max() + gate_shapes.HALF_WAY < gate_shapes.TOP - 1, "it lies under the plates until the sign is full"
            assert 0.1 < run[:, 2].max() + gate_shapes.BRIMFUL - gate_shapes.TOP < 0.6
            assert (run[run[:, 2] + gate_shapes.EMPTY < gate_shapes.BOTTOM]).shape[0] == 5, "only its inner end reaches down into the cut"
        from_seam = gate_shapes.WING - np.abs(corners[:, 1])
        assert corners[:, 2].max() + gate_shapes.EMPTY < gate_shapes.BOTTOM, "at first all of it is under the sign's bottom"
        seen = corners[:, 2] + gate_shapes.HALF_WAY > gate_shapes.BOTTOM
        assert 0.3 < seen.mean() < 0.7
        assert seen[from_seam < 20].mean() == 0, "half full it has not come to the bolts"
        # AT THE OUTER ENDS, which is where each stroke begins.
        starts = [gate_shapes.sign_way(name, sign)[0][0] for name in gate_shapes.SIGN]
        assert all(seen[np.linalg.norm(corners[:, :2] - at, axis=1) < 25].mean() > 0.9 for at in starts)
        full = corners[:, 2] + gate_shapes.BRIMFUL
        assert (full > gate_shapes.BOTTOM + 0.5).all() and full.max() < gate_shapes.TOP - 1.3, "a dark edge of iron is left above it"


def test_an_open_wing_of_the_gates_lies_low_enough_to_walk_over_and_an_upright_one_keeps_out_of_the_wall():
    frame = np.vstack(gate_shapes.sill().corners)[:, 2].max()
    for state, wing, sign in (("open", "wing_left", 1), ("open", "wing_right", -1), ("walled", "wing_right", -1)):
        pile, at, tilt = gate_shapes.GATES[state][0]()[wing]
        turn = np.radians(tilt[0])
        points = np.vstack(pile.corners)[np.unique(np.concatenate([list(face) for face in pile.faces]))]
        out = sign * (points[:, 1] * np.cos(turn) - points[:, 2] * np.sin(turn) + at[1])
        high = points[:, 1] * np.sin(turn) + points[:, 2] * np.cos(turn) + at[2]
        if state == "open":
            # IT LEAVES THE STAIRS FREE, and its hinges are seen over the frame.
            assert out.min() > 185 and high[out < 230].max() > frame + 2
            # WHO WALKS OVER IT stands in 15 cm of iron at most, and that only at its edges; and it is seen everywhere.
            assert high.max() < 16
            corners = np.vstack(pile.corners)
            faces = np.array([(face[0], face[k], face[k + 1]) for face in pile.faces for k in range(1, len(face) - 1)])
            shares = np.array([(i, j, 16 - i - j) for i in range(17) for j in range(17 - i)]) / 16
            on_it = np.einsum("sk,fkx->sfx", shares, corners[faces]).reshape(-1, 3)
            far = sign * (on_it[:, 1] * np.cos(turn) - on_it[:, 2] * np.sin(turn) + at[1])
            up = on_it[:, 1] * np.sin(turn) + on_it[:, 2] * np.cos(turn) + at[2]
            for near in range(230, 390, 10):
                for across in range(-120, 121, 40):
                    here = up[(np.abs(far - near) < 6) & (np.abs(on_it[:, 0] - across) < 12)]
                    assert 0 < here.max() < 15.5, (near, across)
        else:
            # A CELL IS 4 m, so a wall beside the stairs begins 2 m from their middle; its stones are rougher than 10 cm.
            assert out.max() < 210 and high.max() > 200


def test_the_sign_of_the_gates_is_cut_five_centimetres_deep_and_runs_across_both_wings():
    assert gate_shapes.TOP - gate_shapes.BOTTOM == 5
    for name in gate_shapes.SIGN:
        (one, wide), (other, same) = (gate_shapes.sign_way(name, sign) for sign in (1, -1))
        assert np.allclose(one * (1, -1), other) and np.allclose(wide, same)
        # IT RUNS ON OVER THE SEAM, there a bolt holds the wings, and the cut is broad enough to be seen from 8 m.
        assert one[-1, 1] > gate_shapes.WING and wide.max() > 20
        assert min(abs(one[-1, 0] - x) for x, _ in gate_shapes.BOLTS) < 6
    # NOTHING OF THE PLATES lies over the cut.
    pile = gate_shapes.wing(970, 1)
    corners = np.vstack(pile.corners)
    way, wide = gate_shapes.sign_way("horn", 1)
    for at, half in zip(way[2:-3], wide[2:-3] / 2, strict=True):
        near = np.linalg.norm(corners[:, :2] - at, axis=1) < half - 2.5
        assert not (near & (corners[:, 2] > gate_shapes.TOP - 0.5)).any(), at


def test_what_burns_in_the_infernal_seal_lies_deep_in_narrow_cuts_with_dark_edges():
    low, high = demon_parts.STRIPS["coal"]
    for k in range(4):
        assert all(max(wide) <= 8 for _, wide in gate_shapes.sign_on(k))
        pile = gate_shapes.quarter(k)
        corners = np.vstack(pile.corners)
        fire = [f for f, spot in enumerate(pile.places) if low < np.mean(spot[:, 1]) < high]
        assert fire and max(corners[list(pile.faces[f]), 2].max() for f in fire) < 21 - 6
        # THE TOP AND ITS STRUCK EDGE are cold iron.
        for face, colour in zip(pile.faces, pile.colours, strict=True):
            if corners[list(face), 2].min() > 19.5:
                assert colour[:, 3].min() > 0.9
    assert len({str(one) for one in gate_shapes.SIGNS}) == 4, "a sign of its own on each"


def test_a_plate_with_a_hole_keeps_its_area_and_every_edge_goes_down():
    square, hole = [(0, 0), (40, 0), (40, 30), (0, 30)], [(10, 10), (20, 10), (20, 20), (10, 20)]
    pieces = flat_shapes.without(square, hole)
    assert sum(flat_shapes.area(one) for one in pieces) == pytest.approx(1100)
    pile = demon_parts.Dark(3)
    flat_shapes.deck(pile, [square], [np.array(hole, float)], 10.0, 4.0, [0.5])
    corners = np.vstack(pile.corners)
    walls = [f for f in pile.faces if corners[list(f), 2].min() == 4.0]
    around = sum(np.ptp(corners[list(f)][corners[list(f), 2] == 4.0], axis=0).max() for f in walls)
    # 140 cm outside and 40 inside; struck off, the outer way is a little longer and the inner one shorter.
    assert around == pytest.approx(180, abs=10)
    assert flat_shapes.without(square, [(50, 50), (60, 50), (60, 60)]) == [square]


def test_the_halves_of_the_split_seal_break_along_the_same_crooked_line():
    halves = []
    for start in (0, 180):
        pile = demon_parts.Dark(1)
        gate_shapes.round_plate(pile, ((20, 0), (75, 0), (110, 0)), start, start + 180, "iron", (0, 0, 0), 0, broken=True)
        halves.append(np.vstack(pile.corners))
    # THE FIRST RING of one half and the last of the other lie on the same side of the middle.
    assert np.allclose(halves[0][:3], halves[1][-3:], atol=1.5)
    assert np.ptp(halves[0][:3, 1]) > 10, "crooked"


@pytest.mark.parametrize("name, high", [("FURY", 240), ("HASTE", 150), ("BULWARK", 220)])
def test_a_relic_of_war_has_the_height_of_the_page_and_falls_below_the_whole_one(monkeypatch, name, high):
    # ONLY BLENDER can make a stone or a heap of a lump. What is made of them is counted when the files are written.
    monkeypatch.setattr(relic_shapes.Relic, "stone", lambda pile, *_, **__: pile)
    monkeypatch.setattr(relic_shapes.Relic, "patched", lambda *_: None)
    whole, broken = (next(iter(getattr(relic_shapes, name)[state][0]().values()))[0] for state in ("whole", "broken"))
    for pile in (whole, broken):
        assert pile.triangles() <= relic_shapes.MOST
        assert -12 < pile.size()[0][2] <= 0.5
    assert abs(whole.size()[1][2] - high) <= 10
    assert broken.size()[1][2] < 0.8 * whole.size()[1][2]


@pytest.mark.parametrize("table", ["GATES", "SEAL", "BEACON"])
def test_the_iron_things_of_demonic_modifiers_keep_to_their_triangles(table):
    for state, (make, _) in getattr(gate_shapes, table).items():
        assert sum(pile.triangles() for pile, *_ in make().values()) <= gate_shapes.MOST, state


def test_the_pact_altar_holds_out_as_many_hands_as_the_game_offers_pacts():
    header = pathlib.Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/Dungeon/CataclysmDungeonModifierEffects.h"
    offered = int(re.search(r"PactsOffered = (\d+);", header.read_text(encoding="utf-8")).group(1))
    assert len(altar_shapes.HANDS) == offered
    # EACH AT A HEIGHT OF ITS OWN, all of them with the palm to the sky.
    heights = sorted(palm[2] for _, palm, _, _ in altar_shapes.HANDS)
    assert min(np.diff(heights)) > 25
    assert all(altar_shapes.unit(looks)[2] > 0.9 for _, _, looks, _ in altar_shapes.HANDS)


def test_a_closed_hand_is_a_fist():
    for k, (root, palm, looks, size) in enumerate(altar_shapes.HANDS):
        opened = altar_shapes.hand(palm, looks, root, size, 420 + k, k != 0)
        rock, line = altar_shapes.fist(palm, looks, root, size, 420 + k, k != 0, altar_shapes.WRISTS[k])
        ahead, looks = altar_shapes.ahead_of(palm, looks, root), altar_shapes.unit(looks)
        # ITS FINGERTIPS lie in the palm: no part of it reaches half as far ahead as the open hand does.
        reach = [((one.points[one.field.d < 0] - palm) @ ahead).max() / size for one in (opened, rock)]
        assert reach[1] < 0.62 * reach[0]
        # THE THUMB lies on top of the fingers, and nothing stands up beyond it.
        assert 14 < ((rock.points[rock.field.d < 0] - palm) @ looks).max() / size < 24
        # THE LAST LIGHT lies in the groove between two fingers: at the iron, neither buried in it nor standing off it.
        assert (np.abs(rock.field.at(np.array(line)) - 0.8) < 1).all()


def test_the_blood_runs_over_the_outside_of_the_table_and_stands_two_metres_wide_on_the_floor():
    rock, over = altar_shapes.blood_stone(step=COARSE), demon_parts.Dark(1)
    altar_shapes.overflow(over, rock)
    streams, pools = over.corners[: len(altar_shapes.STREAMS)], over.corners[len(altar_shapes.STREAMS) :]
    for stream in streams:
        # THE MIDDLE OF A STREAM lies on the stone and not in it: once all three were hidden inside.
        middle = stream.reshape(-1, 5, 3)[1:-1, 2]
        assert (rock.field.at(middle) > -0.5).mean() > 0.8
        middle = stream.reshape(-1, 5, 3)[:, 2, 2]
        assert altar_shapes.FULL - 4 < middle[0] < altar_shapes.FULL, "it begins just under the blood's surface, where nobody sees its end"
        assert np.diff(middle[1:]).max() < 3 and stream[:, 2].min() < 4, "it climbs over no stone on its way to the floor; once the first one climbed 12 cm"
    assert np.ptp(pools[0], axis=0)[:2].max() == pytest.approx(200, abs=35)
    assert all(pool[:, 2].max() <= 0.5 for pool in pools), "blood is thin, not a jelly"


def test_a_gutter_leads_from_the_basin_over_the_front_edge_and_old_blood_marks_its_way():
    rock, at = altar_shapes.blood_stone(step=COARSE), altar_shapes.GUTTER
    for x in (50, 55):
        assert rock.field.at(np.array((x, at, 94.0))) > 0 > rock.field.at(np.array((x, at - 16, 92.0))), "open above, stone beside it"
    up, side = np.array([(0, 0, 1.0)]), np.array([(1.0, 0, 0)])
    old = altar_shapes.old_blood
    assert old(np.array([(5.0, 55, 97)]), up) > 0.9 and old(np.array([(60.0, at, 80)]), side) > 0.9
    assert old(np.array([(50.0, 118, 97)]), up) < 0.1 and old(np.array([(60.0, 60, 80)]), side) < 0.1
    smooth = altar_shapes.worn_smooth
    assert smooth(np.array([(0.0, 60, 97)]), up) > 0.9 and smooth(np.array([(60.0, 60, 85)]), side) == 0


def test_four_cuffs_stand_on_the_blood_altar_wide_enough_for_a_limb_and_open():
    rock = altar_shapes.blood_stone(step=COARSE)
    assert {(np.sign(x), np.sign(y)) for (x, y), *_ in altar_shapes.CUFFS} == {(1, 1), (-1, 1), (1, -1), (-1, -1)}
    assert len({opened for *_, opened, _ in altar_shapes.CUFFS}) == 4, "no two alike"
    for (x, y), along, radius, opened, _ in altar_shapes.CUFFS:
        at, pile = altar_shapes.on_stone(rock, (x, y, 130), (0, 0, -1)), demon_parts.Dark(1)
        assert at[2] > 88, "on the table's top and not in the basin"
        altar_shapes.cuff(pile, at, (*along, 0.0), np.array((np.sign(x), 0, 0)), radius, opened)
        low, high = pile.size()
        assert low[2] < at[2] and high[2] > at[2] + 1.8 * radius and 14 < 2 * radius < 20


def test_the_bowls_rim_is_nowhere_quite_round_and_has_one_dent():
    pile = demon_parts.Dark(1)
    altar_shapes.bowl(pile, np.zeros(3), altar_shapes.WIDE)
    rim = pile.corners[1]
    far = np.hypot(rim[:, 0], rim[:, 1])
    widest = rim[far > 0.88 * far.max()]
    assert 1.5 < np.ptp(widest[:, 2])
    assert far[(np.arctan2(rim[:, 1], rim[:, 0]) > 0.7) & (np.arctan2(rim[:, 1], rim[:, 0]) < 0.8)].max() < 0.96 * far.max()


def test_both_heads_of_the_rifts_altar_look_up_at_the_camera_and_stand_out_of_its_front():
    assert {np.sign(head[0]) for head in altar_shapes.HEADS} == {-1, 1}
    for degrees, far, high, size in altar_shapes.HEADS:
        middle, front, _, _ = altar_shapes.head_axes(degrees, far, high)
        # THE GAME turns a thing's front (+x) to its camera, which looks down at 60 degrees.
        assert middle[0] > 45 and front @ altar_shapes.unit((1, 0, 1.73)) > 0.75
        assert 0.9 < size < 1.3


@pytest.mark.parametrize("gape, lost, seed", altar_heads.KINDS)
def test_a_carved_head_is_hollow_where_it_glows(gape, lost, seed):
    rock = altar_heads.carve(gape, lost, seed, 1.4)
    spots = np.argwhere(rock.d < 0) * rock.step + rock.low
    # ABOUT A THIRD OF THE ALTAR'S HEIGHT, chin to brow.
    assert 38 < np.ptp(spots[:, 1]) < 70
    x, y = np.meshgrid(np.linspace(-14, 14, 57), np.linspace(-26, 14, 81), indexing="ij")
    level = np.stack((x, y, np.full_like(x, 60.0)), -1).reshape(-1, 3)
    # THE SKIN AS SEEN FROM BEFORE THE FACE: how far in one comes at each place before the stone begins.
    depth = np.full(len(level), 60.0)
    for z in np.arange(40, -20, -0.5):
        inside = rock.at(np.column_stack((level[:, :2], np.full(len(level), z)))) < 0
        depth = np.where((depth == 60) & inside, z, depth)
    hot = altar_heads.heat(np.column_stack((level[:, :2], depth)), gape, lost)
    assert hot.max() > 0.6 and (hot > 0.3).mean() < 0.35
    assert depth[hot > 0.5].mean() < depth[hot < 0.05].mean() - 4, "an ember lies in a hollow, it is no stone that stands out"


def test_a_stream_of_blood_falls_from_the_tables_edge_and_does_not_follow_the_stone_inward():
    rock, over = altar_shapes.blood_stone(step=COARSE), demon_parts.Dark(1)
    altar_shapes.overflow(over, rock)
    for stream, (_, sign, _) in zip(over.corners, altar_shapes.STREAMS, strict=False):
        middle = stream.reshape(-1, 5, 3)[:, 2]
        low = middle[middle[:, 2] < 60]
        # UNDER THE OVERHANG it hung hidden at 40 cm from the middle once; the table's edge is at 58.
        assert len(low) >= 4 and (low[:, 0] * sign).min() > 52


def test_the_claws_of_the_rifts_altar_end_at_the_height_of_the_page_of_looks():
    # 1.3 m on the page; the claws were made 1.53 m high at first, and the altar is meant to be low.
    for k, (degrees, high) in enumerate(altar_shapes.CLAWS):
        rock = demon_parts.Rock((-110, -110, 40), (110, 110, 170), COARSE, k)
        altar_shapes.claw(rock, degrees, high, 70 + k)
        top = rock.points[rock.field.d < 0][:, 2].max()
        assert 115 < top < 147, (k, top)


# round things ------------------------------------------------------------------------------------------------------------------


def off_the_circle(radius, sides):
    """How far the middle of an edge lies inside the true circle, in cm."""
    return radius * (1 - np.cos(np.pi / sides))


def test_the_number_of_sides_keeps_every_edge_within_two_millimetres():
    for radius in (0.3, 1, 2, 4, 6, 10, 20, 30, 55, 100, 199):
        sides = sides_for(radius)
        assert off_the_circle(radius, sides) <= 0.2 + 1e-9, radius
        assert sides == 5 or off_the_circle(radius, sides - 1) > 0.2, "not one more than it needs"
    # The coordinator's own table, 2026-12-23.
    assert [sides_for(r) for r in (2, 4, 6, 10, 20, 30, 55, 100)] == [7, 10, 13, 16, 23, 28, 37, 50]


def round_things(wagon):
    for state, parts in wagon.items():
        for name, (pile, *_) in parts.items():
            yield f"wagon {state} {name}", pile
    for table in ("GATES", "SEAL", "BEACON"):
        for state, (make, _) in getattr(gate_shapes, table).items():
            for name, (pile, *_) in make().items():
                yield f"{table} {state} {name}", pile
    for cracked in (False, True):
        pile = demon_parts.Dark(1)
        psyker_shapes.anchor_iron(pile, cracked)
        yield f"anchor {cracked}", pile
    pile = demon_parts.Dark(1)
    altar_shapes.bowl(pile, altar_shapes.RIM, altar_shapes.WIDE)
    altar_shapes.surface_of_blood(pile)
    altar_shapes.pool(pile, (0, 0), (74, 98), 61)
    yield "bowl and blood", pile
    for name, pile in (("rim", dark_seal.rim()), ("eye", dark_seal.eye()), ("wave tooth", dark_seal.wave_tooth()), ("threads", stair_threads.bundle())):
        yield name, pile


def test_no_edge_of_a_round_thing_leaves_its_circle_by_more_than_two_millimetres(wagon):
    counted = 0
    for name, pile in round_things(wagon):
        for radius, sides in pile.circles:
            assert off_the_circle(radius, sides) <= 0.2 + 1e-6, (name, radius, sides)
            counted += 1
        # CORNERS OUTSIDE the circle and the middles of the edges inside it, each by half of that.
        assert all(off_the_circle(radius, sides) <= 0.4 + 1e-6 for radius, sides in pile.circles_astride), name
    assert counted > 300


def test_a_wheels_tyre_is_round_in_its_corners_and_not_only_in_the_note_of_them():
    pile = wagon_parts.wheel(1, 52.0)
    corners = np.vstack(pile.corners)
    far = np.hypot(corners[:, 0], corners[:, 2])
    outer = np.sort(np.arctan2(corners[far > 51.5, 2], corners[far > 51.5, 0]))
    widest = np.diff(np.concatenate((outer, outer[:1] + 2 * np.pi))).max()
    assert 52 * (1 - np.cos(widest / 2)) <= 0.25


# the Void ----------------------------------------------------------------------------------------------------------------------


@pytest.fixture(scope="module")
def dark():
    return {name: make() for name, (make, _) in dark_seal.STATES.items()}


def test_the_dark_seal_is_four_metres_wide_and_flat_enough_to_fight_on(dark):
    for name, parts in dark.items():
        assert sum(pile.triangles() for pile, *_ in parts.values()) <= dark_seal.MOST, name
    rim, *_ = dark["open"]["rim"]
    low, high = rim.size()
    # FOUR METRES, and no circle: here a slab reaches a forearm further out than there.
    assert np.ptp((low, high), axis=0)[:2] == pytest.approx((430, 430), abs=30)
    skin = rim.corners[0]
    assert np.quantile(skin[:, 2], 0.95) < 7.5, "the skin, without the teeth and their collars"
    assert high[2] < 19, "the highest edge of a lifted slab"


def test_the_seal_has_no_state_that_looks_half_done_before_the_first_step(dark):
    assert list(dark) == ["untouched", "open", "half", "shut"]
    for side in ("lid_right", "lid_left"):
        assert np.allclose(np.vstack(dark["untouched"][side][0].corners), np.vstack(dark["open"][side][0].corners))
    # WHAT CHANGES with the first step is the eye: it wakes, and it looks at the player.
    dull, awake = (dark[state]["eye"][0] for state in ("untouched", "open"))
    assert max(c[:, 2].max() for c in dull.colours) < 0.2 < min(c[:, 2].min() for c in awake.colours)
    assert not np.allclose(np.vstack(dull.places), np.vstack(awake.places))


def opening(parts, y):
    """From where to where the eye stands open at this height: between the two lids."""
    left, right = (np.vstack(parts[side][0].corners) for side in ("lid_left", "lid_right"))
    return left[np.abs(left[:, 1] - y) < 4][:, 0].max(), right[np.abs(right[:, 1] - y) < 4][:, 0].min()


def test_the_eye_is_an_almond_in_every_state_and_never_a_hexagon(dark):
    for state, share in (("open", 1.0), ("half", 0.45)):
        wide = {y: np.diff(opening(dark[state], y))[0] for y in (-120, -80, -40, 0, 40, 80, 120)}
        assert wide[0] == pytest.approx(2 * dark_seal.OPEN * share, abs=16)
        for y in (-120, -80, 80, 120):
            # A STRAIGHT LINE from the middle to the corner would be this wide there, a hexagon's side as wide as the middle.
            straight = wide[0] * (1 - abs(y) / dark_seal.CORNER)
            assert straight * 1.12 < wide[y] < 0.86 * wide[0], (state, y)


def test_the_game_can_move_a_lid_by_what_stands_in_its_corners_red(dark):
    shut, half = (dark[state]["lid_right"][0] for state in ("shut", "half"))
    for pile in (shut, half):
        corners, red = np.vstack(pile.corners), {}
        for face, colour in zip(pile.faces, pile.colours, strict=True):
            red.update(zip(face, colour[:, 0], strict=True))
        eye = np.array([red[k] for k in sorted(red)]) * dark_seal.OPEN
        assert np.allclose(eye, dark_seal.half_open(corners[sorted(red), 1]), atol=0.6)


def test_both_shut_lids_meet_without_a_gap_and_their_teeth_interlock():
    grid = dark_seal.Grid(512, seed=7)
    far, right = dark_seal.seam_field(grid)
    # ALONG THE SEAM the one lid begins where the other ends: a hand's breadth beside it there is only one of the two.
    opened = np.abs(grid.y) < 120
    assert right[opened & (grid.x > 14)].all() and not right[opened & (grid.x < -14)].any()
    # Interlocked: on many heights the right lid reaches over the middle, on others the left one.
    reach = [grid.x[k][right[k]].min() for k in np.flatnonzero(np.abs(grid.y[:, 0]) < 100)]
    assert min(reach) < -5 and max(reach) > 5


def test_the_slabs_round_the_eye_are_uneven_and_do_not_lie_in_each_other():
    slabs = dark_seal.slabs()
    spots = np.stack(np.meshgrid(np.arange(-232, 232, 1.5), np.arange(-232, 232, 1.5)), -1)
    inside = [dark_seal.within(outline, spots) > 0 for outline, *_ in slabs]
    # Square centimetres that two of them share, of the 40,000 that all cover.
    assert (sum(inside) > 1).sum() * 1.5**2 < 40
    # HOW LONG each is from one end to the other: half of them no longer than half a metre.
    long = [np.ptp((outline - outline.mean(0)) @ np.linalg.svd(outline - outline.mean(0))[2][0]) for outline, *_ in slabs]
    assert 18 < min(long) < 36 and np.median(long) < 50 and max(long) < 85
    lifted = [up for _, up, *_ in slabs]
    assert min(lifted) < 3 and max(lifted) > 8
    # NO CIRCLE OUTSIDE.
    assert np.ptp([np.linalg.norm(outline, axis=1).max() for outline, *_ in slabs]) > 20


def test_the_skin_of_a_lid_is_nowhere_folded_over(dark):
    for side in ("lid_right", "lid_left"):
        pile, *_ = dark["shut"][side]
        corners, back = np.vstack(pile.corners), 0.0
        for face in pile.faces:
            q = corners[list(face)]
            for a, b, c in ((0, 1, 2), (0, 2, 3))[: len(face) - 2]:
                back += max(0, -np.cross(q[b] - q[a], q[c] - q[a])[2] / 2)
        assert back < 5, "square centimetres that show their back, which is black"


def test_what_of_a_lid_is_drawn_back_lies_under_the_skin(dark):
    for state in ("open", "half"):
        for side in ("lid_right", "lid_left"):
            corners = np.vstack(dark[state][side][0].corners)
            behind = np.abs(corners[:, 0]) - dark_seal.half_open(corners[:, 1])
            assert behind.max() < dark_seal.TUCKED + 14, "no further than the skin reaches"
            under = behind > 5
            assert (corners[under, 2] <= dark_seal.heights_at(0, corners[under, :2]) + 0.4).mean() > 0.95, (state, side)


def test_a_tooth_that_counts_a_wave_stands_first_and_lies_on_the_ring_afterwards(dark):
    for k in range(3):
        for state, upright in (("open", True), ("shut", False)):
            pile, at, tilt = dark[state][f"wave{k + 1}"]
            corners = np.vstack(pile.corners)
            for axis, degrees in zip(np.eye(3), tilt, strict=True):
                corners = dark_seal.turn(corners, axis, degrees)
            corners = corners + at
            assert (corners[:, 2].max() > 50) if upright else (corners[:, 2].max() < 8.5), (state, k)
            if not upright:
                far = np.hypot(corners[:, 0], corners[:, 1])
                assert far.min() > dark_seal.INNER - 8 and far.max() < dark_seal.OUTER[0], "in the slime, across no slab's outer edge"


def test_the_threads_span_the_stairs_and_lie_on_them_once_torn():
    whole, torn = stair_threads.bundle(), stair_threads.bundle(True)
    for pile in (whole, torn):
        assert pile.triangles() <= stair_threads.MOST
    low, high = whole.size()
    assert low[0] < -200 and high[0] > 200 and 90 < high[2] < 135
    # OVER THE STAIRS the torn ones are down on the steps.
    corners = np.vstack(torn.corners)
    over = corners[np.abs(corners[:, 0]) < 80]
    # Nine tenths of it lie on them; what is left bridges the edge of a step.
    assert np.quantile(over[:, 2] - stair_threads.ground(over), 0.9) < 8


def test_every_thread_leaves_the_floor_beside_the_stairs_and_none_comes_out_of_a_step():
    edge = stair_threads.STEPS[0][0]
    for way, _ in stair_threads.ways():
        for end in (way, way[::-1]):
            assert abs(end[0, 0]) > edge + 10
            # FROM ITS FOOT TO ITS NECK it stays beside the lowest step.
            to_the_neck = end[: np.argmax(end[:, 2] > 30)]
            assert (np.abs(to_the_neck[:, 0]) > edge).all()


def test_the_hole_in_the_iris_is_large_enough_to_be_seen_from_the_games_camera():
    colour = dark_seal.eye_pictures(256)["colour"].mean(-1)
    cm = 2 * dark_seal.EYE_REACH / 256 * dark_seal.LARGER
    up, along = (np.indices(colour.shape) - 127.5) * cm
    # ON THE EYE ITSELF, in cm: 60 long and 28 wide, and dark to its ends.
    hole = colour[(along / 30) ** 2 + (up / 14) ** 2 < 1]
    rim = colour[np.abs(np.hypot(along / 30, up / 14) - 1.7) < 0.2]
    assert np.quantile(hole, 0.95) < 0.5 * np.median(rim)


def test_the_swords_block_is_one_stone_and_the_split_parts_it_in_two():
    whole = relic_shapes.block()
    inside = whole.field.d < 0
    for side in (inside[0], inside[-1], inside[:, 0], inside[:, -1], inside[..., -1]):
        assert not side.any(), "it reaches the box it is worked out in and would be cut off there"
    halves = [(whole.piece((relic_shapes.SPLIT, sign)).field.d < 0).sum() / inside.sum() for sign in (1, -1)]
    assert min(halves) > 0.3
    # THE BLADE STANDS IN THE SPLIT: in its middle the cracked block is open, and beside it there is stone.
    split = relic_shapes.block().crack(relic_shapes.SPLIT)
    assert split.field.at(np.array([(0.0, 0.0, 52.0)]))[0] > 0
    assert (split.field.at(np.array([(-20.0, 0.0, 45.0), (20.0, 0.0, 45.0)])) < 0).all()


def test_the_blade_has_notches_deep_enough_to_be_seen_from_three_metres():
    pile = relic_shapes.Relic(1)
    relic_shapes.great_blade(pile, 38, 178)
    corners = np.vstack(pile.corners)
    for side, at, deep, _ in relic_shapes.NOTCHES:
        edge = corners[np.sign(corners[:, 1]) == side]
        full = np.interp(at, (40, 78, 176), (17, 23, 28)) / 2
        near = edge[np.abs(edge[:, 2] - at) < 1.5]
        rings = [np.abs(near[near[:, 2] == z][:, 1]).max() for z in np.unique(near[:, 2])]
        assert full - min(rings) > 0.65 * deep, at
    assert sum(deep >= 3 for _, _, deep, _ in relic_shapes.NOTCHES) >= 4


def test_the_drums_hide_is_worn_round_and_nothing_of_it_is_drawn_out():
    pile = relic_shapes.Relic(1)
    relic_shapes.drum(pile)
    low, high = war_things_surfaces.STRIPS["hide"]
    many = 0
    corners = np.vstack(pile.corners)
    for face, spot in zip(pile.faces, pile.places, strict=True):
        if not (spot[:, 1] > low).all() or not (spot[:, 1] < high).all():
            continue
        many += 1
        at = corners[list(face)]
        # ONCE ROUND is the whole picture: no face spans more than its own share of it, at the picture's end neither.
        assert np.ptp(spot[:, 0]) < 1.6 / 36
        r = np.hypot(at[:, 1], at[:, 2])
        if r.max() < 46:
            wanted = r / war_things_surfaces.HIDE_CM * (high - low - 2 * war_things_surfaces.EDGE) + low + war_things_surfaces.EDGE
            assert spot[:, 1] == pytest.approx(wanted, abs=1e-6)
    assert many == 2 * 6 * 36


def test_a_patch_of_stone_or_earth_wears_its_picture_at_its_true_size():
    pile = relic_shapes.Relic(1)
    n = 13
    x, y = np.meshgrid(np.linspace(0, 120, n), np.linspace(0, 120, n))
    corners = np.column_stack((x.ravel(), y.ravel(), 0 * x.ravel()))
    faces = [f for i in range(n - 1) for j in range(n - 1) for f in ((i * n + j, i * n + j + 1, i * n + n + j), (i * n + j + 1, i * n + n + j + 1, i * n + n + j))]
    pile.add(corners, faces, np.zeros((len(faces), 3, 2)))
    pile.patched(0, "earth")
    low, high = war_things_surfaces.STRIPS["earth"]
    for face, spot in zip(pile.faces, pile.places, strict=True):
        assert low <= spot[:, 1].min() and spot[:, 1].max() <= high
        a, b = corners[list(face)][1] - corners[list(face)][0], (spot[1] - spot[0]) * war_things_surfaces.LONG_CM
        # A PATCH TALLER THAN ITS STRIP is made a little smaller, never larger.
        assert 0.55 < np.linalg.norm(b) / np.linalg.norm(a) <= 1.001
