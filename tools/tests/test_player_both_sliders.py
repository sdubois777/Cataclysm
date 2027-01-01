"""Gear covers the skin where both of the creator's sliders stand at their ends (`tools/models/player_both_sliders.py`).

Every body here is a made-up round one: no point of a MetaHuman is ever in the repository."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import player_both_sliders as both  # noqa: E402

CORNERS = [place for place in both.PLACES if len(place) == 2]
#: Round bodies and a cloth round each, in cm: loose at the middle, close at every end, so that every sum of two ends is too tight.
SKIN = {"Middle": 12.0, "Weight_Low": 10.0, "Weight_High": 15.0, "Muscle_Low": 11.0, "Muscle_High": 14.0}
ROOM = {"Middle": 1.5, "Weight_Low": 0.4, "Weight_High": 0.4, "Muscle_Low": 0.4, "Muscle_High": 0.4}


def tube(radius: float, around: int, high: int, height: float = 30.0, middle=(0.0, 0.0), start: float = 0.0, turn: float = 2 * np.pi) -> tuple:
    """(points, four-cornered faces that look outward) of an upright tube, or of a part of one."""
    whole = turn >= 2 * np.pi
    a = start + np.linspace(0, turn, around, endpoint=not whole)
    z = np.linspace(0, height, high)
    points = np.array([(middle[0] + radius * np.cos(t), middle[1] + radius * np.sin(t), h) for h in z for t in a])
    wide = around if whole else around - 1
    faces = [(r * around + c, r * around + (c + 1) % around, (r + 1) * around + (c + 1) % around, (r + 1) * around + c) for r in range(high - 1) for c in range(wide)]
    return points, np.array(faces)


def dressed(around: int = 40, room: dict = ROOM, **part) -> tuple:
    skin = {which: tube(radius, 72, 31)[0] for which, radius in SKIN.items()}
    cloth = {which: tube(SKIN[which] + room[which], around, 12, **part)[0] + (0.0, 0.0, 0.3) for which in SKIN}
    for which in cloth:                                       # its rims lie inside the skin's
        cloth[which][:, 2] = 3 + cloth[which][:, 2] * 0.8
    return cloth, tube(1.0, around, 12, **part)[1], skin, tube(1.0, 72, 31)[1]


def smallest(cloth: dict, skin: dict, place: tuple) -> float:
    """The least room between a round body and what is round it, over the cloth's points AND the middles of its faces' edges across."""
    points, radius = both.mixed(cloth, place), SKIN["Middle"] + sum(SKIN[end] - SKIN["Middle"] for end in place)
    return float(np.linalg.norm(points[:, :2], axis=1).min() - radius)


def test_the_sum_of_two_close_ends_lies_under_the_skin_and_no_longer_does():
    cloth, faces, skin, skin_faces = dressed()
    assert min(smallest(cloth, skin, place) for place in CORNERS) == pytest.approx(-0.7, abs=0.01)
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    assert min(smallest(made.shapes, skin, place) for place in both.PLACES) >= both.LEAST - 0.02
    assert min(made.lacks) < 0.01 < made.lacks[0]


def test_the_middle_is_never_touched_and_what_was_given_is_not_changed():
    cloth, faces, skin, skin_faces = dressed()
    before = {which: points.copy() for which, points in cloth.items()}
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    assert np.array_equal(made.shapes["Middle"], before["Middle"])
    assert all(np.array_equal(cloth[which], before[which]) for which in cloth)


def test_a_cloth_that_covers_everywhere_stays_as_it_is():
    cloth, faces, skin, skin_faces = dressed(room=dict.fromkeys(ROOM, 1.0))
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    assert max(moved.max() for moved in made.moved.values()) == 0.0


def test_each_end_takes_half_of_what_a_corner_lacks():
    cloth, faces, skin, skin_faces = dressed()
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    for end in both.ENDS:                                     # 0.7 under and 0.25 wanted; the faces of 40 sides cut in by 0.05
        assert 0.45 <= made.moved[end].max() <= 0.56


def test_skin_finer_than_the_cloth_is_seen_between_the_cloths_points():
    """A cloth of eleven sides round a body: its points stand well off, its faces cut in."""
    cloth, faces, skin, skin_faces = dressed(around=11, room={"Middle": 2.5, **dict.fromkeys(both.ENDS, 1.5)})
    assert min(smallest(cloth, skin, place) for place in CORNERS) > 0.25
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    for place in CORNERS:
        points = both.mixed(made.shapes, place)
        between = np.linalg.norm(points[faces].mean(1)[:, :2], axis=1).min() - np.linalg.norm(both.mixed(skin, place)[0, :2])
        assert between >= both.FLOOR - 0.02, place


def test_a_push_is_spread_softly():
    """One point of skin that stands out moves the cloth round it, less with the distance, and nothing far away."""
    cloth, faces, skin, skin_faces = dressed(around=60, room=dict.fromkeys(ROOM, 0.6))
    peak = np.argmin(np.linalg.norm(skin["Middle"] - (SKIN["Middle"], 0, 15), axis=1))
    for end in ("Weight_High", "Muscle_High"):
        skin[end][peak, 0] += 0.5
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    far = np.linalg.norm(cloth["Middle"] - skin["Middle"][peak], axis=1)
    moved = made.moved["Weight_High"]
    assert moved[far < 2].max() > 0.2
    assert 0 < moved[(far > 3) & (far < 4)].max() < 0.8 * moved.max()
    assert moved[far > 9].max() == 0.0


def test_another_limb_beside_it_does_not_push_a_cloth_into_its_own():
    """Two legs that nearly touch: the cloth of one is moved out of the other, never into the leg it is worn on."""
    cloth, faces, skin, skin_faces = dressed(room={"Middle": 1.0, **dict.fromkeys(both.ENDS, 0.4)})
    beside = {which: points + (2 * SKIN["Muscle_High"] + 6.0, 0, 0) for which, points in skin.items()}
    two = {which: np.vstack([skin[which], beside[which]]) for which in skin}
    made = both.ends_that_cover(cloth, faces, two, np.vstack([skin_faces, skin_faces + len(skin["Middle"])]))
    assert min(smallest(made.shapes, skin, place) for place in both.PLACES) >= both.FLOOR - 0.02


def test_a_plate_is_moved_and_never_dented():
    part = {"start": -0.9, "turn": 1.8}
    cloth, faces, skin, skin_faces = dressed(around=16, **part)
    made = both.ends_that_cover(cloth, faces, skin, skin_faces, plates=[np.arange(len(cloth["Middle"]))])
    assert min(smallest(made.shapes, skin, place) for place in both.PLACES) >= both.FLOOR
    for end in both.ENDS:
        before, after = cloth[end], made.shapes[end]
        long = np.linalg.norm(after - after[0], axis=1)[1:] / np.linalg.norm(before - before[0], axis=1)[1:]
        assert np.ptp(long) < 1e-9, end                       # the same shape, at most evenly larger
        assert made.moved[end].max() < 1.2


def test_what_stands_on_a_cloth_goes_with_it():
    cloth, faces, skin, skin_faces = dressed()
    cord = {which: points[150:200] * (1.02, 1.02, 1.0) for which, points in cloth.items()}
    made = both.ends_that_cover(cloth, faces, skin, skin_faces)
    ridden = both.riding(cord, cloth, made.shapes)
    assert np.array_equal(ridden["Middle"], cord["Middle"])
    for end in both.ENDS:
        assert np.abs((ridden[end] - cord[end]) - (made.shapes[end] - cloth[end])[150:200]).max() < 0.05


def test_no_end_goes_further_than_it_is_told_and_what_it_lacks_then_is_said():
    cloth, faces, skin, skin_faces = dressed()
    made = both.ends_that_cover(cloth, faces, skin, skin_faces, most_cm=0.2)
    assert max(moved.max() for moved in made.moved.values()) == pytest.approx(0.2, abs=1e-6)
    assert min(made.lacks) > 0.4


def test_of_two_layers_the_one_skin_is_seen_through_is_named_and_what_covers_is_not():
    """The tight cloth alone is seen through; under a wide one it is not, and the wide one covers."""
    cloth, faces, skin, skin_faces = dressed()
    wide = dressed(room=dict.fromkeys(ROOM, 2.0))[0]
    assert both.seen_through([(cloth, faces)], skin, skin_faces) == [0]
    assert both.seen_through([(cloth, faces), (wide, faces)], skin, skin_faces) == []


def test_gear_that_lies_before_none_of_the_skin_it_is_asked_about_stays():
    cloth, faces, skin, skin_faces = dressed()
    far = {which: points + (200.0, 0.0, 0.0) for which, points in cloth.items()}
    made = both.ends_that_cover(far, faces, skin, skin_faces)
    assert all(np.array_equal(made.shapes[which], far[which]) for which in far) and made.lacks == [0.0]


def sunk(skin: dict, by: float) -> dict:
    """The same bodies with their upper third `by` cm nearer the middle, softly from nothing at a height of 15: other shoulder tops."""
    out = {}
    for which, points in skin.items():
        share = np.clip((points[:, 2] - 15) / 6, 0, 1)
        out[which] = points * np.column_stack([1 - by * share / SKIN[which]] * 2 + [np.ones(len(points))])
    return out


def test_gear_fitted_on_the_older_shoulder_tops_comes_along_to_the_new_ones():
    cloth, faces, skin, skin_faces = dressed(room=dict.fromkeys(ROOM, 1.5))
    new = sunk(skin, 2.0)
    made = both.following(cloth, skin, new, skin_faces)
    for which in cloth:
        high, low = cloth[which][:, 2] > 23, cloth[which][:, 2] < 11
        gone = np.linalg.norm(cloth[which][:, :2], axis=1) - np.linalg.norm(made[which][:, :2], axis=1)
        assert gone[high] == pytest.approx(2.0, abs=0.08) and np.abs(gone[low]).max() < 1e-6, which          # as far off the skin as before
        assert np.ptp(gone.reshape(12, 40), axis=1).max() < 0.05                                             # smooth round it: nothing is torn
    # A RIM ON A PLATE takes the plate's own step; what is far from the skin takes none; bodies that did not change move nothing.
    rim = {which: points * (1.02, 1.02, 1.0) for which, points in cloth.items()}
    assert np.abs((both.following(rim, skin, new, skin_faces)["Middle"] - rim["Middle"]) - (made["Middle"] - cloth["Middle"])).max() < 0.1
    far = {which: points * (2.0, 2.0, 1.0) for which, points in cloth.items()}
    assert all(np.array_equal(both.following(far, skin, new, skin_faces)[which], far[which]) for which in far)
    assert all(np.array_equal(both.following(cloth, skin, skin, skin_faces)[which], cloth[which]) for which in cloth)


def test_a_cloth_is_pressed_under_its_plate_where_two_ends_are_added_up_and_only_there():
    """A hose 1 cm under a plate at the middle and 0.3 under it at every end: added up it stands 0.4 out. Half of the hose is under the plate."""
    hose, faces, _, _ = dressed(around=60, room=dict.fromkeys(ROOM, 0.2))
    plate, plate_faces, _, _ = dressed(around=60, room={"Middle": 1.2, **dict.fromkeys(both.ENDS, 0.5)}, turn=np.pi)
    made = both.ends_that_lie_under(hose, faces, plate, plate_faces)
    at = np.arctan2(hose["Middle"][:, 1], hose["Middle"][:, 0])
    under, away = (at > 0.3) & (at < np.pi - 0.3), (at < -0.3) & (at > 0.3 - np.pi)
    for place in CORNERS:
        out = SKIN["Middle"] + sum(SKIN[end] - SKIN["Middle"] for end in place) + 1.2 + 0.5 * 2 - 1.2 * 2
        was, now = (np.linalg.norm(both.mixed(shapes, place)[:, :2], axis=1) for shapes in (hose, made.shapes))
        assert was[under].min() > out + 0.3 and now[under].max() < out, place
        assert np.array_equal(now[away], was[away])
    assert np.array_equal(made.shapes["Middle"], hose["Middle"]) and made.lacks[0] > 0.2 and min(made.lacks) < 0.01


def test_a_coarse_mail_is_asked_between_its_points_too():
    pairs, triangles = both.halved(np.array([[0, 1, 2], [0, 2, 3]]), 4)
    assert len(pairs) == 4 + 5 and len(triangles) == 8 and triangles.max() == 8
    square = np.array([(0.0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0)])
    finer = square[pairs].mean(1)
    across = np.cross(finer[triangles[:, 1]] - finer[triangles[:, 0]], finer[triangles[:, 2]] - finer[triangles[:, 0]])[:, 2]
    assert across == pytest.approx(np.full(8, 1.0))                        # every quarter looks the way its own triangle did
