"""The inventory's pictures: every piece that is not square has one in its own shape, and the panel's sunk places are the slots' places."""

import pathlib
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import inventory_pictures  # noqa: E402
import item_pictures  # noqa: E402

WIDGET = inventory_pictures.INTERFACE / "CataclysmInventoryWidget.cpp"


def opened(file):
    from PIL import Image

    if file.stat().st_size < 200:
        pytest.skip("git LFS has not fetched the pictures, so there is only a pointer to each")
    return Image.open(file).convert("RGBA")


def test_every_piece_with_a_picture_that_is_not_square_has_one_in_its_own_shape():
    wanted = {inventory_pictures.name_for(base) for base, row in item_pictures.rows().items()
              if len(set(inventory_pictures.cells_of(row))) == 2 and (item_pictures.SOURCE / f"{item_pictures.name_for(base)}.png").exists()}
    assert len(wanted) >= 21
    there = {file.stem for file in inventory_pictures.GRID.glob("*.png")}
    assert there == wanted, "run python tools/inventory_pictures.py grid <the folder of tools/models/grid_pictures.py>"


def test_a_shaped_picture_has_its_cells_dots_and_fills_them():
    rows = item_pictures.rows()
    for file in inventory_pictures.GRID.glob("*.png"):
        image = opened(file)
        cells = inventory_pictures.cells_of(rows[file.stem.removeprefix("T_Grid_")])
        assert image.size == inventory_pictures.size_of(file) == inventory_pictures.DOTS[cells], file.name
        left, top, right, bottom = image.getchannel("A").point(lambda value: 255 * (value > 60)).getbbox()
        # IN PIXELS OF THE SCREEN AT 1080 LINES, 48 a cell: 3 free on each side of its longer way, and a dot or two that are nearly clear
        free = min((image.width - right + left) / image.width * 48 * cells[0], (image.height - bottom + top) / image.height * 48 * cells[1])
        assert free <= 10, f"{file.name} leaves {free:.0f} pixels of its cells empty on its longer way"
        assert image.getpixel((1, 1))[3] == 0, f"{file.name} has a ground of its own"


def test_every_shape_a_base_can_have_has_its_dots():
    shapes = {inventory_pictures.cells_of(row) for row in item_pictures.rows().values()}
    assert {shape for shape in shapes if shape[0] != shape[1]} <= set(inventory_pictures.DOTS)


def test_the_panels_sunk_places_are_where_the_slots_are():
    """A slot moved in the C++ without the panel made again would hang beside its own hole."""
    lengths, slots, _ = inventory_pictures.screen_numbers()
    over, cell = round(lengths["PanelPictureOverPx"]), round(lengths["CellPx"])
    panel = opened(inventory_pictures.SCREEN / "T_Inventory_Panel.png")
    assert panel.size == (round(lengths["PanelWidthPx"]) + 2 * over, round(lengths["PanelHeightPx"]) + 2 * over)
    for x, y, wide, high in slots:
        left, top = round(x) + over, round(y) + over
        for at in ((left, top), (left + wide * cell - 1, top), (left, top + high * cell - 1), (left + wide * cell - 1, top + high * cell - 1)):
            assert panel.getpixel(at)[:3] == (3, 4, 5), f"no sunk edge at {at} for the slot at {x}, {y}: run python tools/inventory_pictures.py screen"


def test_the_veil_round_the_figure_is_as_large_as_its_place_and_clear_in_the_middle():
    _, _, (left, top, right, bottom) = inventory_pictures.screen_numbers()
    veil = opened(inventory_pictures.SCREEN / "T_Inventory_Veil.png")
    assert veil.size == (right - left, bottom - top)
    assert veil.getpixel((0, 300))[3] == veil.getpixel((200, 0))[3] == 255 and veil.getpixel((veil.width // 2, veil.height // 2))[3] == 0


def test_the_grid_has_its_lines_between_the_cells():
    lengths, _, _ = inventory_pictures.screen_numbers()
    cell = round(lengths["CellPx"])
    grid = opened(inventory_pictures.SCREEN / "T_Inventory_Grid.png")
    assert grid.size == (20 * cell, 12 * cell)
    for column in range(1, 20):
        line, beside = (sum(grid.getpixel((column * cell + side, 100))[:3]) for side in (0, 1))
        assert line < beside, f"no line before column {column}"


def test_the_widget_asks_for_the_five_pictures_there_are():
    code = WIDGET.read_text(encoding="utf-8")
    there = {file.stem for file in inventory_pictures.SCREEN.glob("*.png")}
    assert len(there) == 5
    for name in there:
        assert f"/Game/Interface/Inventory/{name}.{name}" in code, name


def test_every_asset_is_made_from_the_picture_that_lies_there():
    for folder, game in inventory_pictures.FOLDERS.items():
        waiting = inventory_pictures.to_import(folder)
        assert not waiting, f"{waiting}: run python tools/run_editor_python.py tools/import_inventory_pictures.py"
        assets = inventory_pictures.ROOT / "game" / "Content" / game.removeprefix("/Game/")
        assert {file.stem for file in assets.glob("*.uasset")} == {file.stem for file in folder.glob("*.png")}
