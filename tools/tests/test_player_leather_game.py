"""The leather outfit for the game (`tools/models/player_leather_game.py`): its light nets, their layouts and the baked pictures.

The first half needs no Blender and no file. The second half reads what the script wrote. THOSE FILES LIE OUTSIDE THE REPOSITORY
(`WORK`, `C:/gl2_shots/w2` or `CATACLYSM_LEATHER_WORK`; the pictures in `OUT`, `C:/gl2_shots/out/leather` or `CATACLYSM_LEATHER_OUT`);
a test that needs one skips with the path when it is absent, and a skip means the check did not run.
"""

from __future__ import annotations

import os
import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import player_leather_game as game  # noqa: E402

WORK = pathlib.Path(os.environ.get("CATACLYSM_LEATHER_WORK", "C:/gl2_shots/w2"))
OUT = pathlib.Path(os.environ.get("CATACLYSM_LEATHER_OUT", "C:/gl2_shots/out/leather"))
TAG = os.environ.get("CATACLYSM_LEATHER_TAG", "_s5")
BODIES = ("Man_Middle", "Woman_Middle")


def read(body):
    path = WORK / f"light_{body}{TAG}.npz"
    if not path.exists():
        pytest.skip(f"no light nets at {path}")
    return np.load(path)


# ------------------------------------------------------------------ without Blender and without a file

def square(z=0.0):
    return np.array([[0, 0, z], [1, 0, z], [1, 1, z], [0, 1, z]], float), np.array([[0, 1, 2, 3]])


def test_the_shares_of_the_seven_pieces_fit_a_person():
    assert set(game.SHARE) == set(game.SLOTS) == set(game.SIDE)
    assert sum(game.SHARE.values()) <= game.MOST == 38308
    assert game.SIDE["CHEST"] == 2048 and game.SIDE["HANDS"] == 512        # the iron set's sizes for soft pieces


def test_what_lies_a_millimetre_over_another_part_is_left_to_the_pictures():
    kinds = ("leather", "thread", "leather", "hole", "lace", "steel", "strap")
    parts = {"count": len(kinds), "thin": np.array([2]), "jacket": square()[0], "jacket_faces": square()[1],
             "trousers": square()[0], "trousers_faces": square()[1]}
    for i, kind in enumerate(kinds):
        parts |= {f"slot_{i}": "CHEST" if i < 6 else "BELT", f"kind_{i}": kind, f"points_{i}": square(i)[0], f"faces_{i}": square()[1]}
    chest = game.sources(parts, "CHEST")
    assert [kind for kind, *_ in chest] == ["jacket", "leather", "steel"]      # the garment, and what has a shape of its own
    assert chest[1][1][0, 2] == 0.0                                            # the first leather, not the layer over it
    assert [kind for kind, *_ in game.sources(parts, "BELT")] == ["strap"]
    assert [kind for kind, *_ in game.sources(parts, "PANTS")] == ["trousers"]


def test_triangles_are_counted_with_a_quad_as_two():
    assert game.triangles_of(np.array([[0, 1, 2, 3], [0, 1, 2, -1]])) == 3
    assert game.triangles_of(np.array([[0, 1, 2]])) == 1


def test_a_colour_is_written_as_the_screen_shows_it():
    assert np.allclose(game.to_shown(np.array([0.0, 0.0031308, 0.18, 1.0, 2.0])), [0.0, 0.04045, 0.4614, 1.0, 1.0], atol=2e-3)


def test_a_pictures_name_is_the_gear_sets():
    assert game.names("CHEST", "Man", "Color") == "T_Leather_Chest_Man_Soft_Color.png"
    assert game.names("HEAD", "Woman", "Wear") == "T_Leather_Head_Woman_Soft_Wear.png"


def test_faces_of_four_become_two_triangles_and_a_missing_fourth_is_none():
    assert game.threes(np.array([[0, 1, 2, 3], [4, 5, 6, -1]])).tolist() == [[0, 1, 2], [4, 5, 6], [0, 2, 3]]
    assert game.threes(np.array([[0, 1, 2]])).tolist() == [[0, 1, 2]]


def test_a_point_that_rides_on_a_triangle_goes_where_the_triangle_goes():
    # on another body the fine net lies elsewhere: a light point keeps its shares of the triangle's corners and its height over it
    faces = np.array([[0, 1, 2, -1]])
    ride = np.array([[0.0, 0.2, 0.3, 0.5, 0.1]])
    flat = np.array([[0.0, 0, 0], [2, 0, 0], [0, 2, 0]])
    assert np.allclose(game.ridden(ride, flat, faces), [[0.6, 1.0, 0.1]])
    upright = np.array([[5.0, 0, 0], [5, 2, 0], [5, 0, 2]])       # the same triangle moved and stood up: its normal is +x now
    assert np.allclose(game.ridden(ride, upright, faces), [[5.1, 0.6, 1.0]])


def test_an_items_picture_is_filled_by_the_piece():
    """The first item pictures stood small in their frames beside the iron set's: the camera was set by the box's diagonal."""
    half = np.radians(6.0)
    corners = np.array([[x, y, z] for x in (-10.0, 10.0) for y in (-3.0, 3.0) for z in (100.0, 140.0)])        # a tall thin piece
    back = np.array([0.0, -1.0, 0.0])
    middle, far = game.framed(corners, back, half)
    assert np.allclose(middle[[0, 2]], [0.0, 120.0])
    seen = (corners - (middle + far * back))
    assert np.abs(seen[:, 2] / -seen[:, 1]).max() == pytest.approx(np.tan(half) / 1.06, rel=0.02)       # the nearest corners reach the frame's edge
    assert game.ONE_OF_A_PAIR["SHOULDERS"] == -1        # the shoulder with three plates


def test_a_point_thrown_aside_is_held_to_the_points_beside_it():
    """On the thin woman five points of each glove's cuff went 6 to 10 cm, the rest of the glove half a centimetre (2026-12-31)."""
    side = 8
    grid = np.arange(side * side).reshape(side, side)
    was = np.stack([np.repeat(np.arange(side), side), np.tile(np.arange(side), side), np.zeros(side * side)], axis=1).astype(float)
    a, b, c, d = grid[:-1, :-1].ravel(), grid[1:, :-1].ravel(), grid[1:, 1:].ravel(), grid[:-1, 1:].ravel()
    faces = np.concatenate([np.stack([a, b, c], axis=1), np.stack([a, c, d], axis=1)])
    even = was + np.array([0.0, 0.5, 1.0]) + 0.1 * was[:, [1]] * np.array([1.0, 0.0, 0.0])     # the whole net moved, and stretched a little
    points, held = game.calmed(even.copy(), was, faces)
    assert held == 0 and np.array_equal(points, even)
    thrown = even.copy()
    thrown[[grid[3, 3], grid[3, 4], grid[4, 4]]] += [[6.0, 5.0, -4.0], [5.0, 5.0, -4.0], [7.0, 3.0, -4.0]]      # three beside each other, as on the cuff
    points, held = game.calmed(thrown, was, faces)
    assert held == 3 and np.abs(points - even).max() < 0.15


@pytest.mark.parametrize("name", [f"{sex}_{which}" for sex in ("Man", "Woman") for which in ("Weight_Low", "Weight_High", "Muscle_Low", "Muscle_High")])
def test_the_other_bodies_carry_the_middles_nets_and_no_point_is_thrown_far(name):
    """The four ends of the sliders are morph targets: the same points and faces as the middle body, moved. A point that rode on a
    triangle without area landed at the world's origin, 149 cm from its place (2026-12-31)."""
    middle, end = read(f"{name.split('_')[0]}_Middle"), read(name)
    for slot in game.SLOTS:
        assert np.array_equal(middle[f"faces_{slot}"], end[f"faces_{slot}"]) and np.array_equal(middle[f"uv_{slot}"], end[f"uv_{slot}"]), slot
        moved = np.linalg.norm(end[f"points_{slot}"] - middle[f"points_{slot}"], axis=1)
        assert moved.shape == (len(middle[f"points_{slot}"]),) and moved.max() < 9.0, (slot, float(moved.max()))
        assert np.percentile(moved, 95) < 8.0, (slot, float(np.percentile(moved, 95)))        # the most: 6.6, the heavy woman's trousers


@pytest.mark.parametrize("body", BODIES)
def test_the_stiff_parts_are_named_in_the_file(body):
    """A plate or a buckle moves as one piece when the sliders move the body: the file says which points are which stiff part."""
    assert game.is_stiff("BELT", "steel") and game.is_stiff("SHOULDERS", "strap") and not game.is_stiff("BELT", "strap") and not game.is_stiff("CHEST", "leather")
    told = read(body)
    for slot in game.SLOTS:
        stiff, names = told[f"stiff_{slot}"], told[f"stiff_names_{slot}"]
        assert len(stiff) == len(names) == len(set(names.tolist())), slot
        assert set(stiff.tolist()) <= set(told[f"ride_{slot}"][:, 0].astype(int).tolist()), slot       # each has points in the net
    assert sum(name.startswith("plate") for name in told["stiff_names_SHOULDERS"].tolist()) == 5        # three thin plates right, two left
    assert any(name.startswith("buckle") for name in told["stiff_names_BELT"].tolist())


def test_every_piece_has_a_row_in_the_games_words():
    places = {"Neck", "Chest", "Trunk", "Hips", "UpperArms", "Forearms", "Wrists", "Hands", "Thighs", "Knees", "Shins", "Feet"}      # ESkinPlace
    assert set(game.ROWS) == set(game.SLOTS)
    assert {row["base"] for row in game.ROWS.values()} == {"Head_Hood", "Shoulders_Mantle", "Chest_Jerkin", "Gloves_Grips", "Belt_Purse",
                                                           "Pants_Leggings", "Boots_Striders"}          # the bases of hunter's leather
    for slot, row in game.ROWS.items():
        assert set(row["hides"]) <= places and set(row["covers"]) <= places and not set(row["hides"]) & set(row["covers"]), slot
        assert bool(row["covers"]) == (slot in game.COVERS), slot          # what is covered is drawn in a cover of the piece's own
        assert row["name"] == f"Leather_{slot.capitalize()}"
    assert game.ROWS["HEAD"]["head"] == "NoHairNoBrows"         # a hood: hair and brows are not drawn, the face stays
    assert "Hands" not in game.ROWS["HANDS"]["hides"] + game.ROWS["HANDS"]["covers"]       # open fingers show skin
    assert game.ROWS["CHEST"]["hides"] == ["Trunk"] and "Feet" in game.ROWS["BOOTS"]["hides"]
    for colour, rough in game.COVERS.values():      # skin that comes through reads as the garment: dark and dull
        assert max(colour) < 0.06 and rough >= 0.8


# ------------------------------------------------------------------ what the script wrote

@pytest.mark.parametrize("body", BODIES)
def test_a_person_has_at_most_the_iron_sets_triangles(body):
    told = read(body)
    counts = {slot: len(told[f"faces_{slot}"]) for slot in game.SLOTS}
    assert sum(counts.values()) <= game.MOST, counts
    assert all(counts[slot] <= game.SHARE[slot] for slot in game.SLOTS), counts


@pytest.mark.parametrize("body", BODIES)
@pytest.mark.parametrize("slot", game.SLOTS)
def test_a_light_net_is_whole_and_laid_out_inside_the_picture(body, slot):
    told = read(body)
    points, faces, uv, inside = (told[f"{word}_{slot}"] for word in ("points", "faces", "uv", "inside"))
    assert faces.min() == 0 and faces.max() == len(points) - 1 and len(np.unique(faces)) == len(points)      # every point is used
    assert np.isfinite(points).all() and uv.shape == (len(faces), 3, 2)
    area = np.linalg.norm(np.cross(points[faces[:, 1]] - points[faces[:, 0]], points[faces[:, 2]] - points[faces[:, 0]]), axis=1)
    assert (area < 1e-7).mean() < 0.002, (area < 1e-7).sum()
    assert uv.min() >= 0.0 and uv[~inside].max() <= game.CORNER + 1e-6
    span = uv[~inside].max(axis=(0, 1)) - uv[~inside].min(axis=(0, 1))
    assert span.max() > 0.9 * game.CORNER                                   # the layout fills the picture
    assert inside.any() == (slot == "HEAD")


@pytest.mark.parametrize("body", BODIES)
def test_the_hood_has_an_inside_that_looks_the_other_way_and_one_dark_place(body):
    told = read(body)
    points, faces, uv, inside = (told[f"{word}_HEAD"] for word in ("points", "faces", "uv", "inside"))
    outer, inner = faces[~inside], faces[inside]
    assert len(inner) == len(outer)                 # the hood is one part: all of it has an inside

    def normal(f):
        n = np.cross(points[f[:, 1]] - points[f[:, 0]], points[f[:, 2]] - points[f[:, 0]])
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)

    assert (np.einsum("ij,ij->i", normal(outer), normal(inner)) < -0.5).mean() > 0.97
    between = np.linalg.norm(points[outer].mean(axis=1) - points[inner].mean(axis=1), axis=1)
    assert 0.03 < np.median(between) < 2 * game.INSIDE and between.max() < 1.0
    assert uv[inside].min() > game.CORNER and uv[inside].max() < 1.0


@pytest.mark.parametrize("sex", ("Man", "Woman"))
def test_the_pictures_have_the_gear_sets_sizes_and_the_hoods_inside_is_dark(sex):
    from PIL import Image

    if not (OUT / game.names("HEAD", sex, "Color")).exists():
        pytest.skip(f"no baked pictures at {OUT}")
    for slot in game.SLOTS:
        for kind in ("Color", "Normal", "Masks", "Wear"):
            side = game.SIDE[slot] // (2 if kind == "Wear" else 1)
            with Image.open(OUT / game.names(slot, sex, kind)) as picture:
                assert picture.size == (side, side) and picture.mode == "RGB", (slot, kind, picture.size, picture.mode)
    side = game.SIDE["HEAD"]
    corner = (side - 6, 6)                          # the top right: where the inside's layout lies
    with Image.open(OUT / game.names("HEAD", sex, "Color")) as picture:
        assert max(picture.getpixel(corner)) < 20
    with Image.open(OUT / game.names("HEAD", sex, "Masks")) as picture:
        assert picture.getpixel(corner)[1] == 255 and picture.getpixel(corner)[2] == 0       # dull, no metal
    with Image.open(OUT / game.names("HEAD", sex, "Wear")) as picture:
        assert picture.getpixel((side // 2 - 3, 3)) == (0, 0, 0)                             # nothing worn in there
