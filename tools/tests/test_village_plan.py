"""Death's silent village: the rules a made floor keeps (`docs/Death_Village_Plan.md`), on a floor of each of the five outlines, and that
each rule's check notices a floor that breaks it. Also its land, its pieces and the pictures its surfaces are drawn with."""

import collections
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
def vm():
    return module("village_measure")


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


#: So many of a floor's views hold something built or grown on each of the five floors of these tests; three of four are asked
VIEWS_AT_LEAST = 0.75


def on_ground(vp, plan, p):
    return bool(plan.walked[int(p[0] // vp.CELL), int(p[1] // vp.CELL)])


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
        assert 620 <= len(walked) <= 820
        assert np.hypot(*(walked.max(0) - walked.min(0) + 1)) <= 75
        assert plan.enemies() == round(len(walked) * 0.24)


def test_every_walked_cell_can_be_reached_and_a_lane_of_4_m_is_never_the_only_way(vp, plans):
    lanes = 0
    for plan in plans.values():
        steps = vp.reached(plan.cells, plan.start)
        assert not steps[plan.walked].mask.any()
        thin = vp.narrow(plan.cells)
        lanes += int(thin.sum())
        assert thin.sum() <= vp.MOST_IN_LANES * plan.walked.sum()
        # Without its lanes the ground is one piece, and every lane leads on at both its ends.
        assert vp.one_piece(plan.walked)
        for x, y in np.argwhere(thin):
            assert (plan.walked[x - 1, y] and plan.walked[x + 1, y]) or (plan.walked[x, y - 1] and plan.walked[x, y + 1])
    assert lanes >= 40


def test_the_walked_ground_is_one_open_ground_and_what_is_not_walked_are_islands_in_it(vp, plans):
    for plan in plans.values():
        assert len(plan.kinds) >= 15 and set(plan.kinds.values()) >= {"chapel", "graves", "house", "old", "wall", "fresh", "shed"}
        round_ = vp.islands(plan.cells)
        for number, kind in plan.kinds.items():
            island = plan.block == number
            # THE CHURCHYARD is the one place that is not walked round: its fields, its old rows and its wall stand against each other.
            assert not island.any() or round_[island].all() or kind in vp.CHURCHYARD, (plan.outline, number, kind)
        # More of the floor is walked than is island: the islands stand in the ground, not the ways between closed gardens.
        assert plan.walked.sum() > 1.3 * (plan.block > 0).sum()


def test_a_lane_that_is_the_only_way_is_named(vp, plans):
    plan = copy.deepcopy(plans["mound"])
    walked = np.argwhere(plan.walked)
    # A wall of islands across the whole floor, and one cell left open in it.
    x = int(np.median(walked[:, 0]))
    row = [int(y) for y in walked[walked[:, 0] == x][:, 1]]
    door = next(y for y in row if plan.walked[x - 1, y] and plan.walked[x + 1, y] and plan.walked[x - 2, y] and plan.walked[x + 2, y])
    for y in row:
        if y != door:
            plan.cells[x, y] = vp.GARDEN
    assert any("is the only way" in fault for fault in vp.faults(plan))


def test_a_house_hides_no_walked_ground_and_keeps_4_m_of_low_things_behind_it(vp, plans):
    assert vp.BACK == 4.0
    for plan in plans.values():
        assert vp.LEAST_HOUSES <= len(plan.houses) <= vp.MOST_HOUSES
        assert sum(not h.edge for h in plan.houses) >= vp.LEAST_ISLAND_HOUSES
        for house in plan.houses:
            assert not any(plan.walked[c] for c in vp.hidden(vp.roof_points(house)))
            if not house.edge:
                # An island's house turns its door to the camera, a little aside, or its gable to the way; nobody walks within 4 m behind it.
                assert vp.TURNED[0] <= abs(house.turn) <= vp.TURNED[1] or abs(abs(house.turn) - 90) <= vp.GABLE_TURNED
                assert not any(on_ground(vp, plan, p) for p in vp.behind(house))


def test_a_house_whose_roof_hides_walked_ground_is_named(vp, plans):
    plan = copy.deepcopy(plans["end"])
    house = next(h for h in plan.houses if not h.edge)
    cell = next(c for c in map(tuple, np.argwhere(plan.walked)) if plan.walked[c[0] - 1, c[1]] and plan.walked[c[0] - 2, c[1]])
    house.x, house.y, house.turn = (cell[0] - 0.4) * vp.CELL, (cell[1] + 0.5) * vp.CELL, 5.0
    assert any("hides walked ground" in fault for fault in vp.faults(plan))


def test_no_two_houses_of_one_make_stand_within_30_m_and_the_forms_are_mixed(vp, plans):
    assert vp.SAME_HOUSE_APART == 30.0
    for plan in plans.values():
        for k, a in enumerate(plan.houses):
            assert not any((a.form, a.make) == (b.form, b.make) and np.hypot(a.x - b.x, a.y - b.y) < 30 for b in plan.houses[k + 1 :])
        assert len({h.form for h in plan.houses}) >= 4
        # NEVER ONE GRID: no two houses of an island are turned alike.
        turns = [h.turn for h in plan.houses if not h.edge]
        assert len(set(turns)) == len(turns) and np.std(turns) > 8


def test_one_window_is_lit_on_the_floor_that_has_it_and_none_on_the_others(vp, plans):
    for plan in plans.values():
        assert sum(h.lit for h in plan.houses) <= 1
        assert [h.name for h in plan.houses if h.lit] in ([], ["house_chimney_1"])
    assert sum(sum(h.lit for h in plan.houses) for plan in plans.values()) >= 3
    assert sum(h.lit for h in vp.make(1, 1, False, "end").houses) == 0
    assert all(1 <= vp.lit_floor(seed, 6) <= 6 for seed in range(30))


def test_one_churchyard_holds_the_chapel_and_its_graves_in_rows_behind_a_wall_with_a_gate(vp, pieces, plans):
    assert (vp.FIELDS, vp.GROUP, vp.CHURCH_GRAVES, vp.CHURCHYARD) == ((4, 5), (8, 16), (45, 70), ("chapel", "graves", "old", "wall"))
    assert (vp.OLD_GRAVES, vp.OLD_LEFT_OUT) == ((60, 300), 0.15) and not hasattr(vp, "OLD_BORDERS")
    vs = module("village_scenes")
    for plan in plans.values():
        x0, x1, y0, y1 = plan.church

        def within(p, x0=x0, x1=x1, y0=y0, y1=y1):
            return x0 <= p[0] // vp.CELL <= x1 and y0 <= p[1] // vp.CELL <= y1

        assert within(plan.chapel[:2])
        fields = [number for number, kind in plan.kinds.items() if kind == "graves"]
        assert vp.FIELDS[0] <= len(fields) <= vp.FIELDS[1] and list(plan.kinds.values()).count("fresh") == 1
        for number, kind in plan.kinds.items():
            cells = np.argwhere(plan.block == number)
            inside = (cells[:, 0] >= x0) & (cells[:, 0] <= x1) & (cells[:, 1] >= y0) & (cells[:, 1] <= y1)
            # ITS FIELDS, ITS OLD ROWS AND ITS WALL lie in it, and nothing else does: no house, no shed, no pond.
            assert inside.all() if kind in vp.CHURCHYARD else not inside.any(), (plan.outline, kind)
        for number in fields:
            mine = [g for g in plan.graves if plan.block[int(g[0] // vp.CELL), int(g[1] // vp.CELL)] == number]
            assert vp.GROUP[0] <= len(mine) <= vp.GROUP[1], (plan.outline, len(mine))
            # MOST WERE DUG UP ...
            assert sum(g[2] for g in mine) >= 0.6 * len(mine)
            # ... AND THEY LIE IN ROWS: every bed in a rank of three at the least, 2.5 m from the next in it.
            beds = np.array([np.array(g[:2]) - (0 if g[2] else vp.STONE) for g in mine])
            for rank in np.unique(np.round(beds[:, 0])):
                across = np.sort(beds[np.round(beds[:, 0]) == rank, 1])
                assert len(across) >= 3 and np.allclose(np.diff(across) % 2.5, 0, atol=0.01) and np.diff(across).min() >= 2.5, (plan.outline, across)
        # 45 TO 70 GRAVES in its fields, most of them dug up. THE REST OF THE YARD IS ITS OLD ROWS, more graves than the fields hold.
        graves = [g for g in plan.graves if within(g)]
        kinds = [plan.kinds.get(int(plan.block[int(g[0] // vp.CELL), int(g[1] // vp.CELL)])) for g in graves]
        dug = [g for g, kind in zip(graves, kinds, strict=True) if kind == "graves"]
        old = np.array([g[:2] for g, kind in zip(graves, kinds, strict=True) if kind == "old"])
        assert vp.CHURCH_GRAVES[0] <= len(dug) <= vp.CHURCH_GRAVES[1] and sum(g[2] for g in dug) > len(dug) / 2, (plan.outline, len(dug))
        assert vp.OLD_GRAVES[0] <= len(old) <= vp.OLD_GRAVES[1] and len(old) > len(dug), (plan.outline, len(old))
        # IN SLIGHTLY IRREGULAR ROWS: an old stone stands within 0.8 m of its row's line, which is the middle of its cells up the
        # screen, and its next stands 2 m from it across the screen.
        assert (np.abs(old[:, 0] % vp.CELL - vp.CELL / 2) < 0.8).all() and np.std(old[:, 0] % vp.CELL) > 0.1
        apart = np.linalg.norm(old[:, None] - old[None], axis=2) + 1e9 * np.eye(len(old))
        assert apart.min() >= 1.0 and np.median(apart.min(1)) == pytest.approx(2.0, abs=0.5), (plan.outline, np.median(apart.min(1)))
        # NO HEDGE ROWS AND NO PIECES OF FENCE between its fields: they read as vegetable beds. A thorn stands only where a cell at
        # the court has no room for a grave.
        between = [t.name for t in plan.things if t.scene < 0 and x0 < t.x // vp.CELL < x1 and y0 < t.y // vp.CELL < y1 and vp.family(t.name) in ("fence", "wall", "hedge")]
        assert not [name for name in between if vp.family(name) != "hedge"] and len(between) <= 4, (plan.outline, between)
        # THE WALL runs round it: a piece on every cell of it, of the three makes; THE GATE is open where the road meets it.
        ring = np.argwhere(np.isin(plan.block, [number for number, kind in plan.kinds.items() if kind == "wall"]))
        wall = {(int(t.x // vp.CELL), int(t.y // vp.CELL)) for t in plan.things if t.name in vp.CHURCH_WALLS}
        assert len(ring) >= 40 and {tuple(int(v) for v in c) for c in ring} == wall
        assert len(plan.gate) == 2 and all(plan.walked[tuple(c)] and (c[0] in (x0, x1) or c[1] in (y0, y1)) for c in plan.gate)
        assert {(int(q[0] // vp.CELL), int(q[1] // vp.CELL)) for q in plan.road} & {tuple(int(v) for v in c) for c in plan.gate}
        # ONE FIELD OF FRESH GRAVES outside the wall and beside it: 8 to 12 m from it, as near as an island stands to the next.
        fresh = np.argwhere(plan.block == next(number for number, kind in plan.kinds.items() if kind == "fresh"))
        assert 2 <= np.maximum.reduce([x0 - fresh[:, 0], fresh[:, 0] - x1, y0 - fresh[:, 1], fresh[:, 1] - y1]).min() <= 3
        # NO OTHER FIELD OF GRAVES: at a house or by the road three scenes of three graves at the most.
        single = [vs.BY_NAME[name] for name, *_ in plan.scenes if vs.BY_NAME[name].kind == "graves" and vs.BY_NAME[name].at != "island"]
        assert len(single) <= vp.MOST_SINGLE == 3 and all(len(scene.graves) <= vp.SINGLE == 3 for scene in single)
        assert len(plan.graves) - len(graves) <= 9 + 3 * 3
        for x, y, opened, *_ in plan.graves:
            assert not (opened and on_ground(vp, plan, (x, y)))
    # THE WALL IS LOW: 0.9 to 1.2 m where it stands, and one make has fallen in to its foot in places.
    high = [pieces.piece(name).box()[1][2] for name in vp.CHURCH_WALLS]
    assert all(90 <= h <= 120 for h in high[:2]) and 30 <= high[2] <= 120
    # A churchyard without its gate, and one with a house in it, are named.
    shut = copy.deepcopy(plans["end"])
    shut.gate = ()
    assert any("churchyard" in fault and "gate" in fault for fault in vp.faults(shut))


def test_houses_stand_in_groups_and_two_at_the_most_stand_alone(vp, plans):
    assert (vp.GROUPS_OF_HOUSES, vp.GROUP_HOUSES, vp.GROUP_REACH, vp.EDGE_ROW) == ((2, 4), (3, 6), 26.0, (2, 5))
    for plan in plans.values():
        groups = [[h for h in plan.houses if h.group == k] for k in range(len(plan.groups))]
        assert vp.GROUPS_OF_HOUSES[0] <= len(groups) <= vp.GROUPS_OF_HOUSES[1]
        assert all(vp.GROUP_HOUSES[0] <= len(group) <= vp.GROUP_HOUSES[1] for group in groups), (plan.outline, [len(g) for g in groups])
        assert sum(h.group < 0 and not h.edge for h in plan.houses) <= 2
        for (x, y, court), group in zip(plan.groups, groups, strict=True):
            # ROUND ITS MIDDLE: every house of a group within 26 m of it, and 3 m and more from the next house's wall.
            assert all(np.hypot(h.x - x, h.y - y) <= vp.GROUP_REACH + 6.0 for h in group), plan.outline
            # ITS COURT, where it has one, is walked.
            assert court is None or plan.walked[court[0] : court[1], court[2] : court[3]].all()
        # THE ROAD RUNS THROUGH OR PAST EVERY GROUP, or a side track of it leads there: within 16 m of the group's middle.
        ways = np.vstack([plan.road, *plan.tracks])
        assert all(np.hypot(ways[:, 0] - x, ways[:, 1] - y).min() < 16.0 for x, y, _ in plan.groups), plan.outline
    # A group of two is named.
    plan = copy.deepcopy(plans["end"])
    lost = next(h for h in plan.houses if h.group == 0)
    lost.group = -1
    for h in plan.houses:
        if h.group == 0 and sum(k.group == 0 for k in plan.houses) > 2:
            h.group = -1
    assert any("groups of" in fault for fault in vp.faults(plan))


def test_what_stands_on_the_walked_ground_can_be_passed_on_one_side_at_least(vp, plans):
    assert (vp.FREE_BESIDE, vp.ROUND_APART, vp.THIN_APART, vp.THIN, vp.SCENES_APART, vp.SAME_SCENE_APART, vp.SAME_VARIANT_APART) == (2.5, 8.0, 6.0, ("tree",), 8.0, 16.0, 45.0)
    vs = module("village_scenes")
    for plan in plans.values():
        fine = np.repeat(np.repeat(plan.walked, vp.FINE, 0), vp.FINE, 1)
        thin = np.repeat(np.repeat(vp.narrow(plan.cells), vp.FINE, 0), vp.FINE, 1)
        # FEWER THINGS TO GO ROUND than when they were strewn (step B7): 28 to 50 a floor, where there were 60 and more.
        assert 28 <= len(plan.obstacles) <= 50 and len({o.what for o in plan.obstacles}) >= 6
        # A VILLAGE has two wells and one gallows.
        count = {what: sum(o.what == what for o in plan.obstacles) for what in ("well", "gallows")}
        assert count["well"] <= vp.WELLS_MADE == 2 and count["gallows"] == sum(t.name == "gallows" for t in plan.things) <= 1
        assert 2 <= sum(vs.BY_NAME[name].at == "road" for name, *_ in plan.scenes) <= vp.CARTS_MADE == 5
        # 55 TO 75 SCENES A FLOOR, and the coil of rope lies in four of them at the most.
        assert vp.SCENES_A_FLOOR == (55, 75) and 55 <= len(plan.scenes) <= 75
        assert sum(vp.family(t.name) == "rope" for t in plan.things) <= vp.MOST_ROPES == 4
        # NOTHING COMES BACK IN ONE WALK: the same scene stands three times a floor at the most, a long table in the open twice, a
        # place of bones once; and a floor uses most of the variants there are.
        often = collections.Counter(name for name, *_ in plan.scenes)
        assert vp.MOST_SAME == 3 and all(n <= min(vp.MOST_SAME, vs.BY_NAME[name].most) for name, n in often.items()), (plan.outline, often)
        assert len(often) >= 40 and all(vs.BY_NAME[name].most == 2 for name in ("table_wake", "table_in_the_open")) and all(s.most == 1 for s in vs.BY_KIND["bones"])
        # FIVE PLACES OF BONES a floor at the most, where it had eight stacks in 22 scenes: one before a house, the others in the open,
        # each another form; and not only straight walls: two of them at the most, and two and more of the four other forms.
        bones = [name for name, *_ in plan.scenes if vs.BY_NAME[name].kind == "bones"]
        assert 2 <= len(bones) <= vp.MOST_BONES == 5 and len(set(bones)) == len(bones) and sum(vs.BY_NAME[name].at == "front" for name in bones) <= 1, (plan.outline, bones)
        stacks = [t.name for t in plan.things if t.name.startswith("bones_")]
        assert len(stacks) == len(bones) and sum(name in vp.BONES for name in stacks) <= 2 and len(set(stacks) - set(vp.BONES)) >= min(2, len(stacks) - 1), (plan.outline, stacks)
        for o in plan.obstacles:
            assert vp.free_side(fine, o, plan.obstacles), (plan.outline, o)
            # Never in a lane: 4 m leave no 2.5 m beside anything.
            assert not thin[int(o.x), int(o.y)], (plan.outline, o)
        places = np.array([(o.x, o.y) for o in plan.obstacles])
        apart = np.linalg.norm(places[:, None] - places[None], axis=2) + 1e9 * np.eye(len(places))
        assert apart.min() >= vp.THIN_APART
        # Two scenes keep 8 m from each other, middle to middle, and 2.5 m between their boxes; two of one kind keep 16 m, and the same
        # scene, wherever it stands, comes again 45 m away at the nearest: two views and more lie between.
        for k, a in enumerate(plan.scenes):
            assert all(a[0] != b[0] or np.hypot(a[1] - b[1], a[2] - b[2]) >= vp.SAME_VARIANT_APART for b in plan.scenes[k + 1 :]), (plan.outline, a)
        scenes = [k for k, o in enumerate(plan.obstacles) if o.what not in vp.THIN]
        assert apart[np.ix_(scenes, scenes)].min() >= vp.SCENES_APART
        for k in scenes:
            for j in scenes:
                if j > k and apart[k, j] < 14:
                    assert vp.between(plan.obstacles[k], plan.obstacles[j]) >= vp.FREE_BESIDE
                assert j == k or plan.obstacles[k].what != plan.obstacles[j].what or apart[k, j] >= vp.SAME_SCENE_APART
        # LONE TREES ARE FEW: at the road and in a group's yard eight, on the green eight.
        assert len(plan.obstacles) - len(scenes) <= vp.MOST_LONE == vp.ROAD_TREES + vp.GREEN_TREES == 8
        # Nothing else stands there: a thing that does not lie flat, a gravestone or a tree on walked ground is in an obstacle's box.
        stands = [(t.x, t.y) for t in plan.things if t.kind != "flat"] + [g[:2] for g in plan.graves] + [t[:2] for t in plan.trees]
        for p in stands:
            assert not on_ground(vp, plan, p) or any(vp.in_box(o, np.array(p), 0.5) for o in plan.obstacles), (plan.outline, p)


def test_a_place_for_a_fight_is_open_in_its_middle_and_holds_two_small_scenes_at_its_rim_at_most(vp, plans):
    vs = module("village_scenes")
    assert (vp.SMALL_SCENE, vp.RIM, vp.RIM_SCENES) == ((5.4, 1.9), 4.0, 2)
    at_rims = 0
    for plan in plans.values():
        for yard in plan.yards:
            x0, x1, y0, y1 = (v * vp.CELL for v in yard)
            # 20 to 28 m; the court before the chapel's door is 20 m deep and as wide as the chapel's own ground, 16 to 32 m.
            court = yard == plan.yards[0]
            assert 20 - 4 * court <= x1 - x0 <= 28 + 4 * court and 20 - 4 * court <= y1 - y0 <= 28 + 4 * court and max(x1 - x0, y1 - y0) >= 20
            inside = [o for o in plan.obstacles if vp.in_place(o, yard)]
            # NOTHING in its middle: what touches the place lies wholly in its outer 4 m, and is small.
            assert len(inside) <= vp.RIM_SCENES and not any(vp.in_place(o, yard, vp.RIM) for o in plan.obstacles), (plan.outline, yard)
            for o in inside:
                corners = vp.set_down(o.x, o.y, o.turn, vp.outline(*o.box, 0.5))
                assert (np.minimum.reduce([corners[:, 0] - x0, x1 - corners[:, 0], corners[:, 1] - y0, y1 - corners[:, 1]]) <= vp.RIM + 1e-6).all(), (plan.outline, o)
                assert o.box[1] - o.box[0] <= vp.SMALL_SCENE[0] and o.box[2] <= vp.SMALL_SCENE[1], (plan.outline, o)
            at_rims += len(inside)
        assert 2 <= len(plan.yards) <= 4
    # ... and they do stand there: on five floors, nine and more.
    assert at_rims >= 9
    assert sum(vp.is_small(s) for s in vs.SCENES if s.at == "ground") >= 12
    # A scene set down in the middle of a place is named.
    plan = copy.deepcopy(plans["end"])
    x0, x1, y0, y1 = plan.yards[1]
    moved = next(o for o in plan.obstacles if o.what == "cart")
    moved.x, moved.y = (x0 + x1) / 2 * vp.CELL, (y0 + y1) / 2 * vp.CELL
    assert any("open place at cells" in fault and "is not open" in fault for fault in vp.faults(plan))


def test_something_set_down_where_nobody_can_pass_it_is_named(vp, plans):
    plan = copy.deepcopy(plans["side"])
    thin = np.argwhere(vp.narrow(plan.cells))
    moved = plan.obstacles[0]
    moved.x, moved.y = (thin[0] + 0.5) * vp.CELL
    assert any("stands in a lane of 4 m" in fault for fault in vp.faults(plan))
    # ... and where another thing takes the side on which it is passed.
    plan = copy.deepcopy(plans["side"])
    a = max(plan.obstacles, key=lambda o: o.box[1] - o.box[0])
    for side, other in zip((-1, 1), [o for o in plan.obstacles if o is not a][:2], strict=True):
        other.x, other.y = vp.set_down(a.x, a.y, a.turn, np.array((0.0, side * (a.box[2] + 1.4))))
    assert any("free on neither side" in fault for fault in vp.faults(plan))


def test_a_scene_is_set_down_whole_and_nothing_that_people_left_lies_outside_one(vp, pieces, plans):
    vs = module("village_scenes")
    assert vs.KINDS == ("graves", "fresh", "yard", "table", "bones", "cart", "well", "steps", "burnt", "gallows", "lot")
    # EVERY KIND is composed in two variants at the least, and every piece a scene names is in the catalogue.
    assert all(len(vs.BY_KIND[kind]) >= 2 for kind in vs.KINDS if kind != "fresh") and len(vs.BY_KIND["fresh"]) == 1 and len({s.name for s in vs.SCENES}) == len(vs.SCENES)
    # EVERY KIND THAT STANDS IN THE OPEN has four variants there at the least, bones and the trestles of the coffin makers five; so
    # have the lots behind the houses and what stands before a door.
    in_the_open = collections.Counter(s.kind for s in vs.SCENES if s.at in ("ground", "road"))
    assert set(in_the_open) == {"graves", "yard", "table", "bones", "cart", "well", "gallows"} and min(in_the_open.values()) >= 4
    assert in_the_open["bones"] >= 5 and in_the_open["yard"] >= 5 and all(s.name.startswith("trestles") for s in vs.BY_KIND["yard"] if s.at == "ground")
    assert sum(s.at == "back" for s in vs.SCENES) >= 4 and sum(s.at == "front" for s in vs.SCENES) >= 9
    # Bones are not only straight walls: a heap, a fallen stack, one under a cloth, one with a half-built row of skulls.
    assert {"bones_heap", "bones_fallen", "bones_covered", "bones_skulls"} <= {name for s in vs.BY_KIND["bones"] for name, *_ in s.things}
    assert {t[0] for s in vs.SCENES for t in s.things} - {"bones?", "loose?"} <= set(pieces.CATALOGUE)
    for scene in vs.SCENES:
        a0, a1, b0, b1 = scene.box
        # A place of people, not a strewn field: nothing of it lies outside its own ground, and its ground is 4 to 21 m long.
        assert all(a0 <= a <= a1 and b0 <= b <= b1 for _, a, b, *_ in scene.things), scene.name
        assert all(a0 <= a <= a1 and b0 <= b <= b1 for a, b, _ in scene.graves) and all(what in vs.MARKS for what, *_ in scene.marks), scene.name
        assert 4.0 <= max(a1 - a0, b1 - b0) <= 21.0 and len(scene.things) + len(scene.graves) >= 5, scene.name
        if scene.at in ("ground", "road"):
            # What stands in a scene on the walked ground stands in the one box that is gone round; what lies flat may lie round it.
            x0, x1, half = scene.solid
            assert all(x0 - 0.5 <= a <= x1 + 0.5 and abs(b) <= half + 0.5 for _, a, b, _, kind, _ in scene.things if kind != "flat"), scene.name
        for name, *_, kind, _ in scene.things:
            if kind == "flat" and name not in ("loose?",):
                assert pieces.piece(name).box()[1][2] <= 25.0, (scene.name, name)
    # What lies flat in a scene is light: 1,400 triangles at the most (the shavings), and so are the marks on the ways.
    for name in sorted({name for scene in vs.SCENES for name, *_, kind, _ in scene.things if kind == "flat"} - {"loose?"}) + list(vp.LOOSE + vp.PRINTS):
        assert pieces.piece(name).box()[1][2] <= 25.0 and pieces.piece(name).triangles() <= 1400, (name, pieces.piece(name).triangles())
    for plan in plans.values():
        kinds = [vs.BY_NAME[name].kind for name, *_ in plan.scenes]
        assert set(vs.KINDS) - {"burnt", "gallows", "well"} <= set(kinds) and kinds.count("fresh") == 1 and kinds.count("burnt") <= 1 and kinds.count("gallows") <= 1 and kinds.count("steps") == 1
        assert {mirror for *_, mirror in plan.scenes} == {True, False}
        for kind in ("graves", "table", "bones", "cart", "lot"):
            assert len({name for name, *_ in plan.scenes if vs.BY_NAME[name].kind == kind}) >= 2, (plan.outline, kind)
        for number, (name, x, y, turn, mirror) in enumerate(plan.scenes):
            scene, mine = vs.BY_NAME[name], [t for t in plan.things if t.scene == number]
            composed = vs.things_of(scene, mirror)
            # WHOLE: each of its things lies where the scene has it, turned and mirrored with the scene, a hand's breadth off at the most.
            far, askew = 2 * vp.HAND[0] + 1e-6, 2 * vp.HAND[1] + 1e-6
            for thing in mine:
                at = [vp.set_down(x, y, turn, np.array((a, b))) for _, a, b, own, kind, _ in composed if kind == thing.kind and abs((turn + own - thing.turn + 180) % 360 - 180) <= askew]
                assert any(np.abs(q - (thing.x, thing.y)).max() <= far for q in at), (plan.outline, name, thing)
            if scene.at in ("ground", "road", "island", "edge"):
                # ... and none of them is missing, but a stack of bones or loose bones of which no make was left.
                # ... or a coil of rope, of which a floor has four.
                assert len(mine) >= sum(piece not in ("bones?", "loose?") and vp.family(piece) != "rope" for piece, *_ in composed), (plan.outline, name)
            else:
                # Before a short house a short front: what would stand past its island is left out, never moved.
                assert len(mine) >= 3, (plan.outline, name, len(mine))
        # NOTHING THAT PEOPLE LEFT LIES OUTSIDE A SCENE: what belongs to none is a line of fence, wall or thorn, the bell, the two
        # candles, and the feet of the dead on the ways.
        assert {vp.family(t.name) for t in plan.things if t.scene < 0} <= set(vp.LONE) == {"fence", "wall", "hedge", "bell", "candles", "prints"}
        # THE WAYS: bare feet went only from a place of work to the road. No furrow of a dragged coffin: it lay as a narrow brown ribbon.
        assert vp.WORK == ("yard", "graves", "fresh", "well") and 6 <= len(plan.ways) <= sum(vs.BY_NAME[name].kind in vp.WORK for name, *_ in plan.scenes)
        work = np.array([(x, y) for name, x, y, *_ in plan.scenes if vs.BY_NAME[name].kind in vp.WORK])
        for what, line in plan.ways:
            assert what == "feet" and np.hypot(*(work - line[0]).T).min() < 14.0, (plan.outline, line[0])
        marks = [t for t in plan.things if vp.family(t.name) == "prints"]
        assert len(marks) >= 40 and all(t.kind == "flat" and on_ground(vp, plan, (t.x, t.y)) for t in marks)
        assert not any(vp.in_box(o, np.array([(t.x, t.y) for t in marks])).any() for o in plan.obstacles)
        # A PIECE OF DRY WALL NEVER STANDS ALONE: each that belongs to no scene has another within a piece's length and a half, in
        # line with it or round the corner of its yard (the churchyard's own wall is one line, with its gate in it).
        walls = [t for t in plan.things if vp.family(t.name) == "wall"]
        at_ = np.array([(t.x, t.y) for t in walls])
        apart = (np.linalg.norm(at_[:, None] - at_[None], axis=2) + 1e9 * np.eye(len(walls))).min(1)
        assert vp.WALL_NEXT == 6.6 and max(far for t, far in zip(walls, apart, strict=True) if t.scene < 0 and t.name in vp.WALLS) <= vp.WALL_NEXT, plan.outline


def test_a_scene_that_stands_too_often_or_too_near_itself_is_named(vp, plans):
    vs = module("village_scenes")
    plan = copy.deepcopy(plans["end"])
    assert vp.faults(plan) == []
    # A FOURTH of a scene that may stand three times, far from the others.
    name, n = next((name, n) for name, n in collections.Counter(n for n, *_ in plan.scenes).items() if vs.BY_NAME[name].at == "ground" and vs.BY_NAME[name].most >= 3)
    plan.scenes += [(name, 4.0, 4.0 + 50.0 * k, 0.0, False) for k in range(4 - n)]
    assert any(f"the scene {name} stands 4 times" in fault for fault in vp.faults(plan))
    # THE SAME SCENE 20 m from itself.
    plan = copy.deepcopy(plans["end"])
    k = next(k for k, (n, *_) in enumerate(plan.scenes) if vs.BY_NAME[n].at == "ground" and vs.BY_NAME[n].kind == "cart")
    other = next(j for j, (n, *_) in enumerate(plan.scenes) if j != k and vs.BY_NAME[n].kind == "cart" and vs.BY_NAME[n].at == "ground" and n != plan.scenes[k][0])
    plan.scenes[other] = (plan.scenes[k][0], plan.scenes[k][1] + 20.0, plan.scenes[k][2], *plan.scenes[other][3:])
    assert any("stands again 20 m from it; 45 m are kept" in fault for fault in vp.faults(plan))
    # A SIXTH place of bones.
    plan = copy.deepcopy(plans["end"])
    bones = sum(vs.BY_NAME[n].kind == "bones" for n, *_ in plan.scenes)
    assert 4 <= bones <= vp.MOST_BONES == 5
    plan.scenes += [("bones_thrown", 4.0, 4.0 + 50.0 * k, 0.0, False) for k in range(6 - bones)]
    assert any("6 scenes of bones, not 5 at the most" in fault for fault in vp.faults(plan))


def test_a_thing_strewn_outside_its_scene_and_a_thing_of_no_scene_are_named(vp, plans):
    plan = copy.deepcopy(plans["end"])
    moved = next(t for t in plan.things if t.scene >= 0 and t.name.startswith("coffin"))
    moved.x += 9.0
    assert any("lies outside its scene" in fault for fault in vp.faults(plan))
    plan = copy.deepcopy(plans["end"])
    next(t for t in plan.things if t.scene >= 0 and t.name.startswith("coffin")).scene = -1
    assert any("belongs to no scene" in fault for fault in vp.faults(plan))


def test_grown_dead_trees_stand_round_the_village_in_the_churchyard_and_on_the_green(vp, pieces, plans):
    # The moon of this world stands 38 degrees over the horizon: a metre of height throws 1.28 m of shadow.
    assert vp.SHADOW == pytest.approx((-1.137, 0.589), abs=0.01) and np.hypot(*vp.SHADOW) == pytest.approx(1 / np.tan(np.radians(38)), abs=0.01)
    assert (vp.GROWN, vp.GROWN_TREE, vp.CHURCH_TREES, vp.MOST_IN_VIEW, vp.UNDERGROWTH, vp.GROWN_APART, vp.BELT_APART) == ((110, 200), (0.84, 0.92), (1, 2), 2, 0.6, 9.0, 5.5)
    assert vp.BEHIND_RIM == (5.0, 17.0) and (vp.ROAD_TREES, vp.GREEN_TREES) == (4, 4)
    for plan in plans.values():
        grown = np.array([tree[:2] for tree in plan.trees if tree[3] >= vp.TREES])
        # 110 TO 200 A FLOOR, 5.5 m and more from each other; one or two of them in the churchyard.
        assert vp.GROWN[0] <= len(grown) <= vp.GROWN[1] and all(vp.GROWN_TREE[0] <= tree[2] <= vp.GROWN_TREE[1] for tree in plan.trees if tree[3] >= vp.TREES)
        x0, x1, y0, y1 = plan.church
        assert 1 <= sum(x0 <= x // vp.CELL <= x1 and y0 <= y // vp.CELL <= y1 for x, y in grown) <= 2
        apart = np.linalg.norm(grown[:, None] - grown[None], axis=2) + 1e9 * np.eye(len(grown))
        assert apart.min() >= vp.BELT_APART - 0.01
        # A BELT BEHIND THE RIM, two to three deep: nearly all of them stand outside the village, and few inside it.
        outside = [not plan.walked[int(x // vp.CELL), int(y // vp.CELL)] and not plan.block[int(x // vp.CELL), int(y // vp.CELL)] for x, y in grown]
        assert sum(outside) >= 0.85 * len(grown) and len(grown) - sum(outside) <= 16
        # THE FLOOR'S EDGE IS NEVER SEEN AS A LINE: from every place of the rim's far side a tree of the belt, or a house of the
        # rim, stands within 9 m, and for most of them three trees within 12 m.
        belt = grown[np.array(outside)]
        rows = np.array([(h.x, h.y) for h in plan.houses if h.edge])
        floor = plan.walked | (plan.block > 0)
        rim = (np.argwhere(vp.grown(floor, 2) & ~vp.grown(floor, 1)) + 0.5) * vp.CELL
        near, house = np.linalg.norm(rim[:, None] - belt[None], axis=2), np.linalg.norm(rim[:, None] - rows[None], axis=2).min(1)
        assert ((near.min(1) <= 9.0) | (house <= 12.0)).mean() >= 0.97 and ((near <= 12.0).sum(1) >= 3).mean() >= 0.7, (plan.outline, ((near.min(1) <= 9.0) | (house <= 12.0)).mean(), ((near <= 12.0).sum(1) >= 3).mean())
        # THE THIN ONES stand only in the wood, and as undergrowth beside a grown one.
        thin = [tree for tree in plan.trees if tree[3] < vp.TREES]
        assert plan.outline == "wood" or all(tree[2] <= vp.UNDERGROWTH and np.hypot(*(grown - tree[:2]).T).min() <= 4.6 for tree in thin), plan.outline
        assert plan.outline != "wood" or len(thin) >= 100
        # A CROWN DOES NOT HIDE A FIGHT: no view from an open place holds more than two grown trees, their trunks 4 m round it counted.
        players = np.array([((x + 0.5) * vp.CELL, (y + 0.5) * vp.CELL) for a0, a1, b0, b1 in plan.yards for x in range(a0, a1) for y in range(b0, b1)])
        assert vp.near_picture(players, grown).sum(1).max() <= vp.MOST_IN_VIEW
        for o in plan.obstacles:
            if o.what == "tree":
                assert on_ground(vp, plan, np.array((o.x, o.y)) + 0.9 * vp.CROWN[0] * np.array(vp.SHADOW))
        # NEVER BETWEEN THE CAMERA AND A SCENE: on a house's island a tree stands behind the far wall.
        for x, y, *_ in plan.trees:
            number = int(plan.block[int(x // vp.CELL), int(y // vp.CELL)])
            if plan.kinds.get(number) == "house":
                house = min((h for h in plan.houses if not h.edge), key=lambda h: np.hypot(h.x - x, h.y - y))
                assert vp.own_of(house.x, house.y, house.turn, np.array((x, y)))[1] > vp.FORMS[house.form][0] / 2, (plan.outline, x, y)
    # A floor with three grown trees in one view of an open place, and one with a thin tree in the open, are named.
    plan = copy.deepcopy(plans["end"])
    a0, a1, b0, b1 = plan.yards[1]
    plan.trees += [((a0 + 0.5) * vp.CELL + 2.0 * k, (b0 + 0.5) * vp.CELL, 0.8, vp.TREES) for k in range(3)]
    plan.trees.append((40.0, 40.0, 1.0, 0))
    told = vp.faults(plan)
    assert any("a view from an open place holds" in fault for fault in told) and any("thin trees" in fault for fault in told)

    def thick(name):
        corners, faces = pieces.piece(name).meshes["bark"][:2]
        cut = []
        for a, b in ((0, 1), (1, 2), (2, 3), (3, 0)):
            p, q = corners[faces[:, a]], corners[faces[:, b]]
            across = (p[:, 2] - 130.0) * (q[:, 2] - 130.0) < 0
            cut.append(p[across, :2] + ((130.0 - p[across, 2]) / (q[across, 2] - p[across, 2]))[:, None] * (q[across, :2] - p[across, :2]))
        cut = np.vstack(cut)
        cut = cut[np.hypot(*cut.T) < 90.0]
        return 2 * float(np.hypot(*(cut - cut.mean(0)).T).mean())

    # A GROWN TREE, December's: its trunk 45 to 80 cm thick at a man's breast, forked low, 8 to 12 m high with the sizes it is set
    # down at, a dense bare crown, under 2,400 triangles and a fourth of that from afar.
    for k in range(vp.TREES + 1, 2 * vp.TREES + 1):
        piece = pieces.piece(f"tree_{k}")
        assert 45 <= thick(f"tree_{k}") * vp.GROWN_TREE[0] and thick(f"tree_{k}") * vp.GROWN_TREE[1] <= 80, (k, thick(f"tree_{k}"))
        assert 800 <= piece.box()[1][2] * vp.GROWN_TREE[0] and piece.box()[1][2] * vp.GROWN_TREE[1] <= 1200, (k, piece.box()[1][2])
        assert 2000 <= piece.triangles() <= 2400 and pieces.piece(f"tree_far_{k}").triangles() <= 600
        assert piece.triangles() >= 1.9 * pieces.piece(f"tree_{k - vp.TREES}").triangles()
        # NO BOUGH HANGS DOWN to where one walks: 2 m and more from the trunk nothing of it is lower than 1.9 m at its smallest size.
        corners = piece.meshes["bark"][0]
        assert corners[np.hypot(corners[:, 0], corners[:, 1]) > 200.0, 2].min() * vp.GROWN_TREE[0] >= 190.0, (k, corners[np.hypot(corners[:, 0], corners[:, 1]) > 200.0, 2].min())
    # A THIN ONE, of the wood: 30 to 44 cm thick, roots at its foot; under 1,000 triangles.
    for name in [f"tree_{k}" for k in range(1, vp.TREES + 1)]:
        assert 30 <= thick(name) <= 44, (name, thick(name))
    corners = pieces.piece("tree_1").meshes["bark"][0]
    foot = corners[corners[:, 2] < 12]
    assert np.hypot(foot[:, 0], foot[:, 1]).max() > 2.5 * pieces.THICK and pieces.piece("tree_1").triangles() <= 1000


def test_three_of_four_views_hold_something_built_or_grown_and_the_others_are_named(vp, plans, monkeypatch):
    assert (vp.GOOD_PART, vp.GOOD_THINGS, vp.VIEWS_BUILT) == (0.5, 6, 3 / 4)
    for name, plan in plans.items():
        players, good = vp.built_views(plan)
        scenes = vp.scene_views(plan)[1]
        assert len(good) == plan.walked.sum() and (good | ~scenes).all()
        # THREE OF FOUR hold a house, a wall, a fence, a hedge, a grown tree, the churchyard, the road, a yard, a cart or a scene.
        assert good.mean() >= VIEWS_AT_LEAST, (name, good.mean())
        assert vp.picture_faults(plan) == []
        # A view with a house's corner, a grown tree's trunk or a metre of the road in it holds something.
        for place in ([vp.set_down(h.x, h.y, h.turn, np.array((0.0, 0.0))) for h in plan.houses[:3]] + [np.array(tree[:2]) for tree in plan.trees if tree[3] >= vp.TREES][:3] + [plan.road[len(plan.road) // 2]]):
            seen = vp.in_picture(players, np.array([place]))[:, 0]
            assert good[seen].all()
        # EVERY SCENE on the walked ground is seen as a scene from somewhere near it.
        for o in plan.obstacles:
            if o.what not in vp.THIN:
                assert scenes[np.hypot(players[:, 0] - o.x, players[:, 1] - o.y) < 9.0].any(), (name, o)
    assert vp.family("grave_stone_3_1") == "grave_stone" and vp.family("house_barn_2") == "house" and vp.family("coffin_ajar_1") == "coffin"
    bare = copy.deepcopy(plans["mound"])
    bare.scenes = []
    assert not vp.scene_views(bare)[1].any()
    # A floor that falls short is told so, and its cells are named.
    monkeypatch.setattr(vp, "VIEWS_BUILT", 0.99)
    told = vp.picture_faults(plans["mound"])
    assert len(told) == 1 and "three of four" in told[0] and "Without: [(" in told[0]


def test_the_picture_is_what_the_cameras_arm_of_8_m_shows_of_level_ground(vp):
    before, beyond, near, far = vp.PICTURE
    high, behind = 8 * np.sin(np.radians(60)), 8 * np.cos(np.radians(60))
    half = np.degrees(np.arctan(np.tan(np.radians(45)) * 1080 / 2560))
    assert before == pytest.approx(behind - high / np.tan(np.radians(60 + half)), abs=0.06)
    assert beyond == pytest.approx(high / np.tan(np.radians(60 - half)) - behind, abs=0.06)
    inside = vp.in_picture(np.array([(100.0, 100.0)]), np.array([(104.9, 100.0), (105.4, 100.0), (97.0, 106.8), (97.0, 107.4), (105.0, 111.0), (96.7, 100.0)]))
    assert inside[0].tolist() == [True, False, True, False, True, False]


def test_each_outline_has_its_landmark_and_every_floor_its_two_lights(vp, pieces, plans):
    for name, plan in plans.items():
        # THE POND lies on `side` only, 15 to 19 m of ice; the mound under the chapel on `mound` only.
        assert (plan.pond is not None) == (name == "side") and (plan.mound > 0) == (name == "mound")
        assert plan.pond is None or vp.POND[0] <= plan.pond[2] <= vp.POND[1]
        # CANDLES burn beside the gate and beside the stairs, lie flat and stop nobody.
        lights = [t for t in plan.things if t.name == "candles"]
        assert len(lights) == 2 and all(t.kind == "flat" for t in lights)
        for light, cell in zip(lights, (plan.start, plan.stairs), strict=True):
            assert np.hypot(light.x - (cell[0] + 0.5) * vp.CELL, light.y - (cell[1] + 0.5) * vp.CELL) < 2.0
        # CROSSES OF WOOD stand in the scenes of the graves, at the gallows, beside coffins that wait and at the well that went dry, all three
        # makes, a few to a floor.
        vs = module("village_scenes")
        crosses = [t for t in plan.things if t.name.startswith("cross_")]
        assert 4 <= len(crosses) <= 60 and len({t.name for t in crosses}) == 3
        assert all(vs.BY_NAME[plan.scenes[t.scene][0]].kind in ("graves", "fresh", "gallows", "cart", "well") for t in crosses)
    assert pieces.piece("candles").box()[1][2] <= 25.0
    gallows = pieces.piece("gallows")
    # One post as high as two men and a half, one arm across the screen, and rope.
    assert 400 <= gallows.box()[1][2] <= 450 and gallows.box()[1][0] > 180 and "rope" in gallows.meshes
    for k in (1, 2, 3):
        assert 165 <= pieces.piece(f"cross_{k}").box()[1][2] <= 190


def test_graves_coffins_and_bones_are_never_set_down_twice_alike(vp, plans):
    for plan in plans.values():
        shut = np.array([g[5] for g in plan.graves if not g[2]])
        assert np.std(shut) > 3 and len(np.unique(np.round(shut, 3))) > 0.95 * len(shut)
        # A scene comes again; what a hand set down in it does not lie twice alike.
        coffins = [t for t in plan.things if t.name.startswith("coffin")]
        assert len(coffins) >= 60 and len({round(t.turn, 5) for t in coffins}) == len(coffins)
        heaps = [t for t in plan.things if t.name in vp.BONES]
        for k, a in enumerate(heaps):
            assert all(a.name != b.name or np.hypot(a.x - b.x, a.y - b.y) >= vp.BONES_APART for b in heaps[k + 1 :])


def test_the_chapel_of_the_mound_stands_high_in_its_churchyard_in_the_middle_across(vp, plans):
    walked = (np.argwhere(plans["mound"].walked) + 0.5) * vp.CELL
    share = (np.array(plans["mound"].chapel[:2]) - walked.min(0)) / np.ptp(walked, 0)
    # In the middle across; up the screen its churchyard takes the far part of the floor, so that the village has room before it.
    assert 0.3 < share[1] < 0.7 and share[0] > 0.5 and plans["mound"].mound > 1.5
    assert all(plans[name].mound == 0 for name in ("end", "side", "hamlets", "wood"))


def test_two_floors_of_one_outline_differ(vp, plans):
    other = vp.make(41, 1, True, "end")
    assert (other.cells != plans["end"].cells).mean() > 0.1


# the two measures of a picture -----------------------------------------------------------------------------------------------------------


def test_the_share_of_a_picture_counts_things_holes_and_shadows_and_leaves_the_player_out(vm):
    kind = np.full((10, 20), vm.LIT, np.uint8)
    kind[:2] = vm.THING
    kind[2:5, :10] = vm.SHADOW
    kind[5:, 15:] = vm.PLAYER
    whole, (thing, hole, shadow) = vm.share(kind)
    assert (thing, hole, shadow) == pytest.approx((40 / 175, 0.0, 30 / 175))
    assert whole == pytest.approx(70 / 175)


def test_a_wheel_rut_is_lit_ground_and_an_open_grave_is_a_hole(vm):
    kind = np.full((40, 40), vm.LIT, np.uint8)
    kind[5:7, :] = vm.HOLE
    kind[20:32, 10:22] = vm.HOLE
    opened = vm.holes(kind)
    assert not opened[5:7].any() and opened[22:30, 12:20].all()


def test_ground_of_one_grey_spreads_by_nothing_and_ground_in_patches_by_their_difference(vm):
    y, x = np.mgrid[0:120, 0:160]
    place = np.dstack((x * 0.1, y * 0.1)).astype(np.float32)
    kind = np.full((120, 160), vm.LIT, np.uint8)
    assert vm.spread(np.full((120, 160), 70.0), kind, place)[0] == pytest.approx(0.0, abs=1e-6)
    patches = np.where(((x * 0.1 // 1.5) + (y * 0.1 // 1.5)) % 2 == 0, 60.0, 90.0)
    assert vm.spread(patches, kind, place)[0] == pytest.approx(15.0, abs=1.5)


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
        # THE BRINK LIES BEHIND THE RING OF OLD TREES: a grown tree stands on land, not on the fall, where it sank to its crown.
        assert vl.BRINK_AT == (18.0, 4.5) and vp.BEHIND_RIM[1] < vl.BRINK_AT[0]
        grown = np.array([tree[:2] for tree in plan.trees if tree[3] >= vp.TREES])
        assert ground.z[tuple((grown / vl.STEP).astype(int).T)].min() > -1.5, name


def test_the_ground_knows_where_feet_wore_it_and_where_frost_gathers(vp, vl, plans, lands):
    def at(places):
        return tuple((np.atleast_2d(places) / vl.STEP).astype(int).T)

    for name, plan in plans.items():
        ground = lands[name]
        walked = np.repeat(np.repeat(plan.walked, 8, 0), 8, 1)
        worn, lee = ground.worn[: len(walked), : len(walked)][walked], ground.lee[: len(walked), : len(walked)][walked]
        # WORN: the whole road, a path from most doors to it, and little else.
        assert np.median(ground.worn[at(plan.road[6:-6])]) >= 0.85
        doors = np.array([vp.set_down(h.x, h.y, h.turn, np.array((0.0, -vp.FORMS[h.form][0] / 2 - 0.6))) for h in plan.houses if not h.edge])
        assert (ground.worn[at(doors)] > 0.2).mean() >= 0.7, name
        assert 0.04 < worn.mean() < 0.3
        # FROST GATHERS BEHIND WHAT STANDS, on the side the moon shines on: at every trunk, more behind a thing to go round than
        # before it, and not everywhere.
        assert np.median(ground.lee[at(np.array([tree[:2] for tree in plan.trees]))]) > 0.25
        assert 0.04 < lee.mean() < 0.4 and 0 <= ground.lee.min() and ground.lee.max() <= 1
        things = np.array([(o.x, o.y) for o in plan.obstacles])
        assert tuple(vl.LEE_WAY) == (0.72, -0.54) and np.mean(ground.lee[at(things + 1.6 * vl.LEE_WAY)]) > np.mean(ground.lee[at(things - 1.6 * vl.LEE_WAY)]) + 0.04, name
        # ... and in the hollows of the land outside; on its backs none lies, and none under the eaves of a house.
        outside = ground.open < 0.5
        low = vp.blurred(ground.z, 3.0 / vl.STEP) - ground.z
        assert ground.lee[outside & (low > vl.HOLLOW)].mean() > 0.75 and ground.dry[outside & (low < -vl.HOLLOW)].mean() > 0.5
        walls = np.array([vp.set_down(h.x, h.y, h.turn, np.array((0.0, -vp.FORMS[h.form][0] / 2 - 0.4))) for h in plan.houses])
        far = np.array([vp.set_down(h.x, h.y, h.turn, np.array((0.0, -vp.FORMS[h.form][0] / 2 - 3.0))) for h in plan.houses if not h.edge])
        assert vl.EAVES == 1.0 and np.median(ground.dry[at(walls)]) > 0.8 and np.median(ground.dry[at(far)]) < 0.1 and 0 <= ground.dry.min() and ground.dry.max() <= 1
        # EARTH IS HEAPED on a shut grave, a hand high, and is still bare. AN OLD GRAVE OF THE CHURCHYARD HAS SUNK: its bed lies
        # lower than the ground beside it and is dark bare earth, without frost.
        x0, x1, y0, y1 = plan.church
        shut = [g for g in plan.graves if not g[2] and plan.block[int(g[0] // vp.CELL), int(g[1] // vp.CELL)]]
        for sunk in (False, True):
            beds = np.array([np.array(g[:2]) - vp.STONE - (0.2, 0.0) for g in shut if (x0 <= g[0] // vp.CELL <= x1 and y0 <= g[1] // vp.CELL <= y1) == sunk])
            rise = np.median(ground.z[at(beds)] - ground.z[at(beds + (0.0, 1.0))])
            assert (-0.12 < rise < -0.04 and np.median(ground.fresh[at(beds)]) >= 0.7) if sunk else (0.06 < rise < 0.2 and np.median(ground.fresh[at(beds)]) >= 0.4), (name, sunk, rise)
        assert (vl.SUNK, vl.SUNK_DARK) == ((0.10, 1.0), 0.45)


def test_no_track_runs_dead_straight_and_the_roads_edge_frays(vp, vl, plans, lands):
    for name, plan in plans.items():
        for line in [plan.road, *plan.tracks]:
            for k in range(0, len(line) - 12, 12):
                piece = line[k : k + 13]
                way = (piece[-1] - piece[0]) / np.linalg.norm(piece[-1] - piece[0])
                off = np.abs((piece - piece[0]) @ np.array((-way[1], way[0])))
                # Over 12 m a line leaves the straight between its ends by a hand's width at least, where it is not fading out.
                assert off.max() > 0.03 or k < 4 or k > len(line) - 30, (name, k, off.max())
        # THE ROAD'S EDGE: 2 m beside the road's middle the road is here and not there.
        ground = lands[name]
        way = np.gradient(plan.road, axis=0)
        aside = np.c_[-way[:, 1], way[:, 0]] / np.linalg.norm(way, axis=1)[:, None]
        edge = np.vstack([plan.road[8:-8] + 2.0 * aside[8:-8], plan.road[8:-8] - 2.0 * aside[8:-8]])
        edge = edge[(edge >= 1).all(1) & (edge < vp.CELLS * vp.CELL - 1).all(1)]
        there = ground.lane[tuple((edge / vl.STEP).astype(int).T)][:, 2]
        assert 0.15 < (there > 0.5).mean() < 0.85, (name, (there > 0.5).mean())
        # NO RUTS WHERE ONE LINE'S PLACE IN THE ROAD'S PICTURE MEETS ANOTHER'S, or meets ground that has none: between two such
        # points of the grid the whole picture would be drawn squeezed, as a thin line in steps (1,600 squares of a floor had that).
        along, across, ruts = (ground.lane[..., k] for k in range(3))
        jumps = (np.abs(np.diff(along, axis=0)) > 2)[:, :-1] | (np.abs(np.diff(along, axis=1)) > 2)[:-1, :]
        jumps |= (np.abs(np.diff(across, axis=0)) > 1)[:, :-1] | (np.abs(np.diff(across, axis=1)) > 1)[:-1, :]
        drawn = np.maximum(np.maximum(ruts[:-1, :-1], ruts[1:, :-1]), np.maximum(ruts[:-1, 1:], ruts[1:, 1:])) > 0
        assert (jumps & drawn).sum() <= 12, (name, int((jumps & drawn).sum()))
        # ... and the road still has its ruts, and every side track of 12 m and more most of its own.
        assert (ruts[tuple((plan.road[6:-6] / vl.STEP).astype(int).T)] > 0.5).mean() > 0.85, name
        for track in plan.tracks:
            if len(track) > 12:
                assert (ruts[tuple((track[4:-4] / vl.STEP).astype(int).T)] > 0.5).mean() > 0.6, name
        # THE LANE IS A CHURNED BAND, 2.5 to 3.5 m wide with a broken edge: all of it on the road's middle, half of it and less 1.5 m
        # to its side, none 2.4 m to its side but where a side track joins; and the ruts lie in it. PUDDLES, frozen, lie in it in a few places and nowhere else.
        churn = ground.lane[..., 4]
        at_ = lambda q: tuple((q[(q >= 1).all(1) & (q < vp.CELLS * vp.CELL - 1).all(1)] / vl.STEP).astype(int).T)  # noqa: E731
        middle, beside, off = (churn[at_(plan.road[8:-8] + k * aside[8:-8])] for k in (0.0, 1.5, 2.4))
        assert vl.CHURNED == (1.5, 0.3, 0.22, 0.3) and (middle > 0.9).mean() > 0.9 and 0.2 < (beside > 0.5).mean() < 0.8 and (off > 0.5).mean() < 0.25, (name, (beside > 0.5).mean(), (off > 0.5).mean())
        assert (churn[ruts > 0.6] > 0.3).mean() > 0.6, (name, (churn[ruts > 0.6] > 0.3).mean())
        puddles = (ground.ice > 0.5) & (churn > 0.5)
        assert 0.02 < puddles.sum() / (churn > 0.5).sum() < 0.2, (name, puddles.sum() / (churn > 0.5).sum())


def test_the_chapel_of_the_mound_stands_high_and_level(vp, vl, plans, lands):
    plan, ground = plans["mound"], lands["mound"]
    # As high as 4 m of slope round the chapel lets the land rise.
    assert ground.mound > 1.0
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
            assert np.ptp(strip) < 1e-3, (name, x, y)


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
    # A CART stands in its scene's box, the one that is gone round.
    for scene in module("village_scenes").BY_KIND["cart"]:
        for name, a, b, turn, *_ in scene.things:
            if name in vp.CARTS:
                low, high = (v / 100 for v in pieces.piece(name).box())
                assert turn == 0 and a + low[0] >= scene.solid[0] - 0.3 and a + high[0] <= scene.solid[1] + 0.3 and max(-low[1], high[1]) + abs(b) <= scene.solid[2] + 0.3, scene.name


def test_a_thorn_hedge_is_low_dry_wood_with_body_and_no_wire(pieces):
    for name in ("hedge_1", "hedge_2"):
        hedge = pieces.piece(name)
        assert set(hedge.meshes) == {"thorn"} and hedge.triangles() <= 3400
        corners = hedge.meshes["thorn"][0]
        low, high = hedge.box()
        # 4 m long, 40 cm high and no higher than 48; nothing of it under the ground.
        assert 400 <= high[0] - low[0] <= 500 and 38 <= high[2] <= 48 and low[2] >= -2
        # ITS BODY: over most of its length wood stands 12 cm high and more, and it is 50 cm wide and more.
        along = np.arange(-180, 181, 20)
        filled = [(corners[(np.abs(corners[:, 0] - x) < 10)][:, 2] > 12).any() for x in along]
        assert np.mean(filled) >= 0.9
        thick = corners[corners[:, 2] > 8]
        assert np.percentile(thick[:, 1], 90) - np.percentile(thick[:, 1], 10) >= 40


def test_new_wood_is_pale_and_old_wood_is_grey(vp):
    bake = (MODELS / "village_bake.py").read_text(encoding="utf-8")
    # THE COFFINS NAME THIS VILLAGE: their wood, the lids', the makers' planks' is as light as the frost beside it.
    assert 'looks.wood("coffin_boards", (0.130, 0.105, 0.074), (0.400, 0.335, 0.240))' in bake
    pieces = module("village_pieces")
    for name in ("coffin_shut_1", "coffin_open_2", "coffin_small_1", "lid_1", "planks_1", "boards_1"):
        assert "coffin" in pieces.piece(name).meshes and "wood" not in pieces.piece(name).meshes, name
    assert "coffin" in pieces.piece("plank_stack_1").meshes
    for name in ("bench", "fence_1", "trestles"):
        assert "wood" in pieces.piece(name).meshes and "coffin" not in pieces.piece(name).meshes, name


def test_frost_lies_in_large_connected_areas_that_follow_the_land_on_a_third_to_two_fifths_of_the_floor(vp, vl, plans, lands):
    assert (vl.FROSTED, vl.FROST_AREAS, vl.FROST_LEE, vl.BARE_ROUND) == (0.37, (30.0, 13.0), 7.0, 2.0)
    assert vl.LIVED == ("yard", "well", "table", "steps", "lot", "fresh")
    for name, plan in plans.items():
        ground = lands[name]
        frosted = ground.cold[:-1, :-1] > 0.5
        floor = np.repeat(np.repeat(plan.walked | (plan.block > 0), 8, 0), 8, 1)
        # A THIRD TO TWO FIFTHS of the floor.
        assert 1 / 3 <= frosted[floor].mean() <= 2 / 5, (name, frosted[floor].mean())
        # LARGE AND CONNECTED: of the frosted ground of the floor, nine tenths lie in areas of 80 square metres and more (10 m
        # across), and no more than a tenth of it in spots under 6 m across, where it was all spots of 1.7 to 6 m.
        areas = pieces_of(frosted & floor)
        sizes = np.bincount(areas[areas > 0]) * vl.STEP**2
        sizes = sizes[sizes > 0]
        assert sizes[sizes >= 80.0].sum() >= 0.9 * sizes.sum(), (name, np.sort(sizes)[-6:])
        assert sizes[sizes < 28.0].sum() <= 0.1 * sizes.sum() and sizes.max() >= 300.0, name

        def at(places):
            return tuple((np.atleast_2d(places) / vl.STEP).astype(int).T)

        # BARE EARTH: the road, the ground round an open grave, a yard of work.
        assert (ground.cold[at(plan.road[6:-6])] < 0.5).mean() >= 0.95, name
        opened = np.array([g[:2] for g in plan.graves if g[2]])
        assert (ground.cold[at(opened)] < 0.5).mean() >= 0.95, name
        # IT FOLLOWS THE LAND: more of it lies in the lee of a house than before its door ...
        lee = np.array([vp.set_down(h.x, h.y, h.turn, np.array((0.0, 0.0))) + 0.6 * vl.FROST_LEE * vl.LEE_WAY for h in plan.houses])
        door = np.array([vp.set_down(h.x, h.y, h.turn, np.array((0.0, 0.0))) - 0.6 * vl.FROST_LEE * vl.LEE_WAY for h in plan.houses])
        assert ground.cold[at(lee)].mean() > ground.cold[at(door)].mean() + 0.1, name
        # ... and more in the hollows of the land outside than on its backs.
        outside = ground.open[:-1, :-1] < 0.5
        low = (vp.blurred(ground.z, 6.0 / vl.STEP) - ground.z)[:-1, :-1]
        assert ground.cold[:-1, :-1][outside & (low > 0.2)].mean() > ground.cold[:-1, :-1][outside & (low < -0.2)].mean() + 0.1, name
    draw = (MODELS / "village_draw.py").read_text(encoding="utf-8")
    # The drawing takes the areas from the land and only tears their rim; no picture of patches is read for them any more.
    assert "SOFT, THICKEST = (0.415, 0.585), 0.90" in draw and "SPECK, RAGGED = (400.0, 0.34), 0.26" in draw and "DAPPLE" not in draw
    # ITS RIM BREAKS INTO MANY SMALL ISLANDS, the grass shows through it, the bare earth is not one brown; the lane is dark and
    # not smooth; stone is darker than its picture.
    assert "ISLES, THROUGH, REGION = ((270.0, 0.9, 0.12), (430.0, 2.1, 0.12), (130.0, 4.0, 0.10)), 0.5, (2100.0, 0.7, (0.74, 1.16))" in draw
    assert "CHURNED, RUTS = ((0.0075, 0.0060, 0.0045), 0.72, 0.80), 0.75" in draw and 'STONE_DARK = {"stone": 0.60, "mortar": 0.60, "grave": 0.60}' in draw
    assert "LEE, WORN, DRY, FRESH = 0.12, 0.55, 0.50, 0.60" in draw and "SOOT = ((0.0065, 0.0062, 0.0064), 0.88, 0.80)" in draw
    for word in ('n.math("ADD", cold,', 'n.math("MULTIPLY", lee, LEE)', 'n.math("MULTIPLY", worn, WORN)', 'n.math("MULTIPLY", dry, DRY)', 'n.math("MULTIPLY", fresh, FRESH)', 'n.math("MULTIPLY", soot, SOOT[2])'):
        assert word in draw, word


def pieces_of(mask):
    """The connected pieces of a mask, numbered from 1 (four neighbours)."""
    out, number = np.zeros(mask.shape, int), 0
    for start in np.argwhere(mask):
        if out[tuple(start)]:
            continue
        number += 1
        out[tuple(start)] = number
        edge = [tuple(start)]
        while edge:
            x, y = edge.pop()
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= nx < mask.shape[0] and 0 <= ny < mask.shape[1] and mask[nx, ny] and not out[nx, ny]:
                    out[nx, ny] = number
                    edge.append((nx, ny))
    return out


def test_the_earth_has_decembers_fine_stones_and_tufts_and_the_moon_stands_at_38_degrees(vp, vl, plans, lands):
    assert (vl.STONES, vl.STONE_SIZES, vl.STONE_HAND, vl.STONE_TRIANGLES, vl.ON_WALKED) == (0.83, (1.05, 0.62, 1.2, 17.0), 7.0, (12, 48), 0.5)
    plan, ground = plans["end"], lands["end"]
    stones = vl.stones(plan, ground)
    # December's rubble: 9,000 stones on 108 by 106 m, their sizes from its own spread, the middle one 2.9 cm.
    scene = (MODELS / "village_scene.py").read_text(encoding="utf-8")
    assert "p = rng.uniform((-50, -20), (52, 86), (9000, 2))" in scene and "size = rng.lognormal(1.05, 0.62, len(p)).clip(1.2, 17)" in scene
    assert 9000 / (102 * 106) == pytest.approx(vl.STONES, abs=0.01)
    assert 2.6 < np.median(stones[:, 3]) < 3.2 and stones[:, 3].min() >= 1.2 and stones[:, 3].max() <= 17.0
    walked = plan.walked[tuple((stones[:, :2] // vp.CELL).astype(int).T)]
    assert 0.6 < walked.sum() / (plan.walked.sum() * vp.CELL**2) < 0.9
    # None on the road's ruts and none where something is built.
    assert (vl.sample(ground.lane[..., 2], stones[:, :2], vl.STEP, 0.0) < 0.5).all() and not ground.built[tuple(stones[:, :2].astype(int).T)].any()
    draw = (MODELS / "village_draw.py").read_text(encoding="utf-8")
    assert 'parts.rocks(heap, "stone", rng,' in draw and 'looks.stone("pebble", (0.050, 0.047, 0.042), (0.150, 0.143, 0.130))' in draw and '"pebble": looks.stone("pebble", (0.050, 0.047, 0.042), (0.150, 0.143, 0.130))' in scene
    assert "MOON_LOW, MOON_MORE, SKY_MORE = (0.362, -0.700, -0.616), 0.92, 1.7" in draw
    assert np.degrees(np.arcsin(0.616)) == pytest.approx(38.0, abs=0.1) and np.hypot(0.362, 0.700) / 0.616 == pytest.approx(1 / np.tan(np.radians(38)), abs=0.01)
    # The plan's shadow falls where the draw's moon throws it: the draw's X is the plan's y, its Y the plan's x.
    assert np.array((-0.700, 0.362)) / 0.616 == pytest.approx(module("village_plan").SHADOW, abs=0.01)


def test_every_piece_is_a_model_of_its_own_with_its_origin_on_the_ground(pieces):
    names = list(pieces.CATALOGUE)
    assert sum(n.startswith("house") for n in names) == 14 and "house_burnt" in names and sum(n.startswith("shed") for n in names) == 3 and sum(n.startswith("cart") for n in names) == 2
    assert {"house_fallen_0", "house_half_0", "house_barn_0"} <= set(names)
    for name in ("house_small_0", "shed_3", "cart_2", "well", "fence_1", "coffin_shut_1", "tree_1", "prints_2"):
        piece = pieces.piece(name)
        low, high = piece.box()
        # A tree's roots and a post's foot reach into the ground.
        assert -90 < low[2] < 12 and low[0] < 0 < high[0] and low[1] < 0 < high[1], name
        for corners, faces, tone, laid in piece.meshes.values():
            assert faces.max() < len(corners) == len(tone) and laid.shape == (len(faces), 4, 2)
    # A tree with its four roots is 984 triangles; far off it has no roots and half the sides.
    assert pieces.piece("tree_1").triangles() <= 1000 and pieces.piece("tree_far_1").triangles() < 0.5 * pieces.piece("tree_1").triangles()
    assert pieces.piece("house_chimney_1").lamp is not None and pieces.piece("house_chimney_0").lamp is None


def test_a_view_counts_what_its_picture_touches(vp, vl, pieces, plans, lands):
    plan, ground = plans["end"], lands["end"]
    cells, counts = vl.in_views(plan, ground)
    assert len(cells) == plan.walked.sum()
    assert (counts["all"] == sum(counts[k] for k in counts if k != "all")).all()
    # 120,000 TRIANGLES AT THE MOST, and 70,000 where the view is of dug graves; December's fine stones are among them.
    assert (counts["ground"] > 0).all() and (counts["stones"] > 0).all() and counts["stones"].max() < 4_000
    for name in plans:
        _, every = vl.in_views(plans[name], lands[name])
        assert every["all"].max() <= 120_000 and np.median(every["all"]) < 40_000, (name, every["all"].max())
        assert every["all"][(every["graves"] > 15_000) & (every["chapel"] == 0)].max(initial=0) <= 70_000, name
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
