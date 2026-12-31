"""Makes the assets of the items' pictures out of `game/SourceArt/ItemPictures/`. Run inside the Unreal editor:

    python tools/run_editor_python.py tools/import_item_pictures.py

EACH ONCE, by the same rule and with the same settings as the skill bar's pictures: see `tools/import_skill_pictures.py`.
"""

from __future__ import annotations

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import item_pictures  # noqa: E402
from import_skill_pictures import bring  # noqa: E402

FOLDER = "/Game/Interface/ItemPictures"


def main() -> None:
    record = item_pictures.recorded()
    waiting = item_pictures.to_import()
    there = {file.stem for file in item_pictures.SOURCE.glob("*.png")}
    try:
        for name in waiting:
            bring(name, item_pictures.SOURCE / f"{name}.png", FOLDER)
            record[name] = item_pictures.digest(item_pictures.SOURCE / f"{name}.png")
    finally:
        kept = {name: record[name] for name in sorted(record) if name in there}
        item_pictures.RECORD.write_text(json.dumps(kept, indent=2) + "\n", encoding="utf-8", newline="\n")
    unreal.log(f"ItemPictures: DONE, {len(waiting)} made, {len(there) - len(waiting)} left alone")


if __name__ == "__main__":
    main()
