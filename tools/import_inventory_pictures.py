"""Makes the assets of the inventory's own pictures and of the pieces' pictures in their own shapes. Run inside the Unreal editor:

    python tools/run_editor_python.py tools/import_inventory_pictures.py

EACH ONCE, by the same rule as the skill bar's pictures: see `tools/import_skill_pictures.py`. The five of the screen are drawn at the size they
are made in, so they have no smaller copies; a piece has them.
"""

from __future__ import annotations

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import inventory_pictures  # noqa: E402
from import_skill_pictures import bring  # noqa: E402

AT_ITS_SIZE = {"mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, "filter": unreal.TextureFilter.TF_BILINEAR}


def main() -> None:
    for folder, game in inventory_pictures.FOLDERS.items():
        record = inventory_pictures.recorded(folder)
        waiting = inventory_pictures.to_import(folder)
        there = {file.stem for file in folder.glob("*.png")}
        try:
            for name in waiting:
                file = folder / f"{name}.png"
                bring(name, file, game, inventory_pictures.size_of(file), AT_ITS_SIZE if folder == inventory_pictures.SCREEN else None)
                record[name] = inventory_pictures.digest(file)
        finally:
            kept = {name: record[name] for name in sorted(record) if name in there}
            (folder / "imported.json").write_text(json.dumps(kept, indent=2) + "\n", encoding="utf-8", newline="\n")
        unreal.log(f"InventoryPictures: DONE {game}, {len(waiting)} made, {len(there) - len(waiting)} left alone")


if __name__ == "__main__":
    main()
