"""Let the root of every clip made from a hero pack turn with the clip's hips, as our own clips' roots do.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/turn_roots_of_bought_movements.py

While the player runs, the legs are the run's, and `ABP_Player` turns them with the clip's root (`UCataclysmAnimationAuthoring::LetTheLegsWalkUnderTheSlot`).
A clip carried over from a pack keeps its root still, so its full turn was made at the waist alone. Standing nothing changes: every other bone stays where
it is. `generate_player_movements.py` does this to each clip it makes. A SECOND RUN CHANGES NOTHING, so it may be run over clips that are there.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
import generate_own_movements as makes  # noqa: E402
import own_movements  # noqa: E402

FOLDER = "/Game/PlayerMovementsFromPacks"


def turn_the_root(clip):
    """Writes the clip anew with its root turned, and answers how far at most. One whose hips never turn far is left alone. Does not save."""
    name = clip.get_name()
    frames = round(clip.get_play_length() * makes.PER_SECOND)
    options = unreal.AnimPoseEvaluationOptions()
    whole, parents = [], {}
    for frame in range(frames + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, min(frame / makes.PER_SECOND, clip.get_play_length()), options)
        at = {}
        for bone in map(str, unreal.AnimPoseExtensions.get_bone_names(pose)):
            there = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
            if (there.scale3d - unreal.Vector(1.0, 1.0, 1.0)).length() > 0.01:
                raise RuntimeError(f"{name}: {bone} is not its own size, and this would lose it")
            at[bone] = ((there.translation.x, there.translation.y, there.translation.z), (there.rotation.x, there.rotation.y, there.rotation.z, there.rotation.w))
            if bone not in parents:
                path = [str(one) for one in unreal.AnimationLibrary.find_bone_path_to_root(clip, bone)]
                parents[bone] = path[1] if len(path) > 1 else None
        whole.append(at)
    turns = [own_movements.root_of_a_bought_clip(at) for at in whole]
    most = max(map(abs, turns))
    if most > 1.0:
        for at, degrees in zip(whole, turns, strict=True):
            at["root"] = (at["root"][0], own_movements.turn(own_movements.TO_THE_LEFT, degrees))
        makes.put_keys(clip, name, [own_movements.local(at, parents) for at in whole])
    return most


def main():
    for path in unreal.EditorAssetLibrary.list_assets(FOLDER, recursive=False):
        clip = unreal.load_asset(path)
        if isinstance(clip, unreal.AnimSequence):
            most = turn_the_root(clip)
            if most > 1.0 and not unreal.EditorAssetLibrary.save_asset(path.split(".")[0], only_if_is_dirty=False):
                raise RuntimeError(f"{clip.get_name()} was not saved")
            unreal.log(f"ROOTS| {clip.get_name()}: turned {most:.0f} degrees at most")
    unreal.log("ROOTS| DONE")


if __name__ == "__main__":
    main()
