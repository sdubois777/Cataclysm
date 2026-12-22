"""Import this project's own sounds, `game/SourceArt/Sounds/*.wav`, as sound waves under `/Game/Sounds`.

    python tools/generate_sounds.py                                   # the recordings, first
    python tools/run_editor_python.py tools/generate_sound_assets.py  # in the editor: makes the assets

An asset that is already there is replaced, so this is run again after a recording changed.
"""
import pathlib

import unreal

SOURCE = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "SourceArt" / "Sounds"
FOLDER = "/Game/Sounds"


def main() -> None:
    files = sorted(SOURCE.glob("*.wav"))
    if not files:
        raise RuntimeError(f"no .wav in {SOURCE}; run tools/generate_sounds.py first")
    tasks = []
    for path in files:
        if path.read_bytes().startswith(b"version https://git-lfs"):
            raise RuntimeError(f"{path.name} is a Git LFS pointer, not the recording; run git lfs pull")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(path), "destination_path": FOLDER, "destination_name": path.stem,
                           "automated": True, "replace_existing": True, "save": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for path in files:
        made = unreal.EditorAssetLibrary.load_asset(f"{FOLDER}/{path.stem}")
        if not isinstance(made, unreal.SoundWave):
            raise RuntimeError(f"{path.name} did not become a sound wave: {made}")
        unreal.log(f"SOUND: {path.stem}, {made.get_editor_property('duration'):.2f} s")
    unreal.log(f"SOUNDS: {len(files)} imported into {FOLDER}")


main()
