"""What tools/models/player_slider_ends.py promises: how a binary FBX is read, how a head is laid onto another body, the sums that
make the five ends, and what the file of a sex holds.

Every body here is made in this file: rings of points, a neck's seam of 92, a round head. NOTHING HERE SAYS THAT AN END LOOKS RIGHT;
`test_player_sliders_check.py` holds the rules to the ends that stand on this machine.
"""

from __future__ import annotations

import math
import pathlib
import struct
import sys
import types
import zlib

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(REPO_ROOT / "tools"), str(REPO_ROOT / "tools" / "models")]

import metahuman_bodies as bodies  # noqa: E402
import player_slider_ends as ends  # noqa: E402

AROUND = ends.RIM


def numbers(kind: str, values, packed: bool = False) -> bytes:
    """An array as a binary FBX holds it: its type, how many, whether it is packed, its size, and the numbers."""
    raw = np.asarray(values, {"d": "<f8", "i": "<i4"}[kind]).tobytes()
    return kind.encode() + struct.pack("<III", len(raw) // {"d": 8, "i": 4}[kind], int(packed), len(zlib.compress(raw)) if packed else len(raw)) + (
        zlib.compress(raw) if packed else raw)


def fbx(path: pathlib.Path, meshes: list, clusters: tuple = (), places: dict | None = None) -> None:
    """A file with these meshes, each (points, polygons), and these clusters, each (bone, point numbers, weights), in this order.
    `places` is {a mesh's number: (the picture places, which of them each corner of its polygons has)}."""
    data = b"Kaydara FBX Binary  \x00"
    for count, (points, polygons) in enumerate(meshes):
        data += b"\x08Vertices" + numbers("d", np.asarray(points).ravel(), packed=count % 2 == 0) + b"\x12PolygonVertexIndex" + numbers("i", polygons)
        if places and count in places:
            data += b"\x02UV" + numbers("d", np.asarray(places[count][0]).ravel(), packed=True) + b"\x07UVIndex" + numbers("i", places[count][1])
    for bone, points, weights in clusters:
        name = f"DefaultSkin_{bone}".encode() + b"\x00\x01SubDeformer"
        data += b"S" + struct.pack("<I", len(name)) + name + b"S\x07\x00\x00\x00Cluster" + b"\x07Indexes" + numbers("i", points) + b"\x07Weights" + numbers("d", weights)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def rings(levels: list, closed_by: tuple) -> tuple:
    """(points, polygons) of a skin of rings, AROUND points each, the first point of a ring to the right (+X), the 24th behind (+Y).
    `levels` is [(height, half the width, half the depth)]; `closed_by` a last point that closes the end where the rings stop, on
    the first ring's side when it lies no higher than it."""
    turn = [2 * math.pi * number / AROUND for number in range(AROUND)]
    points = [(across * math.cos(angle), deep * math.sin(angle), height) for height, across, deep in levels for angle in turn]
    polygons = []
    for ring in range(len(levels) - 1):
        for number in range(AROUND):
            a, b = ring * AROUND + number, ring * AROUND + (number + 1) % AROUND
            polygons += [a, b, b + AROUND, -(a + AROUND) - 1]
    points.append(closed_by)
    first = 0 if closed_by[2] <= levels[0][0] else (len(levels) - 1) * AROUND
    for number in range(AROUND):
        polygons += [first + number, first + (number + 1) % AROUND, -len(points)]
    return np.array(points), np.array(polygons)


def a_person(width: float = 15.0, neck: float = 8.0, skull: float = 9.0, tall: float = 180.5, chest: float = 0.0, lean: float = 0.0) -> tuple:
    """(body, head, the body's polygons, the head's): a trunk `width` cm to each side, a neck's seam at 150 cm, a round head. `tall`
    stretches the whole person; `chest` is added to the trunk's depth at 120 cm; the skull stands `lean` cm further back over the neck."""
    body, body_polygons = rings([*((height, width, 0.8 * width + (chest if height == 120 else 0.0)) for height in (0, 30, 60, 90, 120, 140)),
                                 (145, neck, neck), (150, neck, neck)], (0.0, 0.0, 0.0))
    head, head_polygons = rings([(150, neck, neck), (152.5, neck, neck), (155, neck, neck), *((157.5 + 2.5 * ring, skull, skull) for ring in range(9))], (0.0, 0.0, 180.5))
    head[:, 1] += lean * np.clip((head[:, 2] - 150.0) / 7.5, 0.0, 1.0)
    stretch = np.array([1.0, 1.0, tall / 180.5])
    return body * stretch, head * stretch, body_polygons, head_polygons


def write(parts: pathlib.Path, face: str, shape: str, person: tuple) -> None:
    fbx(parts / face / f"{shape}_Body.fbx", [(person[0], person[2])])
    fbx(parts / face / f"{shape}_Head.fbx", [(person[1], person[3])])


#: The told bodies of the test: what muscle and weight do to trunk, neck and the head Epic's tool gives (it gives every told body a
#: head of another size), and Epic's own people, who are of other heights.
TOLD = {"Base": dict(width=15.0, neck=8.0, skull=9.0), "high": dict(width=17.0, neck=8.8, skull=9.2), "low": dict(width=14.4, neck=7.7, skull=8.9),
        "thin": dict(width=12.5, neck=7.7, skull=9.3), "heavy": dict(width=20.0, neck=8.6, skull=9.1)}
EPIC = {"Epic_thin": dict(width=12.0, tall=176.0), "Epic_normal": dict(width=15.5, tall=168.0), "Epic_heavy": dict(width=21.0, tall=171.0)}
BUST = {"thin_b": dict(width=12.5, neck=7.7, skull=9.3, chest=3.0), "Base_b": dict(width=15.0, chest=2.0)}
#: cm each face's skull is larger than the first face's: the three that keep their own skull, and every face that came later.
FACE = {"WomanB": 0.0, "WomanA": 0.4, "WomanC": -0.3, "ManB": 0.0, "ManA": 0.4, "ManC": -0.3,
        **{face: 0.2 + 0.05 * number for faces in ends.FACES.values() for number, face in enumerate(faces[3:])}}
#: THE SCALP OF THE MADE-UP HEAD: its three highest rings and its crown. The head is twelve rings of AROUND points and one point more.
SCALP = np.arange(9 * AROUND, 12 * AROUND + 1)


def the_parts(folder: pathlib.Path, sex: str) -> pathlib.Path:
    for face in ends.FACES[sex]:
        for shape, how in TOLD.items():
            # ONE FACE'S HEAD STANDS OTHERWISE ON THE THIN BODY than the first face's does: Epic's tool sets each head on each body anew.
            lean = 0.6 if face == ends.FACES[sex][1] and shape == "thin" else 0.0
            write(folder / "parts", face, shape, a_person(**{**how, "skull": how["skull"] + FACE[face], "lean": lean}))
    for shape, how in {**EPIC, **(BUST if sex == "Woman" else {})}.items():
        write(folder / "parts", ends.FACES[sex][0], shape, a_person(**how))
    np.save(ends.scalp_file(folder), SCALP)
    return folder


# ------------------------------------------------------------------------------------------------ reading


def test_the_mesh_with_the_most_points_is_read_whether_packed_or_not_and_its_open_rims_are_found(tmp_path):
    small, large = rings([(0, 3, 3), (5, 3, 3)], (0.0, 0.0, -1.0)), a_person()[:3:2]
    for order in ((small, large), (large, small)):          # the first mesh of a file is written packed, the second plain
        fbx(tmp_path / "two.fbx", list(order))
        points, polygons = ends.mesh(tmp_path / "two.fbx")
        assert points == pytest.approx(large[0]) and polygons.tolist() == large[1].tolist()
    every, open_ = ends.edges(polygons)
    # A SKIN OF EIGHT RINGS, closed below: seven bands of quads and a fan; its one open rim is the top ring.
    assert len(every) == AROUND * (8 + 7 + 1) and sorted(set(open_.ravel().tolist())) == list(range(7 * AROUND, 8 * AROUND))
    assert ends.loop_of(points, open_, AROUND).tolist() != [] and set(ends.loop_of(points, open_, AROUND).tolist()) == set(range(7 * AROUND, 8 * AROUND))
    (tmp_path / "none.fbx").write_bytes(b"Kaydara FBX Binary  \x00")
    with pytest.raises(ValueError, match="holds no mesh"):
        ends.mesh(tmp_path / "none.fbx")
    with pytest.raises(ValueError, match="0 open rims of 50 points"):
        ends.loop_of(points, open_, 50)


def test_the_skins_weights_are_those_of_the_finest_level_which_stands_first(tmp_path):
    body, _, polygons, _ = a_person()
    fine = (("pelvis", [0, 1, 2], [1.0, 0.5, 0.25]), ("upperarm_l", [1, 2, 700], [0.5, 0.75, 1.0]), ("hand_r", [], []))
    fbx(tmp_path / "body.fbx", [(body, polygons)], (*fine, ("pelvis", [0, 5], [1.0, 1.0]), ("upperarm_l", [3], [1.0])))
    found = ends.skin(tmp_path / "body.fbx", len(body))
    assert {bone: (points.tolist(), weights.tolist()) for bone, (points, weights) in found.items()} == {bone: (list(points), list(weights)) for bone, points, weights in fine}
    with pytest.raises(ValueError, match="not those of a mesh with 600 points"):
        ends.skin(tmp_path / "body.fbx", 600)


# ------------------------------------------------------------------------------------------------ the neck


def test_a_head_is_laid_onto_another_body_its_rim_on_the_bodys_its_skull_stiff_and_the_neck_bent_between():
    body, head, body_polygons, head_polygons = a_person()
    neck = ends.Neck(body, head, body_polygons, head_polygons)
    assert len(neck.rim_head) == len(set(neck.rim_body.tolist())) == ends.RIM and neck.gap(body, head) == 0.0
    # THE NECK'S TWO RINGS BEND, and the nape under the back of the skull with them; the face and the crown are stiff.
    assert set(range(AROUND, 3 * AROUND)) <= set(neck.free.tolist()) and len(head) - 1 in neck.stiff and not set(neck.free.tolist()) & set(neck.stiff.tolist())
    assert len(neck.free) + len(neck.stiff) + ends.RIM == len(head) and head[neck.free][:, 2].max() < 163.0
    wider = a_person(width=19.0, neck=9.6)[0] + (0.0, 1.0, 1.5)            # a thicker neck, a little further back and higher
    laid, shift = neck.laid(body, head, wider)
    assert neck.gap(wider, laid) == pytest.approx(0.0, abs=1e-9) and shift == pytest.approx((0.0, 1.0, 1.5))
    assert np.ptp(laid[neck.stiff] - head[neck.stiff], axis=0).max() < 1e-9 and (laid[neck.stiff] - head[neck.stiff])[0] == pytest.approx(shift)
    # EVENLY: each ring of the neck is wider than the one above it and narrower than the one below, from the seam to the skull.
    across = [np.ptp(laid[ring * AROUND:(ring + 1) * AROUND, 0]) / 2 for ring in range(4)]
    assert across[0] == pytest.approx(9.6) and across[0] > across[1] > across[2] > 8.0 and across[3] - 9.0 < across[2] - 8.0
    # The same body gives the same head back.
    assert neck.laid(body, head, body)[0] == pytest.approx(head, abs=1e-9)


def test_with_one_skull_the_stiff_piece_is_the_faces_own_never_turned_or_scaled():
    """Epic's tool gives every told body a head of another size; a slider would change the size of the skull, and of every hairstyle."""
    base = a_person()
    neck = ends.Neck(*base)
    told = a_person(width=12.5, neck=7.7, skull=9.6)                          # a thin told body, with a larger head on it
    onto = a_person(width=12.0, neck=7.7)[0]
    as_told, _ = neck.laid(told[0], told[1], onto)
    one, shift = neck.laid(told[0], told[1], onto, skull=base[1])
    stiff = neck.stiff
    assert np.ptp(as_told[stiff][:, 0]) == pytest.approx(2 * 9.6) and np.ptp(one[stiff][:, 0]) == pytest.approx(2 * 9.0)
    assert one[stiff] - one[stiff][0] == pytest.approx(base[1][stiff] - base[1][stiff][0], abs=1e-9)          # the Base's own skull, point for point
    assert one[stiff].mean(0) == pytest.approx(told[1][stiff].mean(0) + shift, abs=1e-9)                  # where the told head's stands
    assert neck.gap(onto, one) == pytest.approx(0.0, abs=1e-9)
    # MOVED ONLY: onto a piece twice the size, turned upside down and lying elsewhere, it keeps its own size and its own way up.
    moved = ends.stiffly(base[1][stiff], base[1][stiff] * (2.0, 2.0, -2.0) + (0.0, 2.0, -1.0))
    assert np.ptp(moved - base[1][stiff], axis=0).max() < 1e-9 and moved.mean(0) == pytest.approx((base[1][stiff] * (2.0, 2.0, -2.0)).mean(0) + (0.0, 2.0, -1.0))


def test_a_face_is_fuller_at_cheeks_jaw_and_under_the_chin_and_the_same_everywhere_else():
    _, head, _, polygons = a_person()
    triangles = ends.triangles_of(polygons)
    assert triangles.shape == (2 * 11 * AROUND + AROUND, 3) and ends.rising(1.0, 3.0, np.array([0.0, 1.0, 2.0, 3.0, 9.0])).tolist() == [0.0, 0.0, 0.5, 1.0, 1.0]
    out = ends.outward(head, triangles)
    ring = head[5 * AROUND:6 * AROUND]
    assert (out[5 * AROUND:6 * AROUND, :2] * ring[:, :2]).sum(1).min() > 8.5 and out[-1] == pytest.approx((0.0, 0.0, 1.0))      # out of the head, and up at the crown
    skin, chin = np.arange(len(head)), 158.0
    places = ends.soft_places(head, skin, chin, out)
    assert list(places) == ["cheeks", "jaw", "under the chin"] and all(share.min() == 0.0 and 0.5 < share.max() <= 1.0 for share in places.values())
    any_place = np.sum(list(places.values()), axis=0)
    x, y, z = head.T
    # THE THREE SHARE ONE FIELD: together never more than 1, so no point moves further than the largest amount.
    assert any_place.max() <= 1.0 + 1e-12 and any_place.max() > 0.9
    # IN FRONT OF THE EARS, UNDER THE CHEEKBONES: the back of the head, the ears' height and above, and the crown take nothing.
    assert any_place[y > -1.5].max() == 0.0 and any_place[z > chin + 0.40 * (z.max() - chin)].max() == 0.0 and any_place[z < chin - 6.5].max() == 0.0
    # BY HEIGHT: the cheeks begin over the jaw line and keep off mouth and nose; under the chin ends where the jaw line is whole.
    assert places["cheeks"][z < chin + 1.5].max() == 0.0 and places["under the chin"][z > chin + 1.5].max() == 0.0
    assert any_place[(np.abs(x) < 2.0) & (z > chin + 3.0)].max() == 0.0
    # FULLER: each point moves out of the skin by what its places ask together; hollower the other way.
    heavy = ends.softened(head, places, out, ends.SOFT["Weight_High"])
    moved = ((heavy - head) * out).sum(1)
    assert moved.min() >= 0.0 and 0.4 < moved.max() <= 0.8 + 1e-9 and np.abs(heavy - head)[any_place == 0.0].max() == 0.0
    thin = ends.softened(head, places, out, ends.SOFT["Weight_Low"])
    assert ((thin - head) * out).sum(1).max() <= 0.0 and -0.35 - 1e-9 <= ((thin - head) * out).sum(1).min() < -0.15
    assert ends.softened(head, places, out, {}) is head and set(ends.SOFT) == set(ends.ENDS[1:])
    # 3 TO 8 MM FULLER, 2 TO 4 MM HOLLOWER, THE JAW 1 TO 2 MM WITH MUSCLE: what the order of the sliders' bodies names.
    assert all(0.3 <= cm <= 0.8 for cm in ends.SOFT["Weight_High"].values()) and all(-0.4 <= cm <= -0.2 for cm in ends.SOFT["Weight_Low"].values())
    assert ends.SOFT["Muscle_High"] == {"jaw": 0.15} and ends.SOFT["Muscle_Low"] == {"jaw": -0.1}


def a_fine_head() -> tuple:
    """(points, polygons, every edge) of a round head whose rings stand half a centimetre apart, its chin at 158."""
    head, polygons = rings([(150.0 + 0.5 * ring, 9.0, 9.0) for ring in range(61)], (0.0, 0.0, 180.5))
    return head, polygons, ends.edges(polygons)[0]


def test_the_faces_change_begins_and_ends_over_four_to_five_centimetres_as_one_smooth_surface():
    """The coordinator, 2026-12-31: "The added fullness must begin and end over 4 to 5 cm, with one smooth surface over chin and jaw."
    Begun and ended over 1.2 cm, and the most of three places taken, the heavy chin had a hard, ragged edge on all six faces."""
    for low, high in (ends.TO_THE_EARS, ends.FROM_THE_MOUTH, ends.UP_THE_CHIN, ends.DOWN_THE_NECK, ends.OUT_ON_THE_NECK):
        assert 4.0 <= high - low <= 5.0
    assert 4.0 <= (ends.TO_THE_CHEEKBONES[1] - ends.TO_THE_CHEEKBONES[0]) * 20.8 and (ends.TO_THE_CHEEKBONES[1] - ends.TO_THE_CHEEKBONES[0]) * 23.0 <= 5.0   # the six faces' lengths
    head, polygons, joined = a_fine_head()
    out = ends.outward(head, ends.triangles_of(polygons))
    places = ends.soft_places(head, np.arange(len(head)), 158.0, out)
    for end in ("Weight_High", "Weight_Low"):
        moved = ((ends.softened(head, places, out, ends.SOFT[end]) - head) * out).sum(1)
        long = np.linalg.norm(head[joined[:, 0]] - head[joined[:, 1]], axis=1)
        steep = np.abs(moved[joined[:, 0]] - moved[joined[:, 1]]) / long
        # NO STEP: between two points that share an edge the change grows by 3.5 mm a centimetre at the most (it was 10).
        assert np.abs(moved).max() > 0.3 and steep.max() < 0.35, (end, steep.max())


def test_a_direction_out_of_the_skin_is_evened_with_its_neighbours():
    head, polygons, joined = a_fine_head()
    out = ends.outward(head, ends.triangles_of(polygons))
    odd = out.copy()
    odd[20 * AROUND + 5] = -out[20 * AROUND + 5]                 # one point looks into the head: a lip's edge does
    even = ends.evened(odd, joined)
    assert np.linalg.norm(even, axis=1) == pytest.approx(1.0) and (even[20 * AROUND + 5] * out[20 * AROUND + 5]).sum() > 0.98
    upright = head[:, 2] < 170.0                                 # where the head's side is: its top turns over within a few rings
    assert (even * out).sum(1)[upright].min() > 0.98 and ends.evened(odd, joined, times=0) is odd and ends.EVEN >= 20


def test_a_face_that_is_round_as_epic_made_it_is_its_own_heavy_end_and_leaner_step_by_step():
    """The coordinator, 2026-12-31, of the third man: "His own face is his HEAVY end; the middle is about 5 mm leaner in cheeks and
    under the chin, the thin end about 10 mm, the skull untouched"."""
    assert list(ends.LEANER) == ["ManC", "ManE"] and ends.LEANER["ManC"]["cheeks"] == ends.LEANER["ManC"]["under the chin"] == 0.5 > ends.LEANER["ManC"]["jaw"] > 0.2
    assert ends.amounts_of("ManC", "Weight_High") == {}
    assert ends.amounts_of("ManC", "Middle") == {"cheeks": -0.5, "jaw": -0.35, "under the chin": -0.5}
    assert ends.amounts_of("ManC", "Weight_Low") == {"cheeks": -1.0, "jaw": -0.7, "under the chin": -1.0}
    # MUSCLE MOVES HIS JAW AS IT MOVES EVERYBODY'S, from where his middle stands.
    assert ends.amounts_of("ManC", "Muscle_High") == pytest.approx({"cheeks": -0.5, "jaw": -0.2, "under the chin": -0.5})
    assert ends.amounts_of("ManC", "Muscle_Low") == pytest.approx({"cheeks": -0.5, "jaw": -0.45, "under the chin": -0.5})
    # EVENLY WITH THE SLIDER: from the thin end to the middle as far as from the middle to the heavy end.
    assert set(ends.LEANER_STEPS) == set(ends.ENDS) and ends.LEANER_STEPS["Weight_Low"] - ends.LEANER_STEPS["Middle"] == ends.LEANER_STEPS["Middle"] - ends.LEANER_STEPS["Weight_High"] == 1
    # EVERYBODY ELSE takes what the sliders give, and nothing at the middle.
    # THE FIFTH MAN, Epic's Bo, is told the same way: his own round face is his heavy end.
    assert ends.LEANER["ManE"] == ends.LEANER["ManC"] and ends.amounts_of("ManE", "Weight_High") == {} and ends.amounts_of("ManE", "Weight_Low") == ends.amounts_of("ManC", "Weight_Low")
    for face in (name for faces in ends.FACES.values() for name in faces if name not in ends.LEANER):
        assert ends.amounts_of(face, "Middle") == {} and all(ends.amounts_of(face, end) is ends.SOFT[end] for end in ends.ENDS[1:])


# ------------------------------------------------------------------------------------------------ the sums


def test_the_five_bodies_are_epics_three_people_with_muscle_laid_on_as_a_difference_of_told_bodies():
    one = np.ones((4, 3))
    epic = {"thin": 10.0 * one, "normal": 20.0 * one, "heavy": 40.0 * one}
    told = {"Base": 1.0 * one, "high": 3.0 * one, "low": 0.5 * one, "thin": 0.7 * one, "heavy": 2.0 * one}
    made = ends.new_bodies(epic, told, {})
    assert list(made) == list(ends.ENDS) == ["Middle", "Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High"]
    assert {end: float(body[0, 0]) for end, body in made.items()} == pytest.approx(
        {"Middle": 20 + 0.3 * 2, "Weight_Low": 10 + 0.3 * 2, "Weight_High": 0.2 * 20 + 0.8 * 40 + 0.3 * 2, "Muscle_Low": 20 - 0.5, "Muscle_High": 20 + 2})
    # A WOMAN'S THIN AND NORMAL BODY CARRY MORE BUST: 0.6 and 0.5 of what a told body gains when its chest is told wider.
    more = ends.new_bodies(epic, told, {"thin_b": 1.7 * one, "Base_b": 3.0 * one})
    assert float(more["Weight_Low"][0, 0]) == pytest.approx(10 + 0.6 * 1.0 + 0.6) and float(more["Middle"][0, 0]) == pytest.approx(20 + 0.5 * 2.0 + 0.6)
    assert float(more["Weight_High"][0, 0]) == pytest.approx(0.2 * (20 + 1.0) + 0.8 * 40 + 0.6)
    # UNDER EACH END STANDS THE SAME MIX OF TOLD BODIES, whose head carries the neck that end wants.
    under = ends.told_under(told)
    assert {end: float(body[0, 0]) for end, body in under.items()} == pytest.approx(
        {"Middle": 1 + 0.3 * 2, "Weight_Low": 0.7 + 0.3 * 2, "Weight_High": 2 + 0.3 * 2, "Muscle_Low": 0.5, "Muscle_High": 3.0})


def test_the_names_are_those_the_body_tool_makes_the_parts_under():
    assert ends.SEXES == tuple(bodies.SLIDER_FACES) and ends.TOLD == bodies.FIVE and [f"Epic_{name}" for name in ends.EPIC] == list(bodies.EPIC_PEOPLE)
    assert {shape for shape, _ in ends.MORE_BUST.values()} == set(bodies.MORE_BUST) and ends.TALL == bodies.HEIGHT
    for sex, faces in ends.FACES.items():
        assert faces[0] == bodies.SLIDER_FACES[sex] and sorted(faces) == sorted(face for face in bodies.FACES if bodies.sex_of(face) == sex)
        # THE THREE THAT STOOD FIRST keep their own skulls and stand first; every face Epic's tool was asked for later shares one.
        assert sorted(faces[:3]) == sorted(face for face in ends.OWN_SKULL if bodies.sex_of(face) == sex) and set(faces[3:]) == {
            face for face in bodies.MORE_FACES if bodies.sex_of(face) == sex}


@pytest.mark.parametrize("sex", ends.SEXES)
def test_the_file_of_a_sex_holds_five_bodies_and_a_head_of_each_face_on_each_all_closed_at_the_neck(tmp_path, sex, capsys):
    folder = the_parts(tmp_path / "shapes", sex)
    assert ends.main([str(folder), sex]) == 0
    made, own = np.load(folder / f"{sex}_ends.npz"), ends.FACES[sex][0]
    assert set(made.files) == {*(f"{end}_body" for end in ends.ENDS), *(f"{end}_head_{face}" for end in ends.ENDS for face in ends.FACES[sex]), "rim_body", "floors", "scales",
                               *(f"{kind}_{face}" for kind in ("rim_head", "neck", "stiff", "face") for face in ends.FACES[sex])}
    skulls, stands = {}, {}
    for end in ends.ENDS:
        body = made[f"{end}_body"] * 100.0
        # EVERY END STANDS ON THE FLOOR AND, with the head of the sex's first face, 180.5 cm tall: Epic's people were 168 to 176.
        assert body[:, 2].min() == pytest.approx(0.0, abs=1e-9) and (made[f"{end}_head_{own}"] * 100.0)[:, 2].max() == pytest.approx(ends.TALL, abs=1e-6)
        for face in ends.FACES[sex]:
            head = made[f"{end}_head_{face}"] * 100.0
            assert np.abs(head[made[f"rim_head_{face}"]] - body[made["rim_body"]]).max() < 1e-9
            stiff = np.setdiff1d(made[f"stiff_{face}"], made[f"face_{face}"])          # all of the stiff piece but the face's soft places
            skulls.setdefault(face, []).append(head[stiff] - head[stiff][0])
            stands.setdefault(face, []).append(head[stiff][0])
            # THE FACE ITSELF is fuller on the heavy body and hollower on the thin one, by 8 mm at the most, and nowhere behind the ears.
            soft, middle = np.intersect1d(made[f"face_{face}"], made[f"stiff_{face}"]), made[f"Middle_head_{face}"] * 100.0
            moved = np.linalg.norm(head[soft] - head[stiff][0] - (middle[soft] - middle[stiff][0]), axis=1)
            assert moved.max() <= 0.8 + 1e-9 and (moved.max() > 0.3) == (end in ("Weight_Low", "Weight_High")) and head[soft][:, 1].max() < 0.0
    for face, pieces in skulls.items():
        # ONE SKULL A FACE: the five ends' stiff pieces are one piece, the face's own Base's: 9 cm, and each face's own size on top.
        assert all(piece == pytest.approx(pieces[0], abs=1e-9) for piece in pieces) and np.ptp(pieces[0][:, 0]) == pytest.approx(2 * (9.0 + FACE[face]))
    # EVERY FACE'S SKULL MOVES BETWEEN THE ENDS AS THE FIRST FACE'S DOES: one joint of the head carries them all, and their hair.
    for face in ends.FACES[sex][1:]:
        assert np.array(stands[face]) - stands[face][0] == pytest.approx(np.array(stands[own]) - stands[own][0], abs=1e-9)
    # A FACE THAT CAME AFTER THE THIRD WEARS THE FIRST FACE'S SKULL UNDER ITS HAIR, point for point at every end, so that no hair
    # needs a morph target for it; lower down it is its own face, wider than the first face's. The three before it keep their own.
    for end in ends.ENDS:
        first = made[f"{end}_head_{own}"] * 100.0
        for face in ends.FACES[sex][1:]:
            head = made[f"{end}_head_{face}"] * 100.0
            assert (np.abs(head[SCALP] - first[SCALP]).max() < 1e-9) == (face not in ends.OWN_SKULL)
            assert np.ptp(head[4 * AROUND:5 * AROUND, 0]) == pytest.approx(2 * (9.0 + FACE[face]), abs=1e-6)
    # AN END'S BODY IS THE SUM OF ITS PARTS, less its floor, times its scale: what a joint needs to come along.
    assert made["floors"].shape == made["scales"].shape == (5,) and np.abs(made["floors"]).max() < 1e-9
    assert made["scales"] == pytest.approx([(ends.TALL - 30.5) / 150.0] * 5, abs=0.01)             # a head of 30.5 cm over a seam at 150
    # THE SUMS, read off the trunk's width at the hips: Epic's normal person with 0.3 of what muscle adds, and the ends on their sides.
    wide = {end: float(np.ptp((made[f"{end}_body"] * 100.0)[:AROUND, 0])) / 2 for end in ends.ENDS}
    assert wide["Weight_Low"] < wide["Muscle_Low"] < wide["Middle"] < wide["Muscle_High"] < wide["Weight_High"]
    assert wide["Muscle_High"] - wide["Muscle_Low"] == pytest.approx(17.0 - 14.4, rel=0.06)
    said = capsys.readouterr().out
    assert f"{sex}_Middle: scaled" in said and "one skull a face, the body alone scaled" in said and "gap 0.0000" in said
    # AS THE TRIAL DID: each end keeps the skull Epic's tool gave it, in a file of its own that nothing else reads.
    assert ends.main([str(folder), sex, "--skull-of-each-end"]) == 0
    trial = np.load(folder / f"{sex}_ends_skull_of_each_end.npz")
    across = [float(np.ptp((trial[f"{end}_head_{own}"] * 100.0)[trial[f"stiff_{own}"], 0])) for end in ends.ENDS]
    assert max(across) - min(across) > 0.5 and all((trial[f"{end}_head_{own}"] * 100.0)[:, 2].max() == pytest.approx(ends.TALL, abs=1e-6) for end in ends.ENDS)
    assert ends.file_of(folder, sex).name == f"{sex}_ends.npz"


def test_every_face_has_one_faces_shoulder_tops_and_its_own_neck_under_the_jaw():
    """A neck of rings a centimetre apart that stops bending at 160: 1 from 4.5 cm down, 0 from there up, softly between."""
    head, polygons = rings([(140.0 + ring, 14.0 - 0.5 * min(ring, 14), 12.0 - 0.4 * min(ring, 14)) for ring in range(30)], (0.0, 0.0, 180.0))
    of_ring = lambda first, last: np.arange(first * AROUND, last * AROUND)  # noqa: E731
    neck = types.SimpleNamespace(skin=np.arange(len(head)), rim_head=of_ring(0, 1), free=of_ring(1, 20))
    lower = types.SimpleNamespace(skin=neck.skin, rim_head=neck.rim_head, free=of_ring(1, 18))
    share = ends.shoulder_share(head, polygons, neck, neck, 4.5).round(9)
    rows = share[:30 * AROUND].reshape(30, AROUND)
    assert (rows[:14] == 1.0).all() and (rows[20:] == 0.0).all() and share[-1] == 0.0
    assert (np.diff(rows[13:21], axis=0) <= 0).all() and np.abs(np.diff(rows, axis=0)).max() < 0.40          # no step one could see
    longer = ends.shoulder_share(head, polygons, neck, neck, 7.0)[:20 * AROUND].reshape(20, AROUND)
    assert (longer <= rows[:20] + 1e-9).all() and np.abs(np.diff(longer, axis=0)).max() < np.abs(np.diff(rows, axis=0)).max()          # softer
    # A FACE WHOSE JAW STANDS LOWER becomes itself lower down: nothing that is stiff on either of the two is moved.
    assert (ends.shoulder_share(head, polygons, neck, lower, 4.5)[18 * AROUND:] == 0.0).all()


@pytest.mark.parametrize("sex", ends.SEXES)
def test_the_shoulder_tops_of_all_faces_are_one_at_every_end(tmp_path, sex, monkeypatch):
    """Every face's told neck is another; just over the seam all are the one of `SHOULDERS_OF`, and what is stiff is as it was without that."""
    folder, wide = the_parts(tmp_path / "shapes", sex), {face: 0.15 * number for number, face in enumerate(ends.FACES[sex])}
    for face in ends.FACES[sex]:
        for shape, how in TOLD.items():
            body, head, *polygons = a_person(**{**how, "skull": how["skull"] + FACE[face]})
            head[AROUND:3 * AROUND, :2] *= 1.0 + 0.1 * wide[face]
            write(folder / "parts", face, shape, (body, head, *polygons))
    monkeypatch.setattr(ends, "SHOULDERS_FADE", dict.fromkeys(ends.SEXES, 2.0))                       # the made-up neck is 7.5 cm long
    assert ends.main([str(folder), sex]) == 0
    made = dict(np.load(folder / f"{sex}_ends.npz"))
    monkeypatch.setattr(ends, "shoulder_share", lambda head, *_: np.zeros(len(head)))
    assert ends.main([str(folder), sex]) == 0
    before, low, of_all = np.load(folder / f"{sex}_ends.npz"), np.arange(2 * AROUND), ends.SHOULDERS_OF[sex]
    for end in ends.ENDS:
        for face in ends.FACES[sex]:
            head, was, stiff = made[f"{end}_head_{face}"], before[f"{end}_head_{face}"], made[f"stiff_{face}"]
            assert np.abs(head[low] - made[f"{end}_head_{of_all}"][low]).max() < 1e-9 and np.array_equal(head[stiff], was[stiff])
            assert (np.abs(was[low] - before[f"{end}_head_{of_all}"][low]).max() > 1e-4) == (face != of_all)


def test_it_refuses_a_repository_and_names_the_parts_that_are_missing(tmp_path, capsys):
    (tmp_path / "repository" / ".git").mkdir(parents=True)
    assert ends.main([str(tmp_path / "repository" / "shapes")]) == 2 and "REFUSED" in capsys.readouterr().out
    assert ends.main([]) == 2
    folder = the_parts(tmp_path / "shapes", "Man")
    (folder / "parts" / "ManC" / "heavy_Head.fbx").unlink()
    (folder / "parts" / "ManB" / "Epic_thin_Body.fbx").unlink()
    assert ends.main([str(folder), "Man"]) == 1
    said = capsys.readouterr().out
    assert "ManC/heavy_Head.fbx" in said and "ManB/Epic_thin_Body.fbx" in said and "ManA/" not in said and not (folder / "Man_ends.npz").exists()
    # A woman's parts are asked for with those that carry more bust; a man has none.
    assert [name for name in ends.missing(tmp_path / "nothing", "Woman") if "_b_" in name] == [f"WomanB/{shape}_{part}.fbx" for shape in ("thin_b", "Base_b")
                                                                                                 for part in ("Body", "Head")]
    assert not [name for name in ends.missing(tmp_path / "nothing", "Man") if "_b_" in name] and len(ends.missing(tmp_path / "nothing", "Man")) == 2 * (16 * 5 + 3)
    # ONLY SOME OF THE FACES: the sex's first is always among them, because the bodies are made of its parts, and the one whose
    # shoulder tops all have.
    assert len(ends.missing(tmp_path / "nothing", "Man", ("ManE",))) == 2 * (3 * 5 + 3)


def test_some_of_the_faces_alone_and_no_shared_skull_without_the_scalp(tmp_path, capsys):
    folder = the_parts(tmp_path / "shapes", "Man")
    assert ends.main([str(folder), "Man", "--faces=ManE,ManP"]) == 0
    made = np.load(folder / "Man_ends.npz")
    assert sorted(name.removeprefix("Middle_head_") for name in made.files if name.startswith("Middle_head_")) == ["ManB", "ManC", "ManE", "ManP"]
    said = capsys.readouterr().out
    assert "ManE: wears ManB's skull" in said and "ManP: wears ManB's skull" in said and "for each of ManB, ManC, ManE, ManP;" in said
    # THE THREE WITH THEIR OWN SKULLS need no scalp; a face that shares one is not made without it, and a name that is no face is refused.
    ends.scalp_file(folder).unlink()
    assert ends.main([str(folder), "Man", "--faces=ManA,ManC"]) == 0
    assert ends.main([str(folder), "Man", "--faces=ManE"]) == 1 and "scalp.npy" in capsys.readouterr().out
    assert ends.main([str(folder), "Man", "--faces=ManQ"]) == 2 and ends.main([str(folder), "Man", "--faces=Bo"]) == 2


def test_the_scalp_is_where_epics_hair_paints_cover_and_hangs_together_with_the_crown(tmp_path):
    from PIL import Image

    person = a_person()
    head, polygons = person[1], person[3]
    # THE PICTURE PLACES OF THE MADE-UP HEAD: across by the angle round the head, up by the height; the crown at the top.
    places = np.column_stack([(np.arange(len(head)) % AROUND + 0.5) / AROUND, (head[:, 2] - 150.0) / 31.0])
    places[-1] = (0.5, 0.99)
    corners = np.where(polygons < 0, -polygons - 1, polygons)
    file = tmp_path / "parts" / "ManB" / "Base_Head.fbx"
    fbx(file, [(head[:3], [0, 1, -3]), (head, polygons)], places={1: (places, corners)})
    assert ends.picture_places(file, len(head)) == pytest.approx(places)
    # TWO PAINTS: one covers the three highest rings and the crown, the other a patch of the lowest ring, which is not scalp: it
    # does not hang together with the crown (in Epic's picture the inside of the mouth lies in a corner under the paint).
    paints = tmp_path / "paint"
    paints.mkdir()
    top = np.zeros((64, 64, 4), np.uint8)
    top[:, :, :3] = 128
    top[:18, :, 3] = 255                                   # rows run down: the picture's top is the head's top
    Image.fromarray(top).save(paints / "Hair_S_Top.png")
    low = np.zeros((32, 32, 4), np.uint8)
    low[-1:, :8, 3] = 255
    Image.fromarray(low).save(paints / "Hair_L_Low.png")
    Image.fromarray(np.full((8, 8, 4), 255, np.uint8)).save(paints / "Beard_L_Full.png")      # a beard's paint is not hair
    scalp = ends.scalp_of(paints, file)
    assert scalp.tolist() == SCALP.tolist()
    with pytest.raises(ValueError, match="no Hair_"):
        ends.scalp_of(tmp_path, file)
    assert ends.main([str(tmp_path), f"--scalp={paints}"]) == 0 and np.load(ends.scalp_file(tmp_path)).tolist() == SCALP.tolist()


def test_a_shared_skull_is_the_first_faces_under_the_hair_and_the_faces_own_below():
    first, own = a_person()[1], a_person(skull=9.5)[1]
    own[:, 1] -= 0.7                                       # this face's head stands 7 mm further forward on its neck
    skin = np.arange(len(first) - 3)                       # the last three points are no skin (eyes, teeth, lashes)
    share = ends.skull_share(first, skin, SCALP[:-3])
    # WHOLE ON THE SCALP AND SCALP[0] CM ROUND IT, nothing from SCALP[0] + SCALP[1] on, softly between; nothing of what is no skin.
    assert ends.SCALP == (1.5, 4.0) and share[SCALP[:-3]].min() == 1.0 and share[-3:].max() == 0.0
    by_ring = [float(share[ring * AROUND]) for ring in range(12)]
    assert by_ring[:6] == [0.0] * 6 and 0.0 < by_ring[7] < by_ring[8] < 1.0 and by_ring[9:] == [1.0] * 3 and by_ring[6] == 0.0
    head, moved, most, middle = ends.with_the_first_skull(own, first, share)
    # THE FIRST FACE'S HEAD IS BROUGHT TO THE FACE, never the face to it: the face's neck still meets its body.
    assert moved == pytest.approx([0.0, 0.7, 0.0], abs=0.05) and np.abs(head[:6 * AROUND] - own[:6 * AROUND]).max() == 0.0
    assert head[SCALP[:-3]] == pytest.approx(first[SCALP[:-3]] - moved) and 0.4 < middle <= most < 0.6
    between = head[8 * AROUND:9 * AROUND]
    assert 9.0 < np.ptp(between[:, 0]) / 2 < 9.5
