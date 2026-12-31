"""The pictures of items and the models of weapons: what each is called, which there are, and which the game's files still lack.

    python tools/item_pictures.py collect <folder with the finished pictures>
    python tools/item_pictures.py state

THE NAME SAYS WHICH ITEM IT IS: `T_Item_` and the row name of the base in `game/Data/ItemBases.csv`, as in `T_Item_Weapon_Sword_Falchion`.
`FCataclysmItemPictures::PathFor` builds the same name in the game, so a base that gets a picture needs no line of code and no row. A weapon's model is
named after its row too: `/Game/Models/Weapons/<Type>/SM_Weapon_<Base>`.

THREE STEPS LEAD INTO THE GAME, as for the skill bar's pictures. `tools/models/weapon_models.py items` makes them in Blender from the model itself;
the rings, necklaces and relics have a picture and no model in the game, and `tools/models/small_pieces.py` makes them.
`collect` puts them into `game/SourceArt/ItemPictures/`. `tools/import_item_pictures.py`, run in the editor, makes the asset in
`game/Content/Interface/ItemPictures/` and notes in `imported.json` what it was made from.
"""

from __future__ import annotations

import csv
import json
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from skill_pictures import digest  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[1]
ROWS = ROOT / "game" / "Data" / "ItemBases.csv"
SOURCE = ROOT / "game" / "SourceArt" / "ItemPictures"
RECORD = SOURCE / "imported.json"
ASSETS = ROOT / "game" / "Content" / "Interface" / "ItemPictures"
#: Dots each way. A cell is 42 to 112 dots on the screen.
SIZE = 256


def rows() -> dict[str, dict[str, str]]:
    """Every item base by its row name."""
    with ROWS.open(encoding="utf-8-sig", newline="") as file:
        return {row["Name"]: row for row in csv.DictReader(file)}


def name_for(base: str) -> str:
    return f"T_Item_{base}"


def model_for(base: str, bases=None) -> tuple[str, str]:
    """The content folder and the asset's name of a weapon's own model: `/Game/Models/Weapons/Sword`, `SM_Weapon_Falchion`."""
    def plain(words: str) -> str:
        return re.sub(r"[^A-Za-z0-9]", "", words)

    row = (bases or rows())[base]
    kind = plain(row["WeaponType"].replace("2H", "TwoHanded"))
    return f"/Game/Models/Weapons/{kind}", "SM_Weapon_" + re.sub(r"[^A-Za-z0-9]+", "_", row["BaseName"].replace("'", ""))


def recorded() -> dict[str, str]:
    return json.loads(RECORD.read_text(encoding="utf-8")) if RECORD.exists() else {}


def to_import() -> list[str]:
    """The pictures whose asset is missing, or was made from another picture than the one that lies there now."""
    record = recorded()
    return [file.stem for file in sorted(SOURCE.glob("*.png"))
            if record.get(file.stem) != digest(file) or not (ASSETS / f"{file.stem}.uasset").exists()]


def collect(folder: pathlib.Path) -> None:
    """Takes every finished picture there is of an item base. One whose dots have not changed is left alone, to the byte."""
    from PIL import Image

    SOURCE.mkdir(parents=True, exist_ok=True)
    taken = changed = 0
    for base in rows():
        picture = folder / f"{name_for(base)}.png"
        if not picture.exists():
            continue
        image = Image.open(picture).convert("RGBA")
        if image.size != (SIZE, SIZE):
            raise SystemExit(f"{picture} has {image.size} dots and not {SIZE} by {SIZE}")
        target = SOURCE / picture.name
        taken += 1
        if not target.exists() or Image.open(target).convert("RGBA").tobytes() != image.tobytes():
            image.save(target, optimize=True)
            changed += 1
    print(f"{taken} pictures taken, {changed} new or changed, {sum(f.stat().st_size for f in SOURCE.glob('*.png')) / 1e6:.1f} MB in {SOURCE}")


def state() -> None:
    there, waiting = {file.stem for file in SOURCE.glob("*.png")}, to_import()
    print(f"{len(there)} pictures, {len(waiting)} to import: {waiting}")
    print("item bases without a picture:", ", ".join(base for base in rows() if name_for(base) not in there))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "collect":
        collect(pathlib.Path(sys.argv[2]))
    elif sys.argv[1:] == ["state"]:
        state()
    else:
        raise SystemExit(__doc__)
