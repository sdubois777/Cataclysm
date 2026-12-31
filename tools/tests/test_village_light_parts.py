"""Death's silent village: the look sample's models made light for the game (`tools/models/village_parts.py`, `village_scene_things.py`).

A board is a box of 12 triangles, a stone has 48, a tuft 10, bones are made by formula, and what the fine ground showed as shapes is a
picture that comes again without a seam. With the light switch off every shape is the sample's own.
"""

import importlib
import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")

MODELS = pathlib.Path(__file__).resolve().parents[2] / "tools" / "models"


@pytest.fixture
def made():
    """The building blocks and the things, with the light switch off again afterwards."""
    sys.path.insert(0, str(MODELS))
    try:
        parts, things = importlib.import_module("village_parts"), importlib.import_module("village_scene_things")
        yield parts, things
        parts.light(False)
    finally:
        sys.path.remove(str(MODELS))


def triangles(heap):
    return sum(heap.triangles.values())


def board(parts, round_, k=4):
    heap = parts.Heap()
    parts.blocks(heap, "board", np.random.default_rng(1), [(0, 0, 0)], [(60, 9, 1.5)], None, round_, 0.5, k)
    return heap


def test_a_light_board_is_a_box_of_12_triangles_and_a_light_stone_has_48(made):
    parts, _ = made
    parts.light()
    assert triangles(board(parts, 0.8)) == 12
    assert triangles(board(parts, 4.0)) == 48
    timber = parts.Heap()
    parts.beam(timber, np.random.default_rng(1), (0, 0, 0), (300, 0, 40), 15)
    assert triangles(timber) == 12
    corners = board(parts, 0.8).all()[0]
    assert np.abs(corners).max(0) == pytest.approx((60, 9, 1.5), abs=0.6), "a light board keeps its size"


def test_with_the_light_switch_off_the_shapes_are_the_look_samples_own(made):
    parts, _ = made
    assert triangles(board(parts, 0.8)) == 192
    tuft = parts.Heap()
    parts.grass(tuft, np.random.default_rng(1), [(0, 0, 0)], 30, 14)
    assert triangles(tuft) == 14 * 8


def test_what_is_smaller_than_a_point_of_the_picture_is_left_out_of_the_light_shapes(made):
    parts, _ = made
    for light, count in ((False, 48), (True, 0)):
        parts.light(light)
        heap = parts.Heap()
        parts.blocks(heap, "nail", np.random.default_rng(1), [(0, 0, 0)], [(0.75, 0.75, 0.35)], None, 0.2, 0, 2)
        assert triangles(heap) == count


def test_a_light_tuft_has_10_triangles_and_stands_on_its_place(made):
    parts, _ = made
    parts.light()
    tuft = parts.Heap()
    parts.grass(tuft, np.random.default_rng(1), [(100, 200, 5), (400, 200, 5)], 30, 14)
    assert triangles(tuft) == 2 * 10
    corners = tuft.all()[0]
    assert corners[:, 2].min() == pytest.approx(5.0) and 20 < corners[:, 2].max() - 5 < 40


def test_a_light_small_stone_has_12_triangles_and_a_large_one_48(made):
    parts, _ = made
    parts.light()
    heap = parts.Heap()
    parts.rocks(heap, "stone", np.random.default_rng(1), np.zeros((3, 3)), np.array((2.0, 5.0, 12.0)))
    assert triangles(heap) == 12 + 12 + 48


def test_the_light_bones_are_made_by_formula_and_have_the_samples_size(made):
    parts, things = made
    parts.light()
    bones = things.Bones("no such file: the light bones read none")
    femur, faces = bones.femur
    assert 2 * len(faces) <= 100
    assert np.ptp(femur[:, 0]) == pytest.approx(46.6, abs=3.0)
    skull, sides = bones.skull
    assert 2 * len(sides) == 192
    assert np.ptp(skull, axis=0) == pytest.approx((14.3, 20.0, 21.4), abs=3.0) and skull[:, 2].min() == pytest.approx(0.0, abs=1.0)
    hollows, three = bones.hollows
    assert len(three) == 3 and hollows[:, 1].max() < skull[:, 1].min() + 2.0, "the eyes and the nose lie on the face, at -y"


def test_a_light_cloth_has_a_point_every_4_5_cm_and_no_more(made):
    parts, things = made

    class Line:
        def __init__(self):
            self.rng, self.linen = np.random.default_rng(1), parts.Heap()

        def heap(self, name):
            return self.linen

    counts = {}
    for light in (False, True):
        parts.light(light)
        rag, sheet = Line(), Line()
        things.hung(rag, np.array((0.0, 0, 90)), np.array((42.0, 0, 90)), 40, 46)
        things.hung(sheet, np.array((0.0, 0, 90)), np.array((320.0, 0, 90)), 78, 70)
        counts[light] = triangles(rag.linen), triangles(sheet.linen)
    assert counts[True][0] < counts[False][0] / 15, "a rag of 40 cm no longer has the points of a sheet"
    assert counts[True][1] > counts[False][1] * 0.8, "a sheet of 3 m keeps its folds"


def test_the_roads_picture_comes_again_without_a_seam_and_water_lies_only_in_ruts(made, monkeypatch):
    _, things = made
    monkeypatch.setattr(things, "ROAD_PICTURE", (256, 1024))
    high, dark, water = things.road_picture()
    assert high.shape == dark.shape == water.shape == (256, 1024)
    steps = np.abs(np.diff(high, axis=1))
    seam = np.abs(high[:, 0] - high[:, -1])
    assert seam.max() <= steps.max() and seam.mean() < 2 * steps.mean()
    assert 0 <= dark.min() and dark.max() <= 1 and 0.01 < (dark > 0.5).mean() < 0.2, "ruts are dark lines, not the whole road"
    assert high[water > 0.99].size and np.ptp(high[water > 0.99]) < 0.2, "water lies flat"
    assert high[water > 0.99].mean() < -4.0, "and it lies in what the wheels cut"


def test_a_prints_picture_holds_a_foot_a_dragged_foot_and_a_hand(made):
    _, things = made
    picture = things.print_picture()
    assert picture.shape == (128, 192) and picture.min() >= 0 and picture.max() <= 1.0
    foot, drag, hand = (picture[:, k * 64 : (k + 1) * 64] > 0.05 for k in range(3))
    assert foot.sum() > 300 and hand.sum() > 300
    assert drag.sum() > foot.sum() * 1.3, "a dragged foot leaves a groove behind the heel"
    for name, (heel, toes, left, right) in things.MARKS.items():
        row = {"foot": foot, "drag": drag, "hand": hand}[name]
        along = (np.arange(128) + 0.5) * 0.75 + things.MARK_BOX[0]
        across = (np.arange(64) + 0.5) * 0.75 + things.MARK_BOX[2]
        outside = row[(along < heel) | (along > toes)].sum() + row[:, (across < left) | (across > right)].sum()
        assert outside == 0, f"the mark of a {name} shows all of its print"
