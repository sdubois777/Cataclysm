"""Give the game every picture of the clips our scripts wrote before 2026-12-24.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/pack_every_picture.py

Those clips are made at 60 pictures a second and were packed at 30. This changes nothing but that, and saves only what it changed. A clip that
is written anew needs it no more: `put_keys` in `tools/generate_own_movements.py` does the same.
"""
import unreal

FOLDERS = ("/Game/Characters/Mannequins/Anims/Skills", "/Game/Models/DeathServants/Clips",
           # MADE FROM ART PACKS, so not in git and only where the packs are.
           "/Game/EnemyMovementsFromPacks", "/Game/PlayerMovementsFromPacks")


def main():
    changed = seen = 0
    for folder in filter(unreal.EditorAssetLibrary.does_directory_exist, FOLDERS):
        for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=True):
            clip = unreal.load_asset(path)
            if not isinstance(clip, unreal.AnimSequence):
                continue
            seen += 1
            before = clip.get_play_length()
            if not unreal.CataclysmAnimationAuthoring.pack_every_picture_of(clip):
                raise RuntimeError(f"{path} is not packed at the rate it was made at")
            if abs(clip.get_play_length() - before) > 0.0001:
                raise RuntimeError(f"{path} is {clip.get_play_length()} s long and was {before} s")
            changed += unreal.EditorAssetLibrary.save_loaded_asset(clip, only_if_is_dirty=True)
    unreal.log(f"EVERY PICTURE| DONE: {seen} clips, {changed} saved. Not here: {[f for f in FOLDERS if not unreal.EditorAssetLibrary.does_directory_exist(f)]}")
    if not seen:
        raise RuntimeError("no clip was found")


if __name__ == "__main__":
    main()
