"""Death's silent village: the rules a made floor keeps (`docs/Death_Village_Plan.md`), on floors made from many seeds, and that each rule's check
notices a floor that breaks it."""

import importlib
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "tools" / "models"
FLOORS = [(seed, floor) for seed in range(1, 7) for floor in (1, 2)]


@pytest.fixture(scope="module")
def vp():
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("village_plan")
    finally:
        sys.path.remove(str(MODELS))


@pytest.fixture(scope="module")
def vt(vp):
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("village_things")
    finally:
        sys.path.remove(str(MODELS))


@pytest.fixture(scope="module")
def plans(vp):
    return {key: vp.make(*key, lit=True) for key in FLOORS}


@pytest.fixture(scope="module")
def plan(plans):
    return plans[(3, 1)]


def broken(vp, plan, change):
    """The faults of a copy of the plan after `change` has been done to it."""
    import copy

    other = copy.deepcopy(plan)
    change(other)
    return vp.faults(other)


@pytest.mark.parametrize("key", FLOORS)
def test_a_made_floor_keeps_every_rule(vp, plans, key):
    assert vp.faults(plans[key]) == []


@pytest.mark.parametrize("key", FLOORS)
def test_a_floor_has_as_much_walked_ground_as_a_lava_island_and_as_many_enemies_to_the_cell_as_a_hall(vp, plans, key):
    plan = plans[key]
    walked = int((plan.cells == vp.GROUND).sum())
    assert 850 <= walked <= 1050
    assert plan.enemies() == round(walked * 0.24)
    wide, high = plan.cells.shape
    assert wide * wide + high * high <= 75 * 75


def test_the_enemies_to_a_walked_cell_are_the_games_own_number(vp):
    text = (ROOT / "game/Source/Cataclysm/Dungeon/CataclysmFloorPopulation.h").read_text(encoding="utf-8")
    found = re.search(r"EnemiesPerWalkableCell\s*=\s*([0-9.]+)f", text)
    assert found and float(found.group(1)) == vp.ENEMIES_PER_CELL


def test_the_same_seed_makes_the_same_floor_and_another_seed_another(vp, plan):
    again = vp.make(3, 1, lit=True)
    assert np.array_equal(again.cells, plan.cells) and again.graves == plan.graves and again.trees == plan.trees
    other = vp.make(4, 1, lit=True)
    assert other.cells.shape != plan.cells.shape or not np.array_equal(other.cells, plan.cells)


def test_two_floors_that_follow_each_other_never_have_the_same_outline(vp):
    for seed in range(1, 40):
        outlines = [vp.outline_of(seed, floor) for floor in range(1, 12)]
        assert all(a != b for a, b in zip(outlines, outlines[1:], strict=False))
        assert set(outlines) == set(vp.OUTLINES)


def test_one_floor_of_a_dungeon_has_the_one_lit_window(vp, plans):
    for seed in range(1, 30):
        assert 1 <= vp.lit_floor(seed, 9) <= 9
    assert len({vp.lit_floor(seed, 9) for seed in range(1, 30)}) > 3
    for plan in plans.values():
        lit = [h for h in plan.houses if h.lit]
        assert len(lit) == 1
        # ITS DOOR SIDE, WHERE THE WINDOW IS, LOOKS AT THE CAMERA, and it is the one model that has the window.
        assert abs(lit[0].turn + 90) < 20 and lit[0].form == "chimney" and not lit[0].far
    assert not any(h.lit for h in vp.make(3, 1, lit=False).houses)


def test_a_second_lit_window_is_a_fault(vp, plan):
    def light_another(other):
        next(h for h in other.houses if not h.lit).lit = True

    assert "more than one lit window" in broken(vp, plan, light_another)


@pytest.mark.parametrize("key", FLOORS)
def test_every_way_is_8_m_wide_and_no_corner_pinches_it_shut(vp, plans, key):
    cells = plans[key].cells
    assert not vp.narrow(cells).any()
    assert vp.pinches(cells) == 0


def test_a_way_one_cell_wide_and_a_pinched_corner_are_faults(vp, plan):
    def wall_off(other):
        # A ROW OF GARDEN across the whole floor, with one cell left open.
        x = other.stairs[0] - 9
        ys = np.flatnonzero(other.cells[x] == vp.GROUND)
        other.cells[x, ys[1:]] = vp.GARDEN

    found = broken(vp, plan, wall_off)
    assert any("narrower than 8 m" in line for line in found)

    def pinch(other):
        x, y = next((x, y) for x, y in np.argwhere(other.cells == vp.GROUND) if (other.cells[x - 2 : x + 3, y - 2 : y + 3] == vp.GROUND).all())
        other.cells[x, y] = other.cells[x + 1, y + 1] = vp.THING

    assert any("pinch" in line for line in broken(vp, plan, pinch))


def test_a_floor_that_is_cut_in_two_is_a_fault(vp, plan):
    def cut(other):
        other.cells[other.stairs[0] - 9, :] = vp.GARDEN

    assert any("cannot be reached" in line for line in broken(vp, plan, cut))


@pytest.mark.parametrize("key", FLOORS)
def test_every_house_can_be_walked_round_and_there_are_many_loops(vp, plans, key):
    plan = plans[key]
    round_ = vp.islands(plan.cells)
    assert round_.max() >= 6
    near = [h for h in plan.houses if not h.far]
    assert len(near) >= 6
    assert all(round_[int(h.x // vp.CELL), int(h.y // vp.CELL)] for h in near)


@pytest.mark.parametrize("key", FLOORS)
def test_no_roof_and_no_tree_hides_ground_one_walks_on(vp, plans, key):
    plan = plans[key]
    cells = plan.cells
    wide, high = cells.shape
    for house in plan.houses:
        if not house.far:
            assert not [c for c in vp.hidden(vp.roof_points(house)) if 0 <= c[0] < wide and 0 <= c[1] < high and cells[c] == vp.GROUND]
    grown = [t for t in plan.trees if t[2] >= vp.GROWN]
    assert len(grown) > 100
    for x, y, _ in grown:
        i, j = int(x // vp.CELL), int(y // vp.CELL)
        # 4 M BEFORE IT, 20 M BEHIND IT AS THE CAMERA LOOKS, 12 M TO EACH SIDE: nothing there is walked.
        assert not (cells[max(i - 1, 0) : max(i + 6, 0), max(j - 3, 0) : max(j + 4, 0)] == vp.GROUND).any()


def test_a_tree_before_walked_ground_and_a_roof_over_it_are_faults(vp, plan):
    x, y = (plan.start[0] + 2.5) * vp.CELL, (plan.start[1] + 0.5) * vp.CELL

    def plant(other):
        other.trees.append((x - 4.0, y, 1.0))

    assert any("stands before walked ground" in line for line in broken(vp, plan, plant))

    def build(other):
        other.houses.append(vp.House(x - 6.0, y, 0.0, "barn"))

    assert any("hides walked ground" in line for line in broken(vp, plan, build))


@pytest.mark.parametrize("key", FLOORS)
def test_no_ground_lies_open_wider_than_16_m_but_the_yards(vp, plans, key):
    plan = plans[key]
    assert not [1 for x, y in np.argwhere(plan.cells == vp.GROUND) if vp.open_round(plan.cells, plan.road, plan.yards, int(x), int(y))]
    yards = [y for y in plan.yards if 5 <= y[1] - y[0] <= 7 and 5 <= y[3] - y[2] <= 7]
    assert len(yards) >= 2


def test_wide_empty_ground_is_a_fault(vp, plan):
    def clear(other):
        x0, y0 = other.stairs[0] - 30, 4
        other.cells[x0 : x0 + 12, y0 : y0 + 12] = vp.GROUND

    assert any("empty ground wider than 16 m" in line for line in broken(vp, plan, clear))


@pytest.mark.parametrize("key", FLOORS)
def test_graves_stop_walking_and_the_stairs_lie_before_the_chapels_door(vp, plans, key):
    plan = plans[key]
    cells = plan.cells
    assert sum(g[2] == 1 for g in plan.graves) >= 40
    for x, y, *_ in plan.graves:
        assert cells[int(x // vp.CELL), int(y // vp.CELL)] != vp.GROUND
    # EVERY GRAVE IS A PLACE AND A STATE: none has a direction of its own, so all look where `CITY_DEGREES` says.
    assert all(len(g) == 6 for g in plan.graves)
    sx, sy = plan.stairs
    assert cells[sx, sy] == vp.GROUND and cells[sx + 1, sy] == vp.CHAPEL
    steps = vp.reached(cells, plan.start)
    assert steps[plan.stairs] >= 44 and steps[plan.stairs] * 10 >= 7 * steps.max()


def test_the_land_is_level_where_one_walks_has_dips_and_is_low_before_walked_ground(vp, plan):
    land = vp.land(plan, step=1.0)
    walked = land.kind == vp.GROUND
    assert np.abs(land.height[walked]).max() < 1e-6
    # DIPS: a hollow more than a metre deep, with water in it, and the fall past the brink.
    assert any(land.height[tuple(((np.array(h[:2]) + land.margin) / land.step).round().astype(int))] < -100 for h in plan.hollows)
    assert land.wet.max() > 0.9 and land.height.min() < -800
    # NOTHING OF THE LAND NEAR WALKED GROUND IS HIGH ENOUGH TO HIDE A CREATURE (`FCataclysmIslandTerrain::MostNearWalkedGroundCm`).
    near = vp.away_from(walked, int(vp.NEAR_M / land.step) + 2) * land.step < vp.NEAR_M
    assert land.height[near].max() <= vp.MOST_NEAR_CM == 78.0
    # GARDENS ARE NOT A PLATE.
    garden = land.height[land.kind == vp.GARDEN]
    assert garden.max() - garden.min() > 40
    # FROST MAY LIE LEAST ON THE ROAD, and the road is trodden most.
    assert land.frost[land.road > 0.9].mean() < land.frost[land.kind == vp.GARDEN].mean() - 0.3


def test_every_piece_keeps_its_number_of_triangles_and_wears_known_looks(vt):
    made = {name: make(seed) for name, (make, seed) in vt.THINGS.items()}
    for name, thing in made.items():
        assert 0 < thing.triangles() <= vt.MOST.get(name, vt.OFTEN), name
        assert set(thing) <= set(vt.LOOKS), name
    assert made["chapel"].triangles() <= 20000 and max(t.triangles() for n, t in made.items() if n.startswith("house")) <= 9000


def test_a_gravestones_face_looks_at_the_city_and_a_houses_long_side_is_its_own_x(vt, vp):
    for kind in range(3):
        at = vt.gravestone(1, kind)["plain"].whole()[0]
        assert np.ptp(at[:, 0]) < 20 < 60 < np.ptp(at[:, 1])
    for form, (_, long, walls, roof) in vp.FORMS.items():
        thing = vt.house(5, form)
        at = np.concatenate([piece.whole()[0] for piece in thing.values()])
        assert np.ptp(at[:, 0]) > long * 100 * 0.95
        assert at[:, 2].max() < (walls + roof) * 100 + 130, form


def test_a_bed_of_graves_is_level_at_its_sides_and_an_open_grave_is_deep(vt):
    for opened, deep in (((False, False), False), ((True, True), True)):
        at = vt.bed(7, opened)["ground"].whole()[0]
        rim = np.maximum(np.abs(at[:, 0]), np.abs(at[:, 1])) > 199
        assert np.abs(at[rim, 2]).max() < 1e-6
        assert (at[:, 2].min() < -150) == deep
