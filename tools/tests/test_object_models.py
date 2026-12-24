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
import altar_shapes  # noqa: E402
import demon_parts  # noqa: E402
import demon_surfaces  # noqa: E402
import gate_shapes  # noqa: E402
import psyker_shapes  # noqa: E402
import relic_shapes  # noqa: E402
import wagon_shapes  # noqa: E402
import war_things_surfaces  # noqa: E402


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


def test_the_wagon_has_the_size_of_the_page_of_looks(wagon):
    # 3.5 m long without the ropes that the soldiers hold, 1.8 m wide, 2.2 m high.
    size = np.ptp(corners_of(wagon["whole"], ("ropes",)), axis=0)
    assert size == pytest.approx((350, 180, 215), abs=12)


def test_the_wagon_stands_on_the_floor_in_every_state(wagon):
    for name, parts in wagon.items():
        low = corners_of(parts)[:, 2].min()
        # The damaged one rolls on what is left of a wheel, so its rim goes a little into the floor.
        assert (-20 if name == "damaged" else -3) < low <= 0.5, (name, low)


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
    ropes, at, _ = wagon[state]["ropes"]
    ends = np.vstack(ropes.corners) + at
    body = np.vstack(wagon[state][body][0].corners)
    assert min(np.linalg.norm(body - one, axis=1).min() for one in ends) < 4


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


@pytest.mark.parametrize("module", [demon_surfaces, war_things_surfaces])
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
    assert altar_shapes.DRY < altar_shapes.HALF_FULL < altar_shapes.FULL < altar_shapes.BASIN[2]
    rock = altar_shapes.blood_stone(step=COARSE)
    # THE SURFACE'S EDGE lies inside the stone at every height, so that no gap shows as it rises.
    a = np.linspace(0, 2 * np.pi, 40, endpoint=False)
    for high in np.linspace(altar_shapes.HALF_FULL - 8, altar_shapes.FULL, 6):
        rim = np.column_stack((50 * np.cos(a), 50 * np.sin(a), np.full(40, high)))
        assert (rock.field.at(rim) < 1.5).mean() > 0.85, high


# the things of the Psyker's room and of the dungeon modifiers -----------------------------------------------------------------


@pytest.mark.parametrize("cracked", [False, True])
def test_the_soul_anchors_iron_and_soul_leave_room_for_the_stone_at_its_foot(cracked):
    pile = demon_parts.Dark(1)
    psyker_shapes.anchor_iron(pile, cracked)
    psyker_shapes.soul(pile)
    assert pile.triangles() + 700 <= psyker_shapes.MOST
    assert 280 <= max(c[:, 2].max() for c in pile.corners) <= 320, "the page says three metres high"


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


def test_the_blood_of_the_gates_is_hidden_at_first_and_higher_than_the_plates_later_but_never_over_the_brim():
    for sign in (1, -1):
        low, high = gate_shapes.blood_in_grooves(sign).size()
        assert high[2] + gate_shapes.EMPTY < 12, "under the plates"
        assert low[2] + gate_shapes.HALF_WAY > 16, "over the groove's bottom"
        assert high[2] + gate_shapes.BRIMFUL < 28, "under the brim"


def test_both_wings_of_the_gates_carry_one_half_of_the_same_skull():
    for name in gate_shapes.FACE:
        (one, wide), (other, same) = (gate_shapes.groove_way(name, sign) for sign in (1, -1))
        assert np.allclose(one * (1, -1), other) and np.allclose(wide, same)
        assert (one[:, 1] > 5).all() and (np.abs(one[:, 0]) < gate_shapes.LONG / 2).all()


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
def test_a_relic_of_war_has_the_height_of_the_page_and_falls_below_the_whole_one(name, high):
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


def test_the_blood_runs_over_the_outside_of_the_table_and_stands_two_metres_wide_on_the_floor():
    rock, over = altar_shapes.blood_stone(step=COARSE), demon_parts.Dark(1)
    altar_shapes.overflow(over, rock)
    streams, pools = over.corners[: len(altar_shapes.STREAMS)], over.corners[len(altar_shapes.STREAMS) :]
    for stream in streams:
        # THE MIDDLE OF A STREAM lies on the stone and not in it: once all three were hidden inside.
        middle = stream.reshape(-1, 5, 3)[1:-1, 2]
        assert (rock.field.at(middle) > -0.5).mean() > 0.8
        assert stream[:, 2].max() > altar_shapes.BASIN[2] - 4 and stream[:, 2].min() < 4
    assert np.ptp(pools[0], axis=0)[:2].max() == pytest.approx(200, abs=35)
    assert all(pool[:, 2].max() < 3 for pool in pools)


def test_the_rifts_altar_has_two_horned_heads_on_its_front_corners_that_look_up_at_the_camera():
    heads = altar_shapes.heads(step=2.6)
    assert len(heads) == 2 and {np.sign(head.middle[1]) for head in heads} == {-1, 1}
    for head in heads:
        # THE GAME turns a thing's front (+x) to its camera, which looks down at 60 degrees.
        assert head.middle[0] > 45 and head.front @ altar_shapes.unit((1, 0, 1.73)) > 0.75
        rock = head.rock()
        spots = rock.points[rock.field.d < 0]
        # ABOUT A THIRD OF THE ALTAR'S HEIGHT, chin to brow; the stump of a broken horn stands a little over that. A hand's breadth out of the block.
        assert 38 < np.ptp((spots - head.middle) @ head.up) < 66
        assert np.hypot(*spots[:, :2].T).max() > 95 + 10
        # THE SOCKETS AND THE MOUTH ARE OPEN, and something burns behind each of them.
        for at in ((-9, 2, 11), (9, 2, 11), (0, -17, 14)):
            assert rock.field.at(head.at(*at)[None])[0] > 0, at
        # Horns that reach far over the brow, on the head and not in the floor.
        assert sum(1 for _ in head.horns()) == (1 if head.lost else 2)
        for horn in head.horns():
            tip = ((horn.points[horn.field.d < 0] - head.middle) @ head.up).max()
            assert tip > 50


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
