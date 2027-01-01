"""Every picture of an item belongs to a base, every weapon with a model of its own has one, and the assets are made from the pictures that lie there."""

import csv
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import item_pictures  # noqa: E402

GAME = item_pictures.ROOT / "game" / "Source" / "Cataclysm" / "Interface"


def pictures():
    return {file.stem for file in item_pictures.SOURCE.glob("*.png")}


def own_models():
    """The weapon bases that are drawn with a model made after their own row's name."""
    bases = item_pictures.rows()
    with (item_pictures.ROOT / "game" / "Data" / "WeaponMeshes.csv").open(encoding="utf-8-sig", newline="") as file:
        return {row["Name"]: row for row in csv.DictReader(file) if row["Mesh"] == "/".join(item_pictures.model_for(row["Name"], bases))}


def test_every_picture_has_an_item_base():
    left = pictures() - {item_pictures.name_for(base) for base in item_pictures.rows()}
    assert not left, f"pictures without a row in ItemBases.csv, so nothing shows them: {sorted(left)}"


def test_every_weapon_with_a_model_of_its_own_has_a_picture():
    own = own_models()
    assert len(own) == 70, sorted(own)
    missing = {base for base in own if item_pictures.name_for(base) not in pictures()}
    assert not missing, f"no picture in {item_pictures.SOURCE} for {sorted(missing)}"


def test_every_weapon_with_a_model_of_its_own_is_held_as_it_was_made():
    """The models are made as the hand holds them: at their grip, along +Z, at their size. A turn or a scale in the table would be a second truth.
    THE SHIELDS ALONE are made upright, and their row lays them on the arm."""
    for base, row in own_models().items():
        assert float(row["Scale"]) == 1, base
        held = [float(row[key]) for key in row if key.startswith("Grip")]
        assert held[3:] == [42.7, -22.2, -109.9] if base.startswith("Weapon_Shield") else held == [0] * 6, base
        folder, name = item_pictures.model_for(base)
        assert (item_pictures.ROOT / "game" / "Content" / folder.removeprefix("/Game/") / f"{name}.uasset").is_file(), base


def test_no_two_weapons_would_share_a_model():
    bases = item_pictures.rows()
    models = [item_pictures.model_for(base, bases) for base, row in bases.items() if row["Slot"] == "Weapon"]
    assert len(models) == len(set(models)) == 70
    assert item_pictures.model_for("Weapon_Greatsword_Executioners_Sword", bases) == ("/Game/Models/Weapons/Greatsword", "SM_Weapon_Executioners_Sword")
    assert item_pictures.model_for("Weapon_Two_Handed_Crossbow", bases) == ("/Game/Models/Weapons/TwoHandedCrossbow", "SM_Weapon_Two_Handed_Crossbow")


def test_every_asset_is_made_from_the_picture_that_lies_there():
    waiting = item_pictures.to_import()
    assert not waiting, f"not in the game's files as they are now: {waiting}. Run python tools/run_editor_python.py tools/import_item_pictures.py"
    left = {file.stem for file in item_pictures.ASSETS.glob("*.uasset")} - pictures()
    assert not left, f"assets whose picture is gone, delete them: {sorted(left)}"


def test_every_picture_fills_its_square_and_has_no_ground():
    """Lower left to upper right, touching all four sides, on nothing: a picture with a ground would hide the cell's own."""
    from PIL import Image

    for file in item_pictures.SOURCE.glob("*.png"):
        if file.stat().st_size < 200:
            pytest.skip("git LFS has not fetched the pictures, so there is only a pointer to each")
        with Image.open(file) as image:
            assert image.size == (item_pictures.SIZE, item_pictures.SIZE) and image.mode == "RGBA", file.name
            seen = image.getchannel("A").point(lambda value: 255 * (value > 60))
            left, top, right, bottom = seen.getbbox()
            assert max(right - left, bottom - top) > 0.9 * item_pictures.SIZE, (file.name, seen.getbbox())
            assert image.getpixel((2, 2))[3] == image.getpixel((253, 253))[3] == 0, f"{file.name} is not clear in its corners"


def test_the_game_makes_the_same_name():
    code = (GAME / "CataclysmItemPictures.cpp").read_text(encoding="utf-8")
    path = re.search(r'TEXT\("(/Game/[^"]+)"\)', code).group(1)
    assert path.replace("%s", "Weapon_Sword") == "/Game/Interface/ItemPictures/{0}.{0}".format(item_pictures.name_for("Weapon_Sword"))
