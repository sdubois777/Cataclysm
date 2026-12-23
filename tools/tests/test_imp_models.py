"""The Imp's own body: its joints, its parts, how a pack is put together, how it stands, and where it glows."""

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import imp_pictures as pictures  # noqa: E402
import imp_shapes as shapes  # noqa: E402


def test_every_joint_hangs_on_one_named_before_it_and_the_sides_are_even():
    for k, bone in enumerate(shapes.BONES):
        above = shapes.parent(bone)
        assert (above is None) == (bone == "root")
        assert above is None or shapes.BONES.index(above) < k
        if bone.endswith("_l"):
            assert np.allclose(shapes.JOINTS[bone] * (-1, 1, 1), shapes.JOINTS[bone[:-2] + "_r"])


@pytest.mark.parametrize("seed", range(6))
def test_no_two_imps_of_a_pack_are_alike_and_every_kind_of_part_turns_up(seed):
    pack = shapes.pack(10, seed)
    assert len({one.parts() for one in pack}) == len({one.seed for one in pack}) == 10
    for kind, cards in shapes.PARTS.items():
        if len(cards) < 5:
            assert {getattr(one, kind) for one in pack} == set(cards), kind
    # The coordinator's word of 2026-12-23: small and broken horns more often than long ones, the long upright pair at most once in ten.
    horns = [one.horns for one in pack]
    assert horns.count("upright") <= 1 and sum(k in ("stumps", "one_broken") for k in horns) >= 5


@pytest.mark.parametrize("stand", [shapes.STAND, shapes.turned_over(shapes.STAND)])
def test_both_feet_stand_on_the_floor(stand):
    corners = np.array([shapes.JOINTS[b] for b in shapes.BONES])
    placed = shapes.posed(corners, np.eye(len(shapes.BONES)), stand)
    left, right = (placed[shapes.BONES.index(f"toes_{s}")] for s in "lr")
    assert abs(left[2] - right[2]) < 1.0 and abs(left[1] - right[1]) > 8  # one before the other, at one height
    for seed in range(5):
        other = shapes.posed(corners, np.eye(len(shapes.BONES)), shapes.varied(stand, seed))
        assert np.allclose(other[[shapes.BONES.index(f"toes_{s}") for s in "lr"]], [left, right])


def test_standing_as_it_was_made_changes_nothing():
    corners = np.array([shapes.JOINTS[b] for b in shapes.BONES]) + (0, 0, 5)
    moved = shapes.posed(corners, np.eye(len(shapes.BONES)), ())
    assert np.allclose(moved - moved[0], corners - corners[0])


@pytest.fixture(scope="module")
def three():
    return [(one, shapes.made(one)) for one in (shapes.Imp(seed=11), shapes.Imp("crushed", "swept", "crater", "boulder", "l", "hook", "none", "brown", 12), shapes.Imp("torn_jaw", "stumps", "ribs_out", "spur", "r", "none", "ribs", "grey", 13))]


def test_it_glows_only_in_the_burst_back_the_chest_and_the_mouth(three):
    """The coordinator's word of 2026-12-23: none on arms, legs and the outside of the head."""
    for one, m in three:
        rng = np.random.default_rng(1)
        for bone, side in ((b, s) for b in ("forearm", "hand", "claws", "calf", "foot", "toes") for s in "lr"):
            near = shapes.JOINTS[f"{bone}_{side}"] + rng.uniform(-3, 3, (60, 3))
            deep = np.tile((0.0, 0.0, -1.0), (60, 1))
            assert shapes.colours(m, near, deep, one.seed)[:, 1].max() < 0.02, (one, bone, side)
        for place, _ in m.cold:  # the eye sockets
            assert shapes.colours(m, place[None], np.array(((0, -1.0, 0),)), one.seed)[0, 1] == 0
        assert max(most for _, _, most in m.hot) == 1


def test_one_arm_is_much_heavier_and_every_claw_ends_above_the_floor(three):
    for one, m in three:
        light = "l" if one.heavy == "r" else "r"
        claws = [g for g in m.grown if g.kind == "claw"]
        assert len(claws) >= 13 and min(g.row[:, 2].min() for g in claws) > -0.5
        big, small = (max(g.thick.max() for g in claws if g.bone == f"claws_{s}") for s in (one.heavy, light))
        assert big > 1.4 * small


def test_the_pictures_strips_do_not_overlap_and_the_bare_flesh_lies_below_the_crust():
    x, y, wide, high = pictures.CRUST
    boxes = [pictures.CRUST, (x, y - pictures.BARE, wide, high), *pictures.STRIPS.values()]
    for k, (a, b, c, d) in enumerate(boxes):
        assert 0 <= a and a + c <= 1 + 1e-9 and 0 <= b and b + d <= 1 + 1e-9
        for e, f, g, h in boxes[:k]:
            assert a + c <= e + 1e-9 or e + g <= a + 1e-9 or b + d <= f + 1e-9 or f + h <= b + 1e-9


def test_the_burnt_skin_has_three_parts_a_calm_lighter_head_and_coals_that_burn_only_at_their_edges():
    """The coordinator's two points of 2026-12-23: at most a third of the open back bright, and a head that is lighter and calmer than the body."""
    parts = (pictures.CALM, pictures.BROKEN, pictures.COALS)
    assert parts[0][0] == 0 and parts[-1][0] + parts[-1][2] == pytest.approx(1)
    assert all(a[0] + a[2] == pytest.approx(b[0]) for a, b in zip(parts[:-1], parts[1:], strict=True))
    _, colour, _, shade, heat = pictures.crust()
    calm, broken, coals = ((slice(None), slice(round(x * pictures.SIZE), round((x + w) * pictures.SIZE))) for x, _, w, _ in parts)
    assert 0.05 < np.mean(heat[coals] > 0.35) < 0.33
    assert np.median(colour[calm]) > 1.2 * np.median(colour[broken])
    # Dark cracks: how much of the picture they take.
    assert np.mean(shade[calm] < 0.6) < 0.5 * np.mean(shade[broken] < 0.6)
    # BETWEEN THE COALS it is black, not bright.
    assert heat[coals][shade[coals] < 0.3].mean() < 0.2
