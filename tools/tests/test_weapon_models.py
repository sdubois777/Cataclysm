"""The whip and the wand as models for the hand: their sizes, how they are held, and how the whip's coils hang."""

import pathlib
import re
import sys

import numpy as np
import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(MODELS))
import skill_shapes as shapes  # noqa: E402
import weapon_hang  # noqa: E402
import weapon_shapes as weapons  # noqa: E402


def turned(pitch, yaw):
    a, b = np.radians((pitch, yaw))
    return np.array(((np.cos(b), -np.sin(b), 0), (np.sin(b), np.cos(b), 0), (0, 0, 1))) @ np.array(((np.cos(a), 0, np.sin(a)), (0, 1, 0), (-np.sin(a), 0, np.cos(a))))


@pytest.fixture(scope="module")
def whip():
    return weapons.whip()


@pytest.fixture(scope="module")
def wand():
    return weapons.wand()


def test_both_stay_under_fifteen_hundred_triangles_and_inside_their_picture(whip, wand):
    for one in (whip, wand):
        assert one.triangles() < 1500
        spots = np.array([p for face in one.places for p in face])
        assert spots.min() >= 0 and spots.max() <= 1
    boxes = sorted((y, y + h) for _, y, _, h in weapons.BOXES.values())
    assert all(a[1] <= b[0] for a, b in zip(boxes, boxes[1:], strict=False))


def test_the_hand_holds_the_origin_and_the_length_points_along_z(whip, wand):
    assert np.ptp(wand.open[:, 2]) == pytest.approx(40, abs=1.5) and wand.open[:, 2].min() < -7
    grip = whip.along == 0
    for corners in (wand.open, whip.open[grip]):
        near = corners[np.abs(corners[:, 2]) < 4]
        assert np.abs(near[:, :2].mean(0)).max() < 1.0  # the grip's own middle is where the hand is
    assert whip.open[grip, 2].min() < -7 and whip.open[grip, 2].max() > 15


@pytest.mark.parametrize("hand", [(0, 0), (90, 0), (90, 130), (45, -70), (150, 20), (180, 0)])
def test_the_coils_hang_60_to_80_centimetres_down_however_the_hand_is_turned(whip, hand):
    turn = turned(*hand)
    drawn = weapons.hanging(whip, turn, (100, 50, 90))
    top = turn @ (0, 0, weapons.HANG) + (100, 50, 90)
    low = drawn[:, 2].min()
    assert 60 < top[2] - low < 80
    held = whip.late == 0
    assert np.allclose(drawn[held], (whip.open @ turn.T + (100, 50, 90))[held])  # the handle stays in the hand
    ends = whip.late == 1
    assert np.linalg.norm(drawn[ends][:, :2] - top[:2], axis=1).max() < 25


def test_the_coils_keep_their_shape_and_are_never_drawn_inside_out(whip):
    as_filed = whip.open[whip.late == 1]
    for hand in ((90, 40), (30, 200)):
        drawn = weapons.hanging(whip, turned(*hand))[whip.late == 1]
        a, b = (p - p.mean(0) for p in (as_filed, drawn))
        u, sizes, v = np.linalg.svd(a.T @ b)
        assert np.linalg.det(u @ v) > 0 and np.allclose(a @ u @ v, b, atol=1e-6)  # one turn carries one onto the other: no mirror, no stretching


def test_the_coils_lie_flat_and_are_not_alike():
    """The coordinator on 2026-12-23: "The loops stand round the handle like the wires of a kitchen whisk. A coiled whip lies flat." """
    line, _ = weapons.coil_line()
    low = line[line[:, 2] < -8]
    assert np.ptp(low[:, 1]) < 0.3 * np.ptp(low[:, 0]) and np.ptp(low[:, 1]) < 9
    deep = sorted(c[0] for c in weapons.COILS)
    assert min(b - a for a, b in zip(deep, deep[1:], strict=False)) > 5 and deep[-1] > 1.2 * deep[-2]
    far = [abs(c[2]) for c in weapons.COILS]
    assert sum(k > 10 for k in far) == 1  # one has slipped out of the bundle


def test_one_number_takes_the_coils_into_the_handles_end(whip):
    turn = turned(60, 30)
    drawn = weapons.hanging(whip, turn, (100, 50, 90), coils=0.0)
    end = turn @ (0, 0, weapons.HANG) + (100, 50, 90)
    assert np.linalg.norm(drawn[whip.late > 0] - end, axis=1).max() < 8  # a stub of 2 cm stays where the lash leaves the handle, whose own end is 5.4 cm away
    assert np.allclose(drawn[whip.late == 0], weapons.hanging(whip, turn, (100, 50, 90))[whip.late == 0])
    text = (MODELS / "weapon_import.py").read_text(encoding="utf-8")
    assert f"saturate({weapon_hang.COILS}) * Size" in weapon_hang.CODE and "parameter_name=weapon_hang.COILS, default_value=1.0" in text


def test_every_part_faces_outward(whip, wand):
    """The volume a closed part holds is above nought only when its faces look outward."""
    for one in (whip, wand):
        first = {}
        for face in one.faces:
            roots = {_top(first, k) for k in face}
            for k in roots:
                first[k] = min(roots)
        parts = {}
        for face in one.faces:
            p = one.open[list(face)]
            parts.setdefault(_top(first, face[0]), []).append(sum(np.dot(p[0], np.cross(p[k], p[k + 1])) for k in range(1, len(p) - 1)))
        middle = {k: one.open[[n for n in range(len(one.open)) if _top(first, n) == k]].mean(0) for k in parts}
        for k in parts:
            inside = sum(np.dot(p[0] - middle[k], np.cross(p[j] - middle[k], p[j + 1] - middle[k])) for face in one.faces if _top(first, face[0]) == k for p in [one.open[list(face)]] for j in range(1, len(p) - 1))
            assert inside > 0, k


def _top(first, k):
    while first.get(k, k) != k:
        k = first[k]
    return k


def test_no_face_of_the_lash_runs_past_the_end_of_its_picture(whip):
    lash = weapons.coils()
    x, _, wide, _ = weapons.BOXES["plait"]
    for face, spots in zip(lash.faces, lash.places, strict=True):
        real = np.linalg.norm(lash.shut[face[0]] - lash.shut[face[3]])
        shown = abs(spots[0][0] - spots[2][0]) / wide * shapes.PLAIT_TURN
        assert shown < real * 1.6 + 1.0


def test_the_fine_wand_faces_the_same_way_as_the_light_one():
    corners, faces, layers = weapons.fine_wand(12, 40)
    light = weapons._rod(weapons.wand_place, "wand", np.linspace(0, 1, 40), 12)
    volume = [sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) for f in fs for k in range(1, len(f) - 1)) for p, fs in ((corners, faces), (light.open, light.faces))]
    assert volume[0] > 0 and volume[1] > 0
    assert all(len(v) == len(corners) for v in layers.values())


def test_the_material_takes_the_same_steps_as_the_shapes():
    """`hanging` in Python and the material's text must use one number for the place and one for the hand's side; the import must feed every name the text reads."""
    text = (MODELS / "weapon_shapes.py").read_text(encoding="utf-8")
    assert "(0.6, 0, 1.0)" in text and "Along + 0.6 * Side" in weapon_hang.CODE
    fed = (MODELS / "weapon_import.py").read_text(encoding="utf-8")
    code = re.sub(r"//.*", "", weapon_hang.CODE)
    for name in ("ToHang", "Along", "Side", "One", "Two", "Corner", "Clock", "Sway"):
        assert re.search(rf"\b{name}\b", code) and f'"{name}":' in fed
    # Across is made the other way round than in Python, because Unreal's import turns Y round.
    assert "cross(Flat, Up)" in code and "np.cross(up, along)" in text
