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


def test_the_wagon_has_the_size_of_the_page_of_looks(wagon):
    # 3.5 m long without the ropes that the soldiers hold, 1.8 m wide, 2.2 m high.
    size = np.ptp(corners_of(wagon["whole"], ("ropes",)), axis=0)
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
    assert pile.triangles() <= psyker_shapes.MOST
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


def test_the_blood_of_the_gates_is_hidden_at_first_stands_in_the_grooves_later_and_runs_over_at_last():
    # A groove's bottom is 16 cm high, its rim 29.5, the plate beside it 14.
    for sign in (1, -1):
        corners = np.vstack(gate_shapes.blood_in_grooves(sign).corners)[:, 2]
        spilled, on_rim = corners < 8, corners > 17
        level = corners[(corners > 14.5) & ~on_rim]
        assert spilled.any() and on_rim.any()
        assert corners.max() + gate_shapes.EMPTY < 14, "at first all of it is under the plates"
        assert level.min() + gate_shapes.HALF_WAY > 16, "over the groove's bottom"
        assert corners.max() + gate_shapes.HALF_WAY < 29, "nothing on the rim yet"
        assert corners[spilled].max() + gate_shapes.HALF_WAY < 14, "nothing on the plates yet"
        assert corners.max() + gate_shapes.BRIMFUL > 29.5 and np.quantile(corners[spilled], 0.2) + gate_shapes.BRIMFUL > 13.5, "over the rim and down onto the plate"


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
    assert np.ptp((low, high), axis=0)[:2] == pytest.approx((400, 400), abs=6)
    assert np.quantile(rim.corners[0][:, 2], 0.95) < 6, "the ring itself, without the teeth and their collars"
    assert high[2] < 7.5, "and so are the teeth that lie on it"


def test_both_lids_meet_without_a_gap_and_open_the_eye_by_the_width_of_the_order(dark):
    assert dark["shut"]["lid_right"][1] == (0, 0, 0)
    assert dark["open"]["lid_right"][1][0] - dark["open"]["lid_left"][1][0] == 2 * dark_seal.OPEN == 260
    grid = dark_seal.Grid(512, seed=7)
    far, right = dark_seal.seam_field(grid)
    # ALONG THE SEAM the one lid begins where the other ends: a hand's breadth beside it there is only one of the two.
    opened = np.abs(grid.y) < 120
    assert right[opened & (grid.x > 14)].all() and not right[opened & (grid.x < -14)].any()
    # Interlocked: on many heights the right lid reaches over the middle, on others the left one.
    reach = [grid.x[k][right[k]].min() for k in np.flatnonzero(np.abs(grid.y[:, 0]) < 100)]
    assert min(reach) < -5 and max(reach) > 5


def test_the_skin_of_a_lid_is_nowhere_folded_over(dark):
    for side in ("lid_right", "lid_left"):
        pile, *_ = dark["shut"][side]
        corners, back = np.vstack(pile.corners), 0.0
        for face in pile.faces:
            q = corners[list(face)]
            for a, b, c in ((0, 1, 2), (0, 2, 3))[: len(face) - 2]:
                back += max(0, -np.cross(q[b] - q[a], q[c] - q[a])[2] / 2)
        assert back < 5, "square centimetres that show their back, which is black"


def test_no_lid_comes_up_through_the_ring_when_the_eye_is_open(dark):
    for side in ("lid_right", "lid_left"):
        pile, at, _ = dark["open"][side]
        corners = np.vstack(pile.corners) + at
        under = (np.hypot(corners[:, 0], corners[:, 1]) < pile.within) & (np.abs(corners[:, 0]) > dark_seal.half_open(corners[:, 1]) + 4)
        assert (corners[under, 2] <= dark_seal.heights_at(0, corners[under, :2]) + 0.4).mean() > 0.97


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
                assert far.min() > dark_seal.INNER and far.max() < dark_seal.OUTER


def test_the_threads_span_the_stairs_and_lie_on_them_once_torn():
    whole, torn = stair_threads.bundle(), stair_threads.bundle(True)
    for pile in (whole, torn):
        assert pile.triangles() <= stair_threads.MOST
    low, high = whole.size()
    assert low[0] < -200 and high[0] > 200 and 90 < high[2] < 130
    # OVER THE STAIRS the torn ones are down on the steps.
    corners = np.vstack(torn.corners)
    over = corners[np.abs(corners[:, 0]) < 80]
    # Nine tenths of it lie on them; what is left bridges the edge of a step.
    assert np.quantile(over[:, 2] - stair_threads.ground(over), 0.9) < 8
