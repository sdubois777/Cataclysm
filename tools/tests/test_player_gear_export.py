"""A look of gear as files for the engine: the picture sets, the page the export writes and what the import makes of it."""

from __future__ import annotations

import copy
import json
import os
import pathlib
import re
import sys
import types

import numpy as np
import pytest
from PIL import Image

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(TOOLS), str(TOOLS / "models")]
import gear_look_iron as iron  # noqa: E402
import generate_player_clothes as clothes  # noqa: E402
import generate_player_gear as brought  # noqa: E402
import player_armour as pa  # noqa: E402
import player_gear_export as written  # noqa: E402

#: What `player_gear_export.py` wrote last on this desktop; outside the repository.
PAGE = pathlib.Path(os.environ.get(brought.PAGE, "C:/gi1_shots/out/iron/Iron.json"))
FIGURE = TOOLS.parents[0] / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmPlayerFigure.h"


def ring(around: int = 12, rows: int = 3, radius: float = 10.0, tall: float = 6.0) -> dict:
    """A closed band as `player_armour.grid` nets it: `around` columns of `rows` points."""
    corners = np.array([(radius * np.cos(2 * np.pi * i / around), radius * np.sin(2 * np.pi * i / around), tall * j / (rows - 1)) for i in range(around) for j in range(rows)])
    faces = [(i * rows + j, ((i + 1) % around) * rows + j, ((i + 1) % around) * rows + j + 1, i * rows + j + 1) for i in range(around) for j in range(rows - 1)]
    return {"name": "band left", "slot": "Chest", "kind": "plate", "material": pa.SOLID, "bone": "spine_03", "held": None, "corners": corners, "faces": faces,
            "picture": None, "uv": None, "round": None}


def page() -> dict:
    """The least page the import takes: one mesh with both places, one cover."""
    def place(name):
        return {"place": name, "look": f"MI_{name}", "pictures": {kind: f"T_{name}_{kind}" for kind in brought.PICTURES}}

    return {"look": "Iron", "pictures": {f"T_{name}_{kind}": {"side": 8} for name in (pa.SOLID, pa.SOFT, "Cover") for kind in brought.PICTURES},
            "meshes": {"SKM_Iron_Chest_Man": {"file": "SKM_Iron_Chest_Man.fbx", "slot": "Chest", "sex": "Man", "places": [place(pa.SOLID), place(pa.SOFT)],
                                              "morphs": list(brought.MORPHS), "bones a point": [1, 4], "triangles": 12, "points": 8}},
            "covers": {"Chest": {"look": "MI_Cover", "pictures": {kind: f"T_Cover_{kind}" for kind in brought.PICTURES}}}}


# ------------------------------------------------------------------------------------------------ the look and both scripts agree
def test_the_export_and_the_import_use_the_same_names():
    assert brought.MORPHS == written.ENDS == clothes.MORPHS
    assert tuple(brought.PICTURES) == written.KINDS == tuple(clothes.PICTURES)
    assert set(brought.PARENTS) == set(written.MATERIALS) == {pa.SOLID, pa.SOFT}
    assert brought.PARENTS[pa.SOFT] == clothes.PARENT and brought.GEAR == clothes.GEAR
    assert brought.MOST_BONES == written.MOST_BONES


def test_the_slots_are_the_game_s_seven_in_its_order():
    told = re.search(r"enum class EWornSlot : uint8\s*\{([^}]*)\}", FIGURE.read_text(encoding="utf-8")).group(1)
    assert tuple(re.findall(r"^\s*(\w+),", told, re.M))[:7] == written.SLOTS
    assert tuple(iron.SLOTS.values()) == written.SLOTS


def test_the_iron_look_says_of_itself_what_a_look_must():
    for name in ("NAME", "SIDES", "SIDE", "PLAIN", "COVERS", "HIDES", "body", "fitted_on", "PRESSED", "skeleton", "pieces", "picture", "weights"):
        assert hasattr(iron, name), name
    assert written.look_of("Iron") is iron
    assert iron.SIDES == {"Chest": 2048} and iron.SIDE == 1024                # the order: 2048 for the chest, 1024 for the others
    assert set(iron.COVERS) <= set(written.SLOTS) and set(iron.SIDES) <= set(written.SLOTS)
    for colour, rough, metal, strength, grain in iron.PLAIN.values():
        assert len(colour) == 3 and 0 <= rough <= 1 and metal in (0.0, 1.0, 0.9) and 0 <= strength < 1 and grain > 0
    assert {"plate", "rim", "rivet", "gilt", "strap", "cloth", "mail", "shadow"} <= set(iron.PLAIN)       # every kind `player_armour` puts


def test_the_iron_look_leaves_out_the_skin_the_game_hides_under_the_set():
    """Skin that is drawn after all would not be asked, and skin that is hidden would push plates for nothing."""
    rows = re.findall(r'\{TEXT\("Iron_\w+"\).*?\},\n', FIGURE.with_suffix(".cpp").read_text(encoding="utf-8").split("const FWornMesh WornRows[]")[1].split("};")[0], re.S)
    assert len(rows) == len(written.SLOTS)
    # Of a row: the numbers after its two packages. `Hides` stands before the word that says whether it is underclothes.
    hidden = {place for row in rows for place in re.findall(r"ESkinPlace::(\w+)", row.split("false")[0])}
    assert hidden | {"Head"} == set(iron.HIDES) and any("EWornHead::Nothing" in row for row in rows)


def test_no_worn_piece_hides_the_neck():
    """The head's place of that name holds the throat: hidden with a chest piece it leaves a hole under every helm."""
    rows = FIGURE.with_suffix(".cpp").read_text(encoding="utf-8").split("const FWornMesh WornRows[]")[1].split("};")[0]
    assert "ESkinPlace::Trunk" in rows and not re.search(r"ESkinPlace::Neck\b", re.sub(r"//.*", "", rows))


def test_a_plate_goes_out_with_the_mail_under_it_and_its_rim_with_the_plate(monkeypatch):
    """Round, made-up bodies: the mail lies under the skin where two ends are added up, and the plate over it, stiff and round, under the mail."""
    radius = {"Middle": 10.0, "Weight_Low": 8.0, "Weight_High": 13.0, "Muscle_Low": 9.0, "Muscle_High": 12.0}
    room = {which: 1.5 if which == "Middle" else 0.6 for which in radius}                # the sum of two of them is -0.3

    def band(name: str, kind: str, more: float, tall: float = 6.0, up: float = 0.0) -> dict:
        return {which: dict(ring(40, 5, radius[which] + room[which] * (1.0 + more), tall), name=name, kind=kind) for which in radius} if not up else {
            which: dict(piece, corners=piece["corners"] + (0.0, 0.0, up)) for which, piece in band(name, kind, more, tall).items()}

    pieces = [band("mail", "mail", 0.0, 12.0), band("plate", "plate", 0.6, 6.0, 3.0), band("rim", "rim", 0.7, 0.5, 8.5)]
    made = {which: [dict(piece[which]) for piece in pieces] for which in radius}
    bodies = {which: ring(72, 13, wide, 20.0) for which, wide in radius.items()}
    skin = np.array([(a, b, c) for face in bodies["Middle"]["faces"] for a, b, c in ((face[0], face[1], face[2]), (face[0], face[2], face[3]))])
    monkeypatch.setattr(written, "drawn_skin", lambda body, hides: skin)
    look = types.SimpleNamespace(body=lambda sex, which: types.SimpleNamespace(corners=bodies[which]["corners"] - (0.0, 0.0, 4.0)))
    written.covering(look, "Man", made)
    corner = ("Weight_High", "Muscle_High")

    def wide(n: int, shapes=made) -> float:
        middle = np.asarray(shapes["Middle"][n]["corners"])
        return float(np.linalg.norm((middle + sum(np.asarray(shapes[end][n]["corners"]) - middle for end in corner))[:, :2], axis=1).min())

    was = {which: [piece[which] for piece in pieces] for which in radius}
    assert wide(1, was) < wide(0, was) < 15.0                    # the body is 15 there
    assert wide(0) > 15.0 + 0.2 and wide(1) > wide(0) + 0.02 and wide(2) - wide(1) == pytest.approx(wide(2, was) - wide(1, was), abs=0.1)
    assert all(np.array_equal(made["Middle"][n]["corners"], pieces[n]["Middle"]["corners"]) for n in range(3))
    plate = np.linalg.norm(np.asarray(made["Weight_High"][1]["corners"])[::5, :2], axis=1)
    assert np.abs(plate - np.roll(plate, 1)).max() < 0.04        # shifted and grown as one: no dent from one point to the next (the push is 0.87)


def a_figure(radius: dict, pieces: dict) -> tuple:
    """Round bodies of `radius`, and rings `name: (kind, cm off the skin at the middle, and at each end)` round them."""
    bodies = {which: ring(72, 13, wide, 20.0) for which, wide in radius.items()}
    made = {which: [dict(ring(40, 5, wide + (middle if which == "Middle" else end), 6.0), name=name, kind=kind, bone="spine_03", slot="Chest")
                    for name, (kind, middle, end) in pieces.items()] for which, wide in radius.items()}
    skin = np.array([(a, b, c) for face in bodies["Middle"]["faces"] for a, b, c in ((face[0], face[1], face[2]), (face[0], face[2], face[3]))])
    return made, {which: types.SimpleNamespace(corners=body["corners"] - (0.0, 0.0, 4.0), faces=skin) for which, body in bodies.items()}


def wide_of(made: dict, n: int, place=()) -> np.ndarray:
    middle = np.asarray(made["Middle"][n]["corners"])
    return np.linalg.norm((middle + sum(np.asarray(made[end][n]["corners"]) - middle for end in place))[:, :2], axis=1)


def test_a_cloth_the_look_names_gives_way_under_its_plate_and_the_plate_stays(monkeypatch):
    radius = {"Middle": 10.0, "Weight_Low": 9.0, "Weight_High": 12.0, "Muscle_Low": 9.5, "Muscle_High": 12.0}
    given, bodies = a_figure(radius, {"mail mantle": ("mail", 1.5, 1.4), "collar plate 1": ("plate", 2.3, 1.7)})        # added up 1.3 and 1.1 off the skin
    monkeypatch.setattr(written, "drawn_skin", lambda body, hides: body.faces)
    corner = ("Weight_High", "Muscle_High")
    assert wide_of(given, 0, corner).max() > wide_of(given, 1, corner).min()
    for gives in ({"mail mantle": ("collar plate",)}, {}):
        made = {which: [dict(piece) for piece in pieces] for which, pieces in given.items()}
        written.covering(types.SimpleNamespace(body=lambda sex, which: bodies[which], PRESSED=gives), "Man", made)
        gone = [np.abs(wide_of(made, n, corner) - wide_of(given, n, corner)).max() for n in (0, 1)]
        assert wide_of(made, 0, corner).max() < wide_of(made, 1, corner).min()
        assert (gone[0] > 0.1 and gone[1] < 1e-6) if gives else (gone[0] < 1e-6 and gone[1] > 0.1), gives


def test_what_was_made_on_an_older_skin_comes_along_and_the_helmet_stays():
    radius = {"Middle": 10.0, "Weight_Low": 9.0, "Weight_High": 12.0, "Muscle_Low": 9.5, "Muscle_High": 12.0}
    made, old = a_figure(radius, {"collar": ("plate", 1.5, 1.5), "helmet": ("plate", 1.5, 1.5), "flower": ("relief", 1.6, 1.6)})
    _, new = a_figure({which: wide - 1.0 for which, wide in radius.items()}, {})
    was = {which: [dict(piece) for piece in pieces] for which, pieces in made.items()}
    for which, pieces in made.items():
        pieces[1]["bone"] = "head"
        if which != "Middle":
            pieces[2]["corners"] = None                                    # a relief is given for the middle body alone
    written.come_along(types.SimpleNamespace(fitted_on=lambda sex, which: old[which], body=lambda sex, which: new[which]), "Man", made)
    for which in radius:
        assert wide_of(was, 0)[0] == 11.5 and np.linalg.norm(made[which][0]["corners"][:, :2], axis=1) == pytest.approx(radius[which] + 0.5, abs=0.05)
        assert np.array_equal(made[which][1]["corners"], was[which][1]["corners"])
    assert wide_of(made, 2) == pytest.approx(10.6, abs=0.05) and made["Weight_Low"][2]["corners"] is None


def test_a_body_that_grew_moves_the_pieces_and_no_place_in_their_pictures(monkeypatch):
    """The pictures are painted for the pieces as the look made them. The iron chest's were read in other places once it had come along (2026-12-31)."""
    radius = {"Middle": 10.0, "Weight_Low": 9.0, "Weight_High": 12.0, "Muscle_Low": 9.5, "Muscle_High": 12.0}
    given = {"breast": ("plate", 1.5, 1.5), "collar": ("plate", 1.5, 1.5), "crest": ("plate", 1.5, 1.5)}
    _, old = a_figure(radius, {})
    _, grown = a_figure({which: wide + 3.0 for which, wide in radius.items()}, {})
    monkeypatch.setattr(written, "drawn_skin", lambda body, hides: body.faces)

    def pieces(work, sex, which):
        some = a_figure(radius, given)[0][which]
        for piece, bone, tall in zip(some, ("spine_03", "neck_01", "head"), (1.0, 0.5, 0.8), strict=True):        # what hangs on the head stays as it is
            piece.update(bone=bone, material="Gear_Solid", corners=piece["corners"] * (1.0, 1.0, tall))
        return some

    def nets(today: dict) -> dict:
        return written.nets_to_write(types.SimpleNamespace(
            NAME="Round", SIDES={}, SIDE=4096, pieces=pieces, fitted_on=lambda sex, which: old[which], body=lambda sex, which: today[which],
            weights=lambda sex, some: (["head"], [np.ones((len(piece["corners"]), 1)) for piece in some])), None, "Man")["Chest"]

    stays, grew = nets(old), nets(grown)
    assert np.linalg.norm(grew["points"]["Middle"] - stays["points"]["Middle"], axis=1).max() > 2.5
    assert np.array_equal(grew["corners"], stays["corners"]) and np.abs(grew["uv"] - stays["uv"]).max() < 1e-12


def test_a_picture_and_a_mesh_are_named_by_look_slot_and_sex():
    assert written.names(iron, "Chest", "Man") == "SKM_Iron_Chest_Man"
    assert written.names(iron, "Chest", "Man", pa.SOLID, "Color") == "T_Iron_Chest_Man_Solid_Color"
    assert written.names(iron, "Pants", "Woman", pa.SOFT) == "MI_Iron_Pants_Woman_Soft"
    assert brought.kind_of("T_Iron_Chest_Man_Solid_Color") == "Color"


# ------------------------------------------------------------------------------------------------ the picture sets
def test_a_face_that_closes_a_ring_reads_its_picture_on_past_the_end():
    band = ring()
    band.update(picture="cord", uv=np.array([(i / 12 * 3.0, j / 2) for i in range(12) for j in range(3)]), round=np.full(36, 3.0))
    corners, places = written.triangles(band)
    assert corners.shape == (48, 3) and places.shape == (48, 3, 2)
    assert places[..., 0].max() == pytest.approx(3.0)                # the last column reaches the ring's whole length
    assert np.ptp(places[..., 0], axis=1).max() == pytest.approx(0.25)      # and no triangle runs back across the picture


def test_a_net_of_rows_without_a_picture_is_measured_in_centimetres():
    band = ring(around=12, rows=3, radius=10.0, tall=6.0)
    uv, round_ = written.net_of(band)
    step = 2 * 10.0 * np.sin(np.pi / 12)
    assert round_ == pytest.approx(12 * step)
    assert uv[:, 1].max() == pytest.approx(6.0) and uv[:, 0].max() == pytest.approx(11 * step)
    open_one = dict(band, faces=[face for face in band["faces"] if max(face) < 33 or min(face) >= 3])     # without the closing column
    assert written.net_of(open_one)[1] is None
    assert written.net_of(dict(band, faces=[(0, 1, 2)], corners=band["corners"][:3])) is None      # a triangle is no net


def test_the_rectangles_of_a_set_lie_in_its_square_and_never_on_each_other():
    groups = [{"key": ("picture", f"p{n}"), "cm": (wide, tall), "most": (4000, 4000)} for n, (wide, tall) in enumerate(((60, 30), (60, 4), (25, 25), (90, 6), (12, 40)))]
    groups.append({"key": ("point", "rim"), "cm": (0.0, 0.0), "most": (written.POINT, written.POINT)})
    dense = written.packed(groups, 1024)
    assert 5.0 < dense <= written.DENSEST
    taken = np.zeros((1024, 1024), int)
    for group in groups:
        x, y, wide, tall = group["rect"]
        assert x >= written.PAD and y >= written.PAD and x + wide + written.PAD <= 1024 and y + tall + written.PAD <= 1024
        taken[y - written.PAD:y + tall + written.PAD, x - written.PAD:x + wide + written.PAD] += 1
    assert taken.max() == 1
    assert groups[0]["rect"][2] == pytest.approx(60 * dense, abs=1.5)        # all with the same points a centimetre
    assert groups[-1]["rect"][2:] == (written.POINT, written.POINT)


def test_a_rectangle_is_never_larger_than_its_picture_has_points():
    groups = [{"key": ("picture", "small"), "cm": (50, 50), "most": (64, 64)}]
    written.packed(groups, 1024)
    assert groups[0]["rect"][2:] == (64, 64)


def test_a_place_in_a_picture_becomes_a_place_in_the_set():
    group = {"key": ("picture", "cord"), "box": (0.0, 0.0, 4.0, 1.0), "rect": (100, 200, 400, 50)}
    got = written.in_set(group, np.array([[(0.0, 0.0), (4.0, 1.0), (2.0, 0.5)]]), 1000)
    assert np.allclose(got[0], [(0.1, 0.75), (0.5, 0.8), (0.3, 0.775)], atol=1e-9)        # the picture's low edge is the rectangle's lower one
    point = written.in_set({"key": ("point", "rim"), "box": (0, 0, 1, 1), "rect": (8, 8, 8, 8)}, None, 1000)
    assert point.shape == (0, 3, 2)


def test_a_height_becomes_the_engine_s_normals_with_green_down():
    flat = written.normals_of(np.zeros((8, 8)), 0.1, 0.1)
    assert (flat == np.array((128, 128, 255), np.uint8)).all()
    rising_right = written.normals_of(np.tile(np.arange(8) * 0.1, (8, 1)), 0.1, 0.1)
    assert (rising_right[..., 0] < 100).all() and (rising_right[..., 1] == 128).all()
    rising_down = written.normals_of(np.tile(np.arange(8) * 0.1, (8, 1)).T, 0.1, 0.1)
    assert (rising_down[..., 1] < 100).all() and (rising_down[..., 0] == 128).all()
    assert (written.normals_of(np.tile(np.arange(8) * 0.1, (8, 1)), 1.0, 1.0)[..., 0] > rising_right[..., 0]).all()        # the same height over more centimetres is flatter


def test_a_picture_read_past_its_edge_comes_again_and_any_other_repeats_its_edge(tmp_path):
    stripes = np.zeros((16, 16, 4), np.uint8)
    stripes[:, :8, 0], stripes[..., 3] = 255, 255
    Image.fromarray(stripes).save(tmp_path / "stripes.png")
    twice = written.cut_of(tmp_path / "stripes.png", (0.0, 0.0, 2.0, 1.0), 32, 16, "RGBA")
    assert twice.shape == (16 + 2 * written.PAD, 32 + 2 * written.PAD, 4)
    row = twice[written.PAD + 8, written.PAD:-written.PAD, 0]
    assert row[2] > 200 and row[12] < 50 and row[18] > 200 and row[28] < 50         # red, dark, red again, dark again
    once = written.cut_of(tmp_path / "stripes.png", (0.0, 0.0, 1.0, 1.0), 16, 16, "RGBA")
    assert once[written.PAD + 8, 0, 0] > 200 and once[written.PAD + 8, -1, 0] < 50      # the pad repeats the edge it lies at


def test_a_plain_rectangle_has_its_kind_s_colour_roughness_and_metal():
    got = written.plain(iron, "plate", 32, 16, 12.0, 1)
    colour, rough, metal, strength, _ = iron.PLAIN["plate"]
    assert got["Color"].shape == (16, 32, 4) and (got["Color"][..., 3] == 255).all()
    mean = written.to_linear(got["Color"][..., :3]).mean(axis=(0, 1))
    assert mean == pytest.approx(np.array(colour), rel=0.25)
    assert (got["Masks"][..., 2] == 255 * metal).all() and abs(got["Masks"][..., 1].mean() / 255 - rough) < 0.08
    even = written.plain(iron, "gilt", 8, 8, 12.0, 1, even=True)
    assert np.ptp(even["Color"].reshape(-1, 4), axis=0).max() == 0


# ------------------------------------------------------------------------------------------------ the page and the import
def test_an_end_that_moves_nothing_is_written_with_one_point_moved():
    """The engine throws a morph target without movement away, and the import then misses it (the casque's Weight_Low)."""
    middle = np.array([(8.0, -9.0, 171.0), (1.0, 2.0, 165.0), (-3.0, 4.0, 180.0)])
    for end in (middle.copy(), middle + 0.0004):
        moved = written.never_still(end, middle).astype(np.float32) - middle.astype(np.float32)
        assert np.abs(moved).max() == pytest.approx(0.008, abs=1e-5) and np.count_nonzero(moved) == 1
        # as Blender's writer compares them: what is close is left out of the file
        assert (~np.isclose(written.never_still(end, middle).astype(np.float32), middle.astype(np.float32)).all(1)).sum() == 1
    far = middle + (0.0, 0.0, 0.02)
    assert written.never_still(far, middle) is far


def test_a_page_as_the_export_writes_it_is_taken():
    assert brought.wrong_in(page()) == []
    assert brought.root_of(page()) == "/Game/Models/PlayerGear/Iron"
    assert brought.looks_of(page()) == {"MI_Gear_Solid": (pa.SOLID, page()["meshes"]["SKM_Iron_Chest_Man"]["places"][0]["pictures"]),
                                        "MI_Gear_Soft": (pa.SOFT, page()["meshes"]["SKM_Iron_Chest_Man"]["places"][1]["pictures"]),
                                        "MI_Cover": (pa.SOFT, page()["covers"]["Chest"]["pictures"])}


@pytest.mark.parametrize(("change", "said"), [
    (lambda mesh: mesh.update(places=[]), "has the places []"),
    (lambda mesh: mesh["places"].append(dict(mesh["places"][0], place="Gear_Glass")), "has the places"),
    (lambda mesh: mesh["places"][0].update(look=""), "has no material"),
    (lambda mesh: mesh["places"][1]["pictures"].pop("Masks"), "its place Gear_Soft has no picture Masks"),
    (lambda mesh: mesh.update(morphs=list(brought.MORPHS[:3])), "four morph targets"),
    (lambda mesh: mesh.pop("bones a point"), "bones on every point"),
    (lambda mesh: mesh.update({"bones a point": [0, 4]}), "bones on every point"),
    (lambda mesh: mesh.update({"bones a point": [1, 5]}), "bones on every point"),
])
def test_what_is_wrong_with_a_page_is_said_with_the_mesh_s_name(change, said):
    told = copy.deepcopy(page())
    change(told["meshes"]["SKM_Iron_Chest_Man"])
    wrong = brought.wrong_in(told)
    assert wrong and all("SKM_Iron_Chest_Man" in one for one in wrong) and any(said in one for one in wrong), wrong


def test_a_folder_without_a_file_is_said_with_its_name(tmp_path):
    for file in brought.files_of(page()).values():
        (tmp_path / file).write_bytes(b"")
    assert brought.missing(page(), tmp_path) == []
    (tmp_path / "SKM_Iron_Chest_Man.fbx").unlink()
    (tmp_path / "T_Cover_Masks.png").unlink()
    assert brought.missing(page(), tmp_path) == ["SKM_Iron_Chest_Man.fbx", "T_Cover_Masks.png"]


def test_what_is_wrong_with_an_imported_mesh_is_said():
    assert brought.wrong_with(brought.MORPHS, [pa.SOLID, pa.SOFT], [pa.SOLID, pa.SOFT], True) == []
    wrong = brought.wrong_with(brought.MORPHS[:3], [pa.SOLID], [pa.SOLID, pa.SOFT], False)
    assert len(wrong) == 3 and "Muscle_High" in wrong[0] and "places" in wrong[1] and "skeleton" in wrong[2]


def test_the_soft_parent_takes_metal_from_the_masks_blue_and_the_linen_has_none():
    text = (TOOLS / "generate_player_clothes.py").read_text(encoding="utf-8")
    assert 'metal = g.times((seen["Masks"], "B"), g.node(unreal.MaterialExpressionScalarParameter, parameter_name=METAL, default_value=1.0))' in text
    assert "(metal, where.MP_METALLIC)" in text
    assert clothes.METAL == "Metal"


# ------------------------------------------------------------------------------------------------ what was written last on this desktop
def test_the_set_as_last_written_is_what_the_import_takes():
    if not PAGE.is_file():
        pytest.skip(f"no look was written here: {PAGE} is missing (player_gear_export.py; its folder is kept outside the repository)")
    told = json.loads(PAGE.read_text(encoding="utf-8"))
    assert brought.wrong_in(told) == [] and brought.missing(told, PAGE.parent) == []
    assert sorted((mesh["slot"], mesh["sex"]) for mesh in told["meshes"].values()) == sorted((slot, sex) for slot in written.SLOTS for sex in written.SEXES)
    for name, mesh in told["meshes"].items():
        assert mesh["triangles"] <= written.MOST, name
        for place in mesh["places"]:
            for picture in place["pictures"].values():
                assert told["pictures"][picture]["side"] <= iron.SIDES.get(mesh["slot"], iron.SIDE)
                assert Image.open(PAGE.parent / f"{picture}.png").size == (told["pictures"][picture]["side"],) * 2
    assert set(told["covers"]) == set(iron.COVERS)


def test_a_picture_laid_out_evenly_is_measured_the_same_both_ways():
    """The iron's mail and skirt came out at a quarter of their height: a fit for each way apart is misled by many small pieces turned all ways."""
    points = np.array([(0, 0, 0), (4, 0, 0), (0, 3, 0), (10, 0, 0), (10, 2, 0), (11, 0, 0)], float)
    places = np.array([[(0, 0), (0.4, 0), (0, 0.3)], [(0.5, 0), (0.7, 0.01), (0.5, 0.1)]])
    wide, tall = written.measure(points, np.array([(0, 1, 2), (3, 4, 5)]), places, even=True)
    assert wide == tall == pytest.approx(10.0, rel=0.02)


def test_what_no_face_reads_is_filled_from_beside_it_and_what_is_read_stays():
    """Black between two pieces would draw a dark seam along both as soon as the game reads a smaller level of the picture."""
    import player_iron_real as real

    picture, read = np.zeros((16, 16, 2)), np.zeros((16, 16), bool)
    picture[:, :5], picture[:, 11:] = (200, 10), (100, 30)
    read[:, :5] = read[:, 11:] = True
    full = real.without_gaps(picture, read)
    assert (full[read] == picture[read]).all()
    assert full[~read][:, 0].min() >= 100 and full[~read][:, 0].max() <= 200
    assert full[8, 5, 0] > full[8, 10, 0]
