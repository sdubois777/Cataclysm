"""The clothes' import script and the files it is made from: names, places and pictures agree, and what is wrong is said."""

from __future__ import annotations

import pathlib
import re
import sys

import numpy as np

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(TOOLS), str(TOOLS / "models")]
import generate_player_clothes as brought  # noqa: E402
import player_clothes_export as written  # noqa: E402
import player_clothes_game as game  # noqa: E402
import player_clothes_paint as paint  # noqa: E402


def test_the_import_asks_for_the_files_the_export_writes():
    meshes = {f"SKM_Linen_{piece}_{sex}.fbx" for piece in written.MESHES for sex in written.SEXES}
    pictures = {f"T_Linen_{sex}_{kind}.png" for sex in written.SEXES for kind in written.PICTURES.values()}
    assert set(brought.files_of().values()) == meshes | pictures
    assert brought.MORPHS == written.ENDS
    assert brought.SLOT == written.SLOT


def test_a_folder_without_a_file_is_said_with_its_name(tmp_path):
    for file in brought.files_of().values():
        (tmp_path / file).write_bytes(b"")
    assert brought.missing(tmp_path) == []
    (tmp_path / "SKM_Linen_Wraps_Man.fbx").unlink()
    assert brought.missing(tmp_path) == ["SKM_Linen_Wraps_Man.fbx"]


def test_what_is_wrong_with_a_mesh_is_said():
    assert brought.wrong_with(brought.MORPHS, ["Gear_Soft"], True) == []
    wrong = brought.wrong_with(brought.MORPHS[:3], ["Gear_Soft", "Gear_Solid"], False)
    assert len(wrong) == 3
    assert "Muscle_High" in wrong[0]


def test_the_table_of_hidden_skin_says_what_the_data_says():
    for piece, (whole, half) in brought.COVERS.items():
        assert set(whole) | set(half) <= set(brought.SKIN)
        assert not set(whole) & set(half)
        line = next(one for one in brought.__doc__.splitlines() if re.match(rf"  {piece}  ", one))
        told = [part.strip() for part in re.split(r"\s{3,}", line.strip()[len(piece):].strip())]
        assert [", ".join(whole) or "-", ", ".join(half) or "-"] == told


def test_every_piece_has_a_look_and_a_tint_of_its_own():
    assert set(brought.TINTS) == set(brought.PIECES)
    for tint in brought.TINTS.values():
        assert len(tint) == 3
        assert all(0.0 < share < 1.0 for share in tint)       # darker than the picture, and never black
    names = {brought.look_name(piece, sex) for piece in brought.PIECES for sex in brought.SEXES}
    assert len(names) == len(brought.PIECES) * len(brought.SEXES)
    assert "MI_Linen_Shirt_Woman" in names
    assert "MI_Linen_<Piece>_<Sex>" in brought.__doc__
    # THE GAME'S TABLE OF WORN MESHES hides what this table hides whole: the wraps nothing, the shirt the trunk.
    assert brought.COVERS["Wraps"][0] == ()
    assert brought.COVERS["Shirt"][0] == ("trunk",)
    assert brought.COVERS["Trousers"][0] == ("hips", "thighs", "knees")


def test_the_linen_has_more_red_than_green_and_more_green_than_blue_so_that_a_blue_shade_does_not_turn_it_green():
    assert brought.TINTS["Shirt"] == (0.38, 0.27, 0.19)
    assert brought.TINTS["Wraps"] == (0.50, 0.39, 0.30)
    assert brought.TINTS["Trousers"] == (0.84, 0.54, 0.44)
    for red, green, blue in (*brought.TINTS.values(), brought.UNDERCLOTHES):
        assert red > green > blue
        assert red / blue >= 1.6      # the first shirt, (0.354, 0.305, 0.243), had 1.46 and read olive in the shade


def test_the_painted_underclothes_are_one_picture_of_the_linens_colour():
    assert brought.UNDERCLOTHES == (0.30, 0.22, 0.15)
    assert [brought.as_shown(value) for value in (0.0, 0.0031308, 0.30, 0.22, 0.15, 1.0, 2.0)] == [0, 10, 149, 129, 108, 255, 255]
    file = brought.one_colour_png(brought.UNDERCLOTHES, side=4)
    assert file[:8] == b"\x89PNG\r\n\x1a\n"
    # READ BACK BY HAND: the head says 4 by 4, eight bits, colour without alpha; every row is its filter byte and four equal pixels.
    import struct
    import zlib
    parts, at = {}, 8
    while at < len(file):
        (long,), kind = struct.unpack(">I", file[at:at + 4]), file[at + 4:at + 8]
        data = file[at + 8:at + 8 + long]
        assert struct.unpack(">I", file[at + 8 + long:at + 12 + long])[0] == zlib.crc32(kind + data)
        parts[kind] = data
        at += 12 + long
    assert list(parts) == [b"IHDR", b"IDAT", b"IEND"]
    assert struct.unpack(">IIBBBBB", parts[b"IHDR"]) == (4, 4, 8, 2, 0, 0, 0)
    assert zlib.decompress(parts[b"IDAT"]) == (b"\0" + bytes((149, 129, 108)) * 4) * 4
    # BOTH PLACES OF A SKIN, and the script says that it runs after the one that makes the skins.
    assert brought.UNDERCLOTHES_PLACES == ("Underwear_Body_BaseColor", "Underwear_Chest_BaseColor")
    assert "AFTER `tools/generate_player_looks.py`" in brought.__doc__


def test_every_piece_gets_a_place_of_its_own_in_the_picture():
    sizes = [np.array(s, float) for s in ((52, 68), (52, 68), (60, 70), (60, 70), *[(33, 6)] * 28)]
    places, fine = paint.packed(sizes, 2048)
    taken = np.zeros((2048, 2048), np.uint8)
    for k, (x, y) in places.items():
        w, h = (int(np.ceil(s * fine)) + 2 * paint.EDGE for s in sizes[k])
        assert x + w <= 2048
        assert y + h <= 2048
        taken[y: y + h, x: x + w] += 1
    assert taken.max() == 1
    assert fine > 8


def test_a_place_in_the_flat_piece_is_found_in_the_picture():
    places = {"size": 1000, "0_from": np.array([100, 200]), "0_per": 10.0, "0_u": np.array([0.0, 2, 4]), "0_v": np.array([2.0, 5]), "0_below": 2.0}
    at = paint.in_picture(places, np.array([[[0, 0, 0], [0, 1, 2], [0, -2, 1]]], float))[0]
    assert np.allclose(at, [[0.1, 0.22], [0.14, 0.25], [0.12, 0.2]])      # the last one lies in the fringe, two rows under the hem


def test_a_face_turned_in_is_noticed():
    points = np.array([[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0]], float)
    up, own = np.tile([0, 0, 1.0], (4, 1)), np.arange(4)
    assert game.facing(points, np.array([[0, 1, 2, 3]]), points, up, own) == 1.0
    assert game.facing(points, np.array([[3, 2, 1, 0]]), points, up, own) == 0.0
