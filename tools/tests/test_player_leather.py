"""The worn leather outfit, second design (`tools/models/player_leather.py` falls, `player_leather_laid.py` lays the parts on).

The first half needs no Blender and no body: it calls the parts of both scripts that are plain arithmetic. The second half reads what
a fall and a laying wrote. THOSE FILES LIE OUTSIDE THE REPOSITORY (`WORK`, `C:/gl2_shots/w2` or `CATACLYSM_LEATHER_WORK`), because
they are nets fitted to bodies that are not ours to publish; a test that needs one skips with the path when it is absent, and a skip
means the check did not run.
"""

from __future__ import annotations

import os
import pathlib
import sys
import types

import numpy as np
import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(MODELS))

import player_leather as pl  # noqa: E402
import player_leather_laid as laid  # noqa: E402

WORK = pathlib.Path(os.environ.get("CATACLYSM_LEATHER_WORK", "C:/gl2_shots/w2"))
TAG = os.environ.get("CATACLYSM_LEATHER_TAG", "_s5")
BODIES = ("Man_Middle", "Woman_Middle")
KINDS = {"leather", "cloth", "linen", "strap", "lace", "sole", "steel", "thread", "hole"}      # the surfaces `player_leather_look.GREY` draws
HAND = 10.0                 # a hand's width, cm


def ring(radius, count=72, z=0.0):
    turn = np.linspace(0, 2 * np.pi, count, endpoint=False)
    return np.stack([radius * np.sin(turn), -radius * np.cos(turn), np.full(count, z)], 1)


# ------------------------------------------------------------------ without Blender and without a body

def test_the_cloth_is_given_no_rest_shape():
    # Blender 5.3.1 ignores a cloth's rest shape key (measured 2026-12-31), so a script that sets one describes a cut that never acts
    for name in ("player_leather.py", "player_leather_laid.py"):
        text = (MODELS / name).read_text(encoding="utf-8")
        assert "rest_shape_key" not in text and 'shape_key_add(name="cut")' not in text, name
    assert not hasattr(pl.Cut(None), "rest") and not hasattr(pl, "lying") and not hasattr(pl, "EASE_HIPS")


def test_the_jacket_ends_at_most_six_cm_under_the_belt_line():
    assert pl.BELT_AT - 6.0 <= pl.HEM_AT < pl.BELT_AT
    assert laid.SLOTS == ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")


def test_the_legs_have_the_most_room_at_the_knee():
    heights, shares = (np.array(v) for v in zip(*pl.EASE_LEG, strict=True))
    assert (np.diff(heights) > 0).all()
    room = lambda z: float(np.interp(z, heights, shares))  # noqa: E731
    assert room(50.5) == pytest.approx(shares.max()) == pytest.approx(0.12)        # the knee
    assert 0.08 <= room(30.0) <= 0.10                                              # round the shin
    assert 0.05 <= room(72.0) <= 0.06                                              # round the thigh
    assert shares.min() >= 0.04                                                    # nowhere like rubber on the skin


def test_a_fold_stands_only_where_its_zone_is():
    row = ring(9.0)[:, :2] + [9.5, 0.0]
    zones = pl.trousers_folds(84.0)
    for z, some in ((70.0, False), (54.0, True), (45.0, True), (36.0, False), (16.0, True)):
        out = pl.folds(zones, row, z, 2)
        assert (out >= 0).all()
        assert (out.max() > 0.15) == some, (z, out.max())
    waved = pl.waved(row, pl.folds(zones, row, 54.0, 2))
    assert (np.linalg.norm(waved - row.mean(0), axis=1) >= 9.0 - 1e-9).all()       # a fold stands outward, never into the leg


def test_a_fall_is_measured_against_start():
    grid = np.arange(12).reshape(3, 4)
    start = np.array([[c, r, 0.0] for r in range(3) for c in range(4)], float)
    faces = np.array([(grid[r, c], grid[r, c + 1], grid[r + 1, c + 1], grid[r + 1, c]) for r in range(2) for c in range(3)])
    assert np.allclose(pl.stretched(start * 1.05, start, faces), 0.05)
    assert len(pl.stretched(start, start, faces)) == 17                            # every edge once


def test_leather_under_a_belt_lies_under_the_belt():
    zs = np.arange(80.0, 121.0)
    garment = types.SimpleNamespace(p=np.vstack([ring(12.0, 72, z) for z in zs]))
    before = garment.p.copy()
    under, over = ring(10.0, 72, 98.0), ring(10.0, 72, 102.0)
    outs = ring(1.0, 72)
    laid.pressed(garment, under, over, outs, lambda z: np.zeros(3), least=0.22)
    far = np.linalg.norm(garment.p[:, :2], axis=1)
    height = garment.p[:, 2]
    assert np.allclose(far[(height >= 98) & (height <= 102)], 10.0 - 0.22)         # under the belt: its underside, less the leather
    assert np.allclose(garment.p[(height > 105) | (height < 92)], before[(height > 105) | (height < 92)])
    assert np.allclose(height, before[:, 2])                                       # it is laid back, not moved along the body
    step = np.abs(np.diff(far.reshape(len(zs), 72)[:, 0]))
    assert step.max() < 0.7 * (12.0 - 10.0 + 0.22)                                 # and it runs out softly, without a ledge


def test_the_edge_pressed_under_a_belt_is_no_saw():
    """A belt is known at fewer places than the leather has columns: between two of them the leather lies between them."""
    turns = np.linspace(0, 2 * np.pi, 41)[:-1]
    far_of = lambda turn: 10.0 + 0.8 * np.sin(turn)  # noqa: E731
    outs = np.stack([np.sin(turns), -np.cos(turns), np.zeros(40)], 1)
    under, over = outs * far_of(turns)[:, None] + (0, 0, 98.0), outs * far_of(turns)[:, None] + (0, 0, 102.0)
    fine = np.linspace(0, 2 * np.pi, 289)[:-1]
    garment = types.SimpleNamespace(p=np.stack([13.0 * np.sin(fine), -13.0 * np.cos(fine), np.full(288, 100.0)], 1))
    laid.pressed(garment, under, over, outs, lambda z: np.zeros(3), least=0.22)
    far = np.linalg.norm(garment.p[:, :2], axis=1)
    assert np.abs(far - (far_of(fine) - 0.22)).max() < 0.045                       # (the straight line between two places lies 0.03 inside the round)
    assert np.abs(np.diff(far, 2)).max() < 0.05                                    # by the nearest place alone it goes in steps of 0.12


def test_a_lace_is_a_flat_thong_through_holes_and_its_ends_hang():
    zs = np.arange(100.0, 110.0, 2.0)
    left, right = np.stack([np.full(5, -1.5), np.full(5, -10.0), zs], 1), np.stack([np.full(5, 1.5), np.full(5, -10.0), zs], 1)
    outs = np.tile([0.0, -1.0, 0.0], (5, 1))
    p, faces = laid.lacing(left, right, outs)
    off = -(p[:, 1] + 10.0)                                                        # how far each point stands off the leather
    assert off.min() < -0.1                                                        # it goes INTO the holes
    assert off.max() < 0.45                                                        # and lies flat on the leather, two thongs high where they cross
    assert p[:, 2].min() < 100.0 - 2.0 and p[:, 2].max() < 108.0 + 0.5             # its two ends hang under the lowest holes, nothing stands over the highest
    wide = laid.thong(np.array([[0.0, 0, 0], [3.0, 0, 0]]), np.array([0.0, 0, 1]), np.array([0.0, 1, 0]))[0]
    assert np.ptp(wide[:, 1]) == pytest.approx(laid.THONG[0]) and np.ptp(wide[:, 2]) == pytest.approx(laid.THONG[1])
    assert 0.4 <= laid.THONG[0] <= 0.5 and laid.THONG[1] < 0.2                      # 4 to 5 mm wide, flat
    holes, quads = laid.lace_holes(left, right, outs)
    assert len(holes) == 10 * 9 and len(quads) == 10 * 4
    middles = holes.reshape(10, 9, 3)[:, 0]
    assert np.allclose(np.linalg.norm(holes.reshape(10, 9, 3)[:, 1:] - middles[:, None], axis=2), laid.HOLE)
    assert np.allclose(middles[:, [0, 2]], np.vstack([left, right])[:, [0, 2]])


def test_a_seam_is_as_wide_on_a_finer_net():
    """Widths are counted in columns of the net of 7 mm: on a net twice as fine a seam's step is twice as many columns wide."""
    def step(cols, fine):
        worn = types.SimpleNamespace(p=np.zeros((cols, 3)), n=np.tile([0.0, 0.0, 1.0], (cols, 1)))
        laid.seam(worn, np.arange(cols)[None, :], np.array([cols / 2.0]), False, 1, high=0.2, seed=0, fine=fine)
        return worn.p[:, 2]
    coarse, finer = step(40, 1.0), step(80, 2.0)
    assert coarse.max() == pytest.approx(finer.max(), abs=0.01) and 0.12 < coarse.max() < 0.2      # a step of 1.5 to 2 mm
    assert (finer > 0.01).sum() == pytest.approx(2 * (coarse > 0.01).sum(), abs=3)


def test_a_belt_is_a_band_between_its_two_edges():
    under, over = ring(10.0, 24, 98.0), ring(11.0, 24, 103.0)
    p, faces = laid.band_between(under, over, ring(1.0, 24), deep=0.25)
    assert p.shape == (96, 3) and len(faces) == 4 * 23
    assert np.array(faces).min() == 0 and np.array(faces).max() == 95
    stations = p.reshape(24, 4, 3)
    assert np.allclose(stations[:, 0], under) and np.allclose(stations[:, 3], over)
    assert np.allclose(np.linalg.norm(stations[:, 1] - stations[:, 0], axis=1), 0.25)


def test_a_buckle_is_a_frame_of_four_bars_and_a_prong():
    at, out, along = np.array([0.0, -10.0, 100.0]), np.array([0.0, -1.0, 0.0]), np.array([1.0, 0.0, 0.0])
    p, faces = laid.buckle(at, out, along, wide=5.0, long=5.0, bar=0.5)
    assert p.shape == (40, 3) and len(faces) == 25
    assert np.ptp(p[:, 0]) == pytest.approx(5.5, abs=0.3) and np.ptp(p[:, 2]) == pytest.approx(6.2, abs=0.3)      # about 6 by 5 cm
    assert p[:, 1].max() <= -10.0 + 1e-9                                           # it stands on the strap, not in it


def test_an_outline_is_measured_from_its_middle():
    square = np.array([(x, y) for x in (-4.0, 4.0) for y in (-4.0, 4.0)] + [(0.0, 0.0)])
    far = laid.radial(square, np.zeros(2), np.array([0.0, np.pi / 4, np.pi / 2, np.pi]))
    assert far == pytest.approx([4.0, 4.0 * np.sqrt(2), 4.0, 4.0])


def test_the_front_opens_wider_to_the_neck():
    halves = [laid.opening_half(z, "Man") for z in np.arange(95.0, 150.0)]
    assert halves[0] == pytest.approx(1.0) and halves[-1] == pytest.approx(3.2)
    assert (np.diff(halves) >= 0).all()


def test_a_strap_does_not_follow_every_small_fold():
    line = ring(10.0, 40)
    line[::2, :2] *= 1.1
    calm = laid.calmed(line, True, 4)
    far = np.linalg.norm(calm[:, :2], axis=1)
    assert np.ptp(far) < 0.1 * np.ptp(np.linalg.norm(line[:, :2], axis=1))
    assert 10.0 < far.mean() < 10.5                                                # between the fold's hollows and its crests
    open_ = laid.calmed(line[:10], False, 4)
    assert np.allclose(open_[[0, -1]], line[[0, 9]])                               # an open strap keeps its two ends


# ------------------------------------------------------------------ what a fall and a laying wrote, outside the repository

def read(kind, body):
    path = WORK / f"{kind}_{body}{TAG}.npz"
    if not path.exists():
        pytest.skip(f"the outfit's work file is not here: {path} is missing (nets on bodies are kept outside the repository)")
    return np.load(path)


def parts_of(told):
    return [(str(told[f"slot_{i}"]), str(told[f"kind_{i}"]), told[f"points_{i}"], told[f"faces_{i}"]) for i in range(int(told["count"]))]


@pytest.mark.parametrize("body", BODIES)
def test_all_seven_pieces_are_laid_and_every_part_is_whole(body):
    parts = parts_of(read("laid", body))
    assert {slot for slot, *_ in parts} == set(laid.SLOTS)
    for slot, kind, points, faces in parts:
        assert kind in KINDS, (slot, kind)
        assert np.isfinite(points).all() and len(points) >= 3, (slot, kind)
        assert faces.min() >= -1 and faces.max() < len(points), (slot, kind)       # -1 fills a triangle's fourth corner
        assert (faces[:, :3] >= 0).all(), (slot, kind)


@pytest.mark.parametrize("body", BODIES)
def test_there_is_no_skirt(body):
    told = read("laid", body)
    sex = body.split("_")[0]
    hem = float(told["jacket"][:, 2].min())
    assert pl.BELT_AT - 6.0 <= hem                                                 # the jacket ends at most 6 cm under the belt line
    assert hem <= {"Man": 101.5, "Woman": 106.0}[sex]                              # and reaches down to where a chest piece must (gear_worn.md)
    for slot, kind, points, _ in parts_of(told):
        if slot in ("CHEST", "SHOULDERS", "HEAD"):
            assert points[:, 2].min() >= pl.BELT_AT - 6.0, (slot, kind)
        if slot == "BELT":
            assert points[:, 2].min() >= pl.BELT_AT - HAND, (slot, kind)            # nothing hangs lower than a hand's width under the belt


@pytest.mark.parametrize("body", BODIES)
def test_the_trousers_are_whole_from_waist_to_ankle(body):
    told = read("laid", body)
    z = told["trousers"][:, 2]
    assert z.max() >= pl.WAIST_AT[body.split("_")[0]] and z.min() <= pl.ANKLE_AT + 0.5
    assert told["trousers_faces"].max() < len(told["trousers"])


def girths(body):
    told, fell = read("laid", body), read("leather", body)
    rows = fell["jacket_ring"]
    p = told["jacket"]
    return np.array([np.linalg.norm(p[row] - np.roll(p[row], -1, 0), axis=1).sum() for row in rows]), np.array([p[row, 2].mean() for row in rows])


@pytest.mark.parametrize("body", BODIES)
def test_the_waist_is_the_jackets_narrowest_place(body):
    round_, height = girths(body)
    at = int(round_.argmin())
    assert pl.BELT_AT + 5 < height[at] < height[-1] - 8                            # between the belt and the arms, not at an end
    assert round_[at] < 0.92 * round_[0] and round_[at] < 0.85 * round_[-1]


def test_the_woman_keeps_her_outline():
    (man, _), (woman, _) = girths("Man_Middle"), girths("Woman_Middle")
    assert woman.min() / woman[0] < 0.80 < man.min() / man[0]                       # her waist against her hip, and his


@pytest.mark.parametrize("body", BODIES)
@pytest.mark.parametrize("garment", ["trousers", "jacket"])
def test_the_leather_fell_in_the_lengths_of_start(body, garment):
    fell = read("leather", body)
    more = pl.stretched(fell[f"{garment}_fallen"], fell[f"{garment}_start"], fell[f"{garment}_faces"])
    low, high = np.percentile(more, [5, 95])
    assert -0.01 < low and high < 0.02, (low, high)
    # The jacket on its finer net (7 mm halved): measured 2026-12-31 on the falls `_s5`, the edges more than 4 % longer than in START are
    # 1.5 % of the man's and 2.3 % of the woman's. They are the SHORT edges of the gathered parts (2.6 mm in START), which a cloth's own
    # distance keeps apart; with that distance unscaled they were 5.3 % and 9.0 % and her jacket crumpled into thin upright wrinkles.
    # At 2.3 % her front is smooth from three metres and from the game's camera, so the limit is 3 %, not the coarse net's 2 %.
    assert (more > 0.04).mean() < 0.03


def test_both_bodies_carry_every_part_on_the_same_rows_and_columns():
    man, woman = read("laid", "Man_Middle"), read("laid", "Woman_Middle")
    fell = read("leather", "Man_Middle"), read("leather", "Woman_Middle")
    for garment in ("jacket", "trousers"):
        assert man[garment].shape == woman[garment].shape
        assert np.array_equal(fell[0][f"{garment}_faces"], fell[1][f"{garment}_faces"])
    assert np.array_equal(man["trousers_faces"], woman["trousers_faces"])
    # rows of stitches are counted by a seam's length and exist on the fine model alone: they go into the normal picture, not the net
    ours, hers = ([part for part in parts_of(told) if part[1] != "thread"] for told in (man, woman))
    assert [(slot, kind) for slot, kind, *_ in ours] == [(slot, kind) for slot, kind, *_ in hers]
    other = [(slot, kind) for (slot, kind, a, fa), (_, _, b, fb) in zip(ours, hers, strict=True) if a.shape != b.shape or not np.array_equal(fa, fb)]
    # NOT YET THE SAME: the open front's width is counted by the height of each row, so the linen in the opening and the front's edge
    # differ from body to body. They must become fixed counts before the bodies of one sex can share a net (step 3). Everything else
    # is the same net on both already, the hood with its band and its thong stitches too, and stays so.
    assert sorted(other) == [("CHEST", "leather"), ("CHEST", "linen")]


@pytest.mark.parametrize("body", BODIES)
def test_the_hood_is_drawn_in_at_the_neck_and_lies_out_on_the_shoulders(body):
    """The owner would not have a hood that follows skull and neck, and one without a neck reads as a helmet: widest at the ears, drawn
    in at the neck, out again as a mantle on the shoulders; its tip high and behind the crown; a brim before the brow."""
    told = read("laid", body)
    top, y_brow, _, yc, _, _, half, _ = told["note_head"]
    shell = next(p for slot, kind, p, _ in parts_of(told) if slot == "HEAD" and kind == "leather")
    tip, net = shell[-1], shell[:-1].reshape(-1, 145, 3)
    wide = np.abs(net[:, :, 0]).max(axis=1)
    ears, neck, edge = wide[22:].max(), wide[22], wide[0]                # row 22 is the ring at the neck; the mantle's rows lie under it
    assert half + 2.0 < ears, (half, ears)                               # room beside the head
    assert neck < ears - 0.8 and neck < edge - 3.0, (ears, neck, edge)   # three widths
    assert tip[2] > top + 5.0 and tip[1] > yc + 3.0, (tip, top, yc)      # the tip is high and behind
    assert net[:, :, 1].min() < y_brow - 5.5, (net[:, :, 1].min(), y_brow)       # the brim stands before the brow
    assert net[:22, 72, 1].max() > net[22, 72, 1] + 1.5                  # behind, it goes out again over the upper back (man 2.1, woman 1.8)


def test_the_mantle_moves_out_behind_and_not_in_front():
    """Over the iron cuirass the collar's rim and the back plate's upper edges came through the mantle from behind (the coordinator,
    2026-12-31). Its back half moves out as far as what lies under it asks; the front, which the owner approved, does not move."""
    rows, cols, low = 82, 145, 22
    front = np.tile(np.pi - np.abs(np.linspace(-np.pi, np.pi, cols)), (rows, 1))       # 0 at both front edges, pi behind
    first, whole = laid.HOOD_CLEAR_FADE
    want = np.zeros((rows, cols))
    want[5, 72], want[5, 3], want[60, 72] = 1.5, 1.5, 1.5              # asked behind, at a front corner, and on the crown
    push = laid.mantle_push(want, front, low)
    assert push[5, 72] >= 1.5                                          # behind: all that was asked
    assert push[5, 70] > 0.5 and push[7, 72] > 0.5 and push[5, 72] > push[5, 68] > push[5, 60] == 0.0      # and its neighbours with it, evenly
    assert not push[front < first].any() and push[5, 3] == 0.0         # in front: nothing, whatever asks
    assert not push[low + laid.HOOD_CLEAR_ROWS[1]:].any()              # nor above the neck: the head's shape stays
    everywhere = laid.mantle_push(np.ones((rows, cols)), front, low)
    assert (everywhere[:low + laid.HOOD_CLEAR_ROWS[0]][front[:low + laid.HOOD_CLEAR_ROWS[0]] >= whole] == 1.0).all()
    assert first >= 0.7 and laid.HOOD_CLEAR == 0.4                     # the front corners lie before 40 degrees; 4 mm off the plate


@pytest.mark.parametrize("body", BODIES)
def test_no_point_of_the_iron_chest_stands_outside_the_mantle(body):
    told = read("laid", body)
    before, after = told["note_hood_cleared"]          # measured by the lay on the iron chest's own points, where the mantle is moved
    assert before > 0.5, f"{body} was laid without the iron chest under the hood (over=<the iron set's folder>): {before}"
    assert after <= 0.05, (before, after)
