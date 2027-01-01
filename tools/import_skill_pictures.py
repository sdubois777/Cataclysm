"""Makes the skill bar's picture assets out of `game/SourceArt/SkillPictures/`. Run inside the Unreal editor:

    python tools/run_editor_python.py tools/import_skill_pictures.py

EACH ONCE. A picture whose asset is there and was made from the very file that lies there now is left alone, because two imports of one file
never give the same bytes and every changed `.uasset` is a binary file in git LFS that nobody can review. `imported.json` beside the pictures
holds the SHA-256 of the file each asset was made from, as `game/Data/datatable_asset_sources.json` does for the tables;
`tools/tests/test_skill_pictures.py` compares them. Only what reached the disk goes into it.

An asset whose picture is gone is NOT deleted here. The test names it.
"""

from __future__ import annotations

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import skill_pictures  # noqa: E402

FOLDER = "/Game/Interface/SkillPictures"
#: What makes a small picture out of a large one look right: it is drawn at 42 to 112 dots, so it needs its smaller copies, and never waits for them.
SETTINGS = {
    "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
    "compression_settings": unreal.TextureCompressionSettings.TC_BC7,
    "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
    "filter": unreal.TextureFilter.TF_TRILINEAR,
    "address_x": unreal.TextureAddress.TA_CLAMP,
    "address_y": unreal.TextureAddress.TA_CLAMP,
    "srgb": True,
    "never_stream": True,
}


def stop(why: str) -> None:
    unreal.log_error(why)
    raise SystemExit(1)


def bring(name: str, file: pathlib.Path, folder: str = FOLDER, size: tuple[int, int] = (skill_pictures.SIZE, skill_pictures.SIZE),
          other: dict | None = None) -> None:
    """One picture into one asset, with `SETTINGS`. The items' and the inventory's come in by it too; `other` settings go before."""
    task = unreal.AssetImportTask()
    for key, value in {"filename": str(file), "destination_path": folder, "destination_name": name,
                       "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(f"{folder}/{name}")
    if not isinstance(texture, unreal.Texture2D):
        stop(f"{file} was not imported")
    if (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) != size:
        stop(f"{name} has {texture.blueprint_get_size_x()} by {texture.blueprint_get_size_y()} dots")
    for key, value in {**SETTINGS, **(other or {})}.items():
        texture.set_editor_property(key, value)
        if texture.get_editor_property(key) != value:
            stop(f"{name}: {key} did not take the value {value!r}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False):
        stop(f"Could not save {name}")


def main() -> None:
    record = skill_pictures.recorded()
    waiting = skill_pictures.to_import()
    there = {file.stem for file in skill_pictures.SOURCE.glob("*.jpg")}
    unreal.log(f"SkillPictures: {len(there)} pictures, {len(waiting)} to import")
    try:
        for name in waiting:
            bring(name, skill_pictures.SOURCE / f"{name}.jpg")
            record[name] = skill_pictures.digest(skill_pictures.SOURCE / f"{name}.jpg")
            unreal.log(f"SkillPictures: made {name}")
    finally:
        kept = {name: record[name] for name in sorted(record) if name in there}
        skill_pictures.RECORD.write_text(json.dumps(kept, indent=2) + "\n", encoding="utf-8", newline="\n")
    unreal.log(f"SkillPictures: done, {len(waiting)} made, {len(there) - len(waiting)} left alone")


if __name__ == "__main__":
    main()
