"""Death's silent village: the rules a made floor keeps (`docs/Death_Village_Plan.md`), on a floor of each of the five outlines, and that
each rule's check notices a floor that breaks it. Also its land, its pieces and the pictures its surfaces are drawn with."""

import copy
import importlib
import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")

MODELS = pathlib.Path(__file__).resolve().parents[2] / "tools" / "models"


def module(name):
    sys.path.insert(0, str(MODELS))
    try:
        return importlib.import_module(name)
    finally:
        sys.path.remove(str(MODELS))


@pytest.fixture(scope="module")
def vp():
    return module("village_plan")


@pytest.fixture(scope="module")
def vl():
    return module("village_land")


@pytest.fixture(scope="module")
def pieces():
    made = module("village_pieces")
    yield made
    module("village_parts").light(False)


@pytest.fixture(scope="module")
def plans(vp):
    """One floor of each outline, each with the lit window."""
    return {name: vp.make(seed, 1, True, name) for seed, name in enumerate(vp.OUTLINES, 1)}


@pytest.fixture(scope="module")
def lands(vl, plans):
    return {name: vl.land(plan) for name, plan in plans.items()}


# the plan ------------------------------------------------------------------------------------------------------------------------------


def test_a_floor_of_each_of_the_five_outlines_keeps_every_rule(vp, plans):
    assert len(vp.OUTLINES) == 5
    for name, plan in plans.items():
        assert plan.outline == name
        assert vp.faults(plan) == []


def test_two_floors_that_follow_each_other_never_have_the_same_outline(vp):
    for seed in range(40):
        outlines = [vp.outline_of(seed, floor) for floor in range(1, 8)]
        assert all(a != b for a, b in zip(outlines, outlines[1:], strict=False))
        assert set(outlines) == set(vp.OUTLINES)


def test_a_floor_is_as_large_as_a_lava_floor_and_has_as_many_enemies_for_its_ground(vp, plans):
    for plan in plans.values():
        walked = np.argwhere(plan.walked)
        assert 850 <= len(walked) <= 1050
        assert np.hypot(*(walked.max(0) - walked.min(0) + 1)) <= 75
        assert plan.enemies() == round(len(walked) * 0.24)


def test_every_walked_cell_lies_in_a_square_of_two_by_two_and_can_be_reached(vp, plans):
    for plan in plans.values():
        assert not vp.narrow(plan.cells).any()
        steps = vp.reached(plan.cells, plan.start)
        assert not steps[plan.walked].mask.any()


def test_a_house_hides_no_walked_ground_and_its_door_looks_at_a_way(vp, plans):
    for plan in plans.values():
        assert len(plan.houses) >= vp.LEAST_HOUSES
        for house in plan.houses:
            assert not any(plan.walked[c] for c in vp.hidden(vp.roof_points(house)))
            wide = vp.FORMS[house.form][0]
            before = vp.set_down(house.x, house.y, house.turn, np.array([(0.0, -wide / 2 - d) for d in (1.5, 3.0, 4.5, 6.0)]))
            assert any(plan.walked[tuple((p // vp.CELL).astype(int))] for p in before), (plan.outline, house)


def test_a_house_that_stands_before_a_way_is_named(vp, plans):
    plan = copy.deepcopy(plans["end"])
    house = plan.houses[0]
    # Moved onto the near side of a way: the cell behind its roof is walked on.
    cell = next(c for c in map(tuple, np.argwhere(plan.walked)) if not plan.walked[c[0] - 1, c[1]] and not plan.walked[c[0] - 2, c[1]])
    house.x, house.y, house.turn = (cell[0] - 0.4) * vp.CELL, (cell[1] + 0.5) * vp.CELL, 0.0
    assert any("hides walked ground" in fault for fault in vp.faults(plan))


def test_no_two_houses_of_one_make_stand_within_30_m_and_the_forms_are_mixed(vp, plans):
    assert vp.SAME_HOUSE_APART == 30.0
    for plan in plans.values():
        for k, a in enumerate(plan.houses):
            assert not any((a.form, a.make) == (b.form, b.make) and np.hypot(a.x - b.x, a.y - b.y) < 30 for b in plan.houses[k + 1 :])
        assert len({h.form for h in plan.houses}) >= 4
        assert np.std([h.turn for h in plan.houses]) > 20


def test_one_window_is_lit_on_the_floor_that_has_it_and_none_on_the_others(vp, plans):
    for plan in plans.values():
        assert sum(h.lit for h in plan.houses) <= 1
        assert [h.name for h in plan.houses if h.lit] in ([], ["house_chimney_1"])
    assert sum(sum(h.lit for h in plan.houses) for plan in plans.values()) >= 3
    assert sum(h.lit for h in vp.make(1, 1, False, "end").houses) == 0
    assert all(1 <= vp.lit_floor(seed, 6) <= 6 for seed in range(30))


def test_the_camera_sees_a_large_thing_within_9_m_and_six_small_ones_from_every_walked_cell(vp, plans):
    assert (vp.LARGE_WITHIN, vp.LEAST_SMALL) == (9.0, 6)
    for plan in plans.values():
        assert vp.empty_views(plan) == ([], [])


def test_a_place_whose_view_is_empty_is_named(vp, plans):
    plan = copy.deepcopy(plans["side"])
    cell = tuple(int(v) for v in np.argwhere(plan.walked)[len(np.argwhere(plan.walked)) // 2])
    me = (np.array(cell) + 0.5) * vp.CELL
    near = lambda x, y: abs(x - me[0]) < 16 and abs(y - me[1]) < 20  # noqa: E731
    plan.things = [t for t in plan.things if not near(t.x, t.y)]
    plan.graves = [g for g in plan.graves if not near(g[0], g[1])]
    plan.houses = [h for h in plan.houses if not near(h.x, h.y)]
    no_large, few_small = vp.empty_views(plan)
    assert cell in no_large and cell in few_small
    assert any("no large thing in their picture" in fault for fault in vp.faults(plan))


def test_the_picture_is_what_the_cameras_arm_of_8_m_shows_of_level_ground(vp):
    before, beyond, near, far = vp.PICTURE
    high, behind = 8 * np.sin(np.radians(60)), 8 * np.cos(np.radians(60))
    half = np.degrees(np.arctan(np.tan(np.radians(45)) * 1080 / 2560))
    assert before == pytest.approx(behind - high / np.tan(np.radians(60 + half)), abs=0.06)
    assert beyond == pytest.approx(high / np.tan(np.radians(60 - half)) - behind, abs=0.06)
    inside = vp.in_picture(np.array([(100.0, 100.0)]), np.array([(104.9, 100.0), (105.4, 100.0), (97.0, 106.8), (97.0, 107.4), (105.0, 111.0), (96.7, 100.0)]))
    assert inside[0].tolist() == [True, False, True, False, True, False]


def test_graves_coffins_and_bones_are_never_set_down_twice_alike(vp, plans):
    for plan in plans.values():
        shut = np.array([g[5] for g in plan.graves if not g[2]])
        assert np.std(shut) > 3 and len(np.unique(np.round(shut, 3))) > 0.95 * len(shut)
        coffins = [t for t in plan.things if t.name.startswith("coffin")]
        assert len({round(t.turn, 5) for t in coffins}) == len(coffins)
        heaps = [t for t in plan.things if t.name in vp.BONES]
        for k, a in enumerate(heaps):
            assert all(np.hypot(a.x - b.x, a.y - b.y) >= vp.BONES_APART for b in heaps[k + 1 :])
        cloths = [t for t in plan.things if t.name.startswith("cloth")]
        for k, a in enumerate(cloths):
            assert all(np.hypot(a.x - b.x, a.y - b.y) >= vp.CLOTHS_APART for b in cloths[k + 1 :])
        # What is laid on a way: nine makes of loose bones, and few pairs of one make within a view's width.
        lie = [t for t in plan.things if t.kind == "flat" and t.name not in vp.PRINTS]
        twice = sum(a.name == b.name and np.hypot(a.x - b.x, a.y - b.y) < vp.SAME_APART for k, a in enumerate(lie) for b in lie[k + 1 :])
        assert len(vp.LOOSE) == 9 and twice < 0.08 * len(lie), (plan.outline, twice, len(lie))


def test_only_what_lies_flat_is_on_walked_ground(vp, plans):
    for plan in plans.values():
        for thing in plan.things:
            if plan.walked[int(thing.x // vp.CELL), int(thing.y // vp.CELL)]:
                assert thing.kind == "flat" and thing.name in vp.FLAT, thing
        for x, y, *_ in plan.graves:
            assert not plan.walked[int(x // vp.CELL), int(y // vp.CELL)]


def test_the_chapel_is_not_always_at_the_far_end(vp, plans):
    walked = {name: (np.argwhere(plan.walked) + 0.5) * vp.CELL for name, plan in plans.items()}
    share = {name: (plans[name].chapel[0] - w[:, 0].min()) / np.ptp(w[:, 0]) for name, w in walked.items()}
    assert share["end"] > 0.6
    assert 0.3 < share["mound"] < 0.7 and plans["mound"].mound > 1.5
    assert all(plans[name].mound == 0 for name in ("end", "side", "hamlets", "wood"))
    across = (plans["side"].chapel[1] - walked["side"][:, 1].min()) / np.ptp(walked["side"][:, 1])
    assert across < 0.3 or across > 0.7


def test_two_floors_of_one_outline_differ(vp, plans):
    other = vp.make(41, 1, True, "end")
    assert (other.cells != plans["end"].cells).mean() > 0.1


# the land ------------------------------------------------------------------------------------------------------------------------------


def on_ways(vl, vp, plan):
    per = int(vp.CELL / vl.STEP)
    padded = np.pad(np.repeat(np.repeat(plan.walked, per, 0), per, 1), 1)
    return padded[:-1, :-1] | padded[1:, :-1] | padded[:-1, 1:] | padded[1:, 1:]


def test_the_land_is_level_where_one_walks_and_rises_and_falls_beside_it(vp, vl, plans, lands):
    for name, plan in plans.items():
        ground, ways = lands[name], on_ways(vl, vp, plan)
        assert np.abs(ground.z[ways]).max() == 0
        assert ground.z.max() > 0.3 and ground.z.min() < -8
        # Half a metre beside a way it has hardly left it: no step at a cell's side.
        beside = vp.away_from(ways, 3) == 1
        assert np.abs(ground.z[beside]).max() < 0.3


def test_the_chapel_of_the_mound_stands_high_and_level(vp, vl, plans, lands):
    plan, ground = plans["mound"], lands["mound"]
    assert ground.mound > 1.2
    x0, x1, half = vp.CHAPEL_BOX
    under = ground.high(vp.set_down(*plan.chapel, vp.inside_of(x0, x1, -half, half, 1.0)))
    assert np.abs(under - ground.mound).max() < 0.02
    assert all(lands[name].mound == 0 for name in ("end", "side", "hamlets", "wood"))


def test_the_land_is_level_under_an_open_grave(vp, vl, plans, lands):
    for name, plan in plans.items():
        opened = [g for g in plan.graves if g[2]]
        assert opened
        for x, y, *_ in opened:
            strip = lands[name].high((x, y) + vp.inside_of(-vp.STRIP[0] / 2, vp.STRIP[0] / 2, -vp.STRIP[1] / 2, vp.STRIP[1] / 2, 0.5))
            assert np.ptp(strip) < 1e-9, (name, x, y)
    # On the mound some lie on its slope: there the land would not be level of itself.
    assert max(abs(lands["mound"].high((g[0], g[1]))) for g in plans["mound"].graves if g[2]) > 0.2


def test_every_piece_stands_on_the_land_and_is_in_the_catalogue(vp, vl, pieces, plans, lands):
    for name, plan in plans.items():
        placed = vl.placed(plan, lands[name])
        assert len(placed) == len(plan.houses) + 1 + len(plan.things) + len(plan.graves) + len(plan.trees)
        assert {p[0] for p in placed} <= set(pieces.CATALOGUE)
        for piece, _, _, z, _, _ in placed:
            if piece.startswith(("house", "shed", "cart", "well")):
                assert abs(z) < 0.03, (name, piece, z)


def test_the_plans_measures_are_the_pieces_own(vp, pieces):
    for form, (wide, long, walls, roof) in vp.FORMS.items():
        for make in vp.MAKES:
            low, high = (v / 100 for v in pieces.piece(f"house_{form}_{make}").box())
            # The eaves, a chimney, a prop and the step before the door reach past the walls.
            assert long - 0.5 <= high[0] - low[0] <= long + 2.6 and wide - 0.5 <= high[1] - low[1] <= wide + 3.0
            assert high[2] <= walls + roof + 2.6 and low[2] > -0.6
    low, high = (v / 100 for v in pieces.piece("chapel").box())
    assert low[0] >= vp.CHAPEL_BOX[0] - 0.3 and high[0] <= vp.CHAPEL_BOX[1] + 0.3 and max(-low[1], high[1]) <= vp.CHAPEL_BOX[2] + 0.3
    assert high[2] <= vp.SPIRE_HIGH + 0.3
    for name in vp.CARTS:
        low, high = (v / 100 for v in pieces.piece(name).box())
        assert low[0] >= vp.CART_BOX[0] - 0.3 and high[0] <= vp.CART_BOX[1] + 0.3 and max(-low[1], high[1]) <= vp.CART_BOX[2] + 0.3


def test_every_piece_is_a_model_of_its_own_with_its_origin_on_the_ground(pieces):
    names = list(pieces.CATALOGUE)
    assert sum(n.startswith("house") for n in names) == 13 and sum(n.startswith("shed") for n in names) == 3 and sum(n.startswith("cart") for n in names) == 2
    assert {"house_fallen_0", "house_half_0", "house_barn_0"} <= set(names)
    for name in ("house_small_0", "shed_3", "cart_2", "well", "fence_1", "coffin_shut_1", "tree_1", "prints_2"):
        piece = pieces.piece(name)
        low, high = piece.box()
        # A tree's roots and a post's foot reach into the ground.
        assert -90 < low[2] < 12 and low[0] < 0 < high[0] and low[1] < 0 < high[1], name
        for corners, faces, tone, laid in piece.meshes.values():
            assert faces.max() < len(corners) == len(tone) and laid.shape == (len(faces), 4, 2)
    assert pieces.piece("tree_1").triangles() <= 900 and pieces.piece("tree_far_1").triangles() < 0.4 * pieces.piece("tree_1").triangles()
    assert pieces.piece("house_chimney_1").lamp is not None and pieces.piece("house_chimney_0").lamp is None


def test_a_view_counts_what_its_picture_touches(vp, vl, pieces, plans, lands):
    plan, ground = plans["end"], lands["end"]
    cells, counts = vl.in_views(plan, ground)
    assert len(cells) == plan.walked.sum()
    assert (counts["all"] == sum(counts[k] for k in counts if k != "all")).all()
    assert (counts["ground"] > 0).all() and counts["all"].max() < 250_000
    assert np.median(counts["all"]) < 40_000
    # The player's own place is in the picture; what lies behind the camera or far to its side is not.
    at, sides = vl.eye((100.0, 100.0)), vl.sides()
    inside = lambda p: bool((((np.array(p, float) - at) @ sides.T) >= 0).all())  # noqa: E731
    assert inside((100, 100, 0)) and inside((105.5, 100, 0)) and inside((98, 106, 0))
    assert not inside((90, 100, 0)) and not inside((100, 125, 0)) and not inside((115, 100, 0))


# the pictures --------------------------------------------------------------------------------------------------------------------------


def test_no_picture_is_larger_than_2048_points_or_narrower_than_4_m_or_wider_than_10(vp):
    surfaces = module("village_surfaces")
    assert {"earth_a", "earth_b", "trodden", "dug", "road", "boards", "shakes", "field_stone", "chapel_stone", "bone", "cloth"} <= set(surfaces.PICTURES)
    for name, ((wide, high), points) in surfaces.PICTURES.items():
        assert max(points) <= 2048, name
        assert 400 <= wide <= 1000, name
        assert high <= 1000 or name == "road"
    assert surfaces.PICTURES["earth_a"][0] != surfaces.PICTURES["earth_b"][0]


def test_a_picture_made_seamless_comes_again_without_a_seam(vp):
    surfaces = module("village_surfaces")
    rng = np.random.default_rng(3)
    picture = vp.blurred(rng.random((96, 96)), 3.0) + np.linspace(0, 0.4, 96)[:, None]
    made = surfaces.seamless(picture)
    step = lambda a: max(np.abs(a[0] - a[-1]).max(), np.abs(a[:, 0] - a[:, -1]).max())  # noqa: E731
    inner = np.abs(np.diff(made, axis=0)).max()
    assert step(picture) > 0.3
    assert step(made) < 1.5 * inner


def test_the_height_read_from_a_picture_of_slopes_is_the_height_they_came_from(vp):
    surfaces = module("village_surfaces")
    y, x = np.indices((64, 64))
    height = 1.5 * np.sin(2 * np.pi * x / 64) + 0.8 * np.cos(2 * np.pi * 2 * y / 64)
    back = surfaces.height_of(surfaces.slopes_of(height, 1.0), 1.0)
    assert np.abs(back - (height - height.mean())).max() < 0.05
