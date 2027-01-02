"""What lays two looks of gear over every figure: faces that look the wrong way, single points of skin, and the picture of wear."""
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "models")]
import gear_wear  # noqa: E402
import generate_player_gear as bring  # noqa: E402
import player_both_sliders as both  # noqa: E402
import player_gear_export as export  # noqa: E402
import player_turned_faces as faces_  # noqa: E402


def sheet(side: int = 9, size: float = 2.0) -> tuple:
    """A flat net of `side` x `side` points, `size` cm apart, that looks up; its triangles and their places in a picture."""
    x, y = np.meshgrid(np.arange(side) * size, np.arange(side) * size, indexing="ij")
    at = np.arange(side * side).reshape(side, side)
    a, b, c, d = at[:-1, :-1].ravel(), at[1:, :-1].ravel(), at[1:, 1:].ravel(), at[:-1, 1:].ravel()
    points = np.column_stack([x.ravel(), y.ravel(), np.zeros(side * side)])
    net = np.vstack([np.column_stack([a, b, c]), np.column_stack([a, c, d])])
    return points, net, points[net][:, :, :2] / (side * size)


def test_a_flat_net_has_no_turned_face_and_is_given_back_as_it_was():
    points, net, uv = sheet()
    again, places, many = faces_.flipped(points, net, uv)
    assert not len(faces_.turned(points, net)) and many == 0 and np.array_equal(again, net) and np.array_equal(places, uv)


def test_a_turned_face_is_laid_across_the_other_diagonal_without_moving_a_point_or_a_place_in_the_picture():
    # A square pulled to a thin kite over a dent: one of its halves looks back.
    points, net, uv = sheet(5, 2.0)
    middle = 12
    points[middle] += (1.7, -1.7, 0.0)                       # over the diagonal of the square beside it: that half is turned over
    before = faces_.turned(points, net, 0.1)
    assert len(before)
    again, places, many = faces_.flipped(points, net, uv, 0.1)
    assert many >= 1 and len(faces_.turned(points, again, 0.1)) < len(before)
    where = {}
    for corners, flat in zip(net, uv, strict=True):
        where.update(zip(corners.tolist(), map(tuple, flat), strict=True))
    assert all(np.allclose(where[p], q) for corners, flat in zip(again.tolist(), places, strict=True) for p, q in zip(corners, flat, strict=True))
    assert sorted(set(again.ravel())) == sorted(set(net.ravel())) and len(again) == len(net)


def five(points, **ends) -> dict:
    return {both.MIDDLE: points, **{end: points + np.array(ends.get(end, (0.0, 0.0, 0.0))) for end in both.ENDS}}


def test_only_the_skin_that_stands_out_is_covered_and_the_middle_stays():
    skin, skin_faces, _ = sheet(17, 1.0)
    cloth = skin + (0.0, 0.0, 0.3)
    bump = np.zeros_like(skin)
    bump[np.linalg.norm(skin[:, :2] - 8.0, axis=1) < 1.5, 2] = 0.5                       # each slider lifts one place by half a centimetre
    body = {which: skin + (bump if which in ("Weight_High", "Muscle_High") else 0.0) for which in (both.MIDDLE, *both.ENDS)}
    made = both.last_points_out(five(cloth), skin_faces, body, skin_faces, np.zeros(len(skin), bool))
    assert made.lacks[0] > 0.6 and min(made.lacks) == 0.0                                # both at once stood 0.7 cm out, and nothing does now
    assert np.array_equal(made.shapes[both.MIDDLE], cloth) and made.moved["Weight_Low"].max() < made.moved["Weight_High"].max()
    far = np.linalg.norm(skin[:, :2] - 8.0, axis=1) > 6.0
    assert made.moved["Weight_High"].max() > 0.3 and not made.moved["Weight_High"][far].any()
    still = both.last_points_out(five(cloth), skin_faces, five(skin), skin_faces, np.zeros(len(skin), bool))
    assert still.lacks == [0.0] and not any(far.any() for far in still.moved.values())


def test_a_look_names_what_it_hides_for_the_set_or_for_each_piece():
    import gear_look_iron as iron
    import gear_look_robes as robes

    assert export.hidden_under(iron) == iron.HIDES
    assert set(export.hidden_under(robes)) == {"Trunk", "UpperArms", "Forearms", "Hips", "Thighs", "Knees", "Shins", "Feet"}


def page(**more) -> dict:
    place = {"place": "Gear_Soft", "look": "MI_A", "pictures": {kind: f"T_A_{kind}" for kind in bring.PICTURES}}
    return {"look": "A", "meshes": {"SKM_A": {"file": "SKM_A.fbx", "places": [place], "morphs": list(bring.MORPHS), "bones a point": [1, 4]}},
            "pictures": {name: {"side": 8} for name in place["pictures"].values()}, **more}


def test_a_picture_of_wear_is_found_wherever_a_page_names_it_and_brought_in():
    assert gear_wear.wear_of(page()) == {} and gear_wear.wear_of(page(wear="a sentence about it")) == {}
    told = page(wear={"MI_A": "T_A_Wear"})
    assert gear_wear.wear_of(told) == {"MI_A": "T_A_Wear"} and bring.files_of(told)["T_A_Wear"] == "T_A_Wear.png" and not bring.wrong_in(told)
    beside = page()
    beside["meshes"]["SKM_A"]["places"][0]["pictures"]["Wear"] = "T_A_Wear"
    assert gear_wear.wear_of(beside) == {"MI_A": "T_A_Wear"} and bring.pictures_of(beside).count("T_A_Wear") == 1
    assert bring.wrong_in(page(wear={"MI_A": "T_A_Color"})) == ["MI_A: its picture of wear is called T_A_Color"]


def test_wear_is_off_where_nothing_turns_it_on_and_both_parents_lay_it_on():
    wear = (ROOT / "tools" / "gear_wear.py").read_text(encoding="utf-8")
    assert "parameter_name=WORN, default_value=False" in wear and gear_wear.STARTS == 0.6
    for name, soft in (("generate_player_clothes.py", "True"), ("generate_player_gear.py", "False")):
        text = (ROOT / "tools" / name).read_text(encoding="utf-8")
        assert text.count("gear_wear.laid_on(g, ") == 1 and f'"Masks"], {soft}, ' in text and f"gear_wear.lacks(fx, look, {soft})" in text
    assert "gear_wear.put_on" not in (ROOT / "tools" / "generate_player_clothes.py").read_text(encoding="utf-8")        # the linen has no wear


def test_a_cut_of_the_wear_keeps_its_colours_where_no_gold_lies_and_turns_the_gold_round(tmp_path):
    from PIL import Image

    import player_robes_bake as bake

    seen = np.zeros((64, 64, 4), np.uint8)
    seen[...] = (200, 100, 50, 0)
    seen[:, 32:, 3] = 255                                        # gold in the right half
    Image.fromarray(seen).save(tmp_path / "wear.png")
    cut = bake.wear_cut(tmp_path / "wear.png", (0.0, 0.0, 1.0, 1.0), 32, 32)
    assert cut.shape[2] == 4 and np.abs(cut[..., :3].astype(int) - (200, 100, 50)).max() <= 1
    assert cut[:, 2, 3].min() == 255 and cut[:, -3, 3].max() == 1 and cut[..., 3].min() == 1


def test_layers_that_move_as_one_keep_their_order_where_ends_of_their_own_would_cross():
    below, _, _ = sheet(21, 1.0)
    below = below + (5.0, 0.0, 100.0)
    strap = below + (0.0, 0.0, 0.3)
    fold = 0.8 * np.sin(below[:, 0] * 2.1)[:, None] * (0.0, 0.0, 1.0)                    # each layer's end has folds of its own
    grows = {"Weight_High": (0.0, 0.0, 4.0), "Muscle_High": (0.0, 0.0, 2.0)}
    shapes = {both.MIDDLE: np.vstack([below, strap]),
              **{end: np.vstack([below + fold, strap - fold]) + grows.get(end, (0.0, 0.0, 0.0)) for end in both.ENDS}}
    both_up = lambda some: some["Weight_High"] + some["Muscle_High"] - some[both.MIDDLE]                # noqa: E731
    gap = lambda net: net[len(below):, 2] - net[:len(below), 2]                                         # noqa: E731
    assert gap(both_up(shapes)).min() < -2.0
    made = both.together(shapes, 2.0, chunk=100)
    assert np.array_equal(made[both.MIDDLE], shapes[both.MIDDLE]) and gap(both_up(made)).min() > 0.2
    assert abs((both_up(made) - made[both.MIDDLE])[:, 2].mean() - 6.0) < 0.1             # and it grows as far as before


def test_the_two_legs_do_not_pull_at_each_other():
    left = np.column_stack([np.full(50, 2.0), np.zeros(50), np.linspace(0, 20, 50)])
    middle = np.vstack([left, left * (-1, 1, 1)])
    end = middle + np.sign(middle[:, :1]) * (3.0, 0.0, 0.0)
    made = both.together({both.MIDDLE: middle, "Weight_High": end}, 2.0)
    assert np.allclose(made["Weight_High"], end)
