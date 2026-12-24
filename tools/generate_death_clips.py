"""Make the clips of Death's servants from the key poses in `tools/own_bodies_death.py`.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/generate_death_clips.py

They go into `/Game/Models/DeathServants/Clips`, on the player's skeleton, whose bones the servants stand on. They are ours, so they are in
git. A clip with a blow carries the marker the game waits for. A SECOND RUN WRITES INTO THE SAME CLIPS. `CATACLYSM_CLIPS="AS_Husk_Strikes AS_Husk_Flinches"` writes only those.

THE SKELETON MAY BE SET TO TAKE ONLY THE TURNING of most bones out of a clip. That does not matter for a body that holds together. For one that
falls apart it does, so the run says how many bones are set so, and each clip is read back without that setting.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
import own_bodies_death as dead  # noqa: E402
import own_movements  # noqa: E402

FOLDER = "/Game/Models/DeathServants/Clips"
MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"
PER_SECOND = 60
MARKER_TRACK = "Cataclysm"


def seen(pose, bone):
    there = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
    place, turned = there.translation, there.rotation
    return (place.x, place.y, place.z), (turned.x, turned.y, turned.z, turned.w)


def clip_named(name, skeleton, mesh):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(f"{path}.{name}")
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", skeleton)
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.AnimSequence, factory)
    if not made:
        raise RuntimeError(f"{name} was not made")
    return made


def at_rest(skeleton, clip):
    """The rest pose of the skeleton, and each bone's parent."""
    pose = unreal.AnimPoseExtensions.get_reference_pose(skeleton)
    base, parents = {}, {}
    for bone in map(str, unreal.AnimPoseExtensions.get_bone_names(pose)):
        base[bone] = seen(pose, bone)
        path = [str(one) for one in unreal.AnimationLibrary.find_bone_path_to_root(clip, bone)]
        parents[bone] = path[1] if len(path) > 1 else None
    # THE ARITHMETIC'S OWN FIGURES were worked out on this pose. Another skeleton would hold the sword and the stone askew.
    pelvis, knuckle = base["pelvis"][0], own_movements.less(base["index_01_r"][0], base["pinky_01_r"][0])
    sword = own_movements.turned(base["hand_r"][1], dead.SWORD)
    if abs(pelvis[2] - 95.9) > 0.5 or own_movements.dot(own_movements.unit(knuckle), sword) < 0.999:
        raise RuntimeError(f"this is not the rest pose the servants were made on: the pelvis at {pelvis}, the sword along {sword}")
    return base, parents


def write(name, base, parents, skeleton, mesh):
    wanted = dead.CLIPS[name]
    clip = clip_named(name, skeleton, mesh)
    frames = round(wanted["seconds"] * PER_SECOND)
    whole = [dead.as_a_clip_keeps_it(dead.pose(base, parents, name, frame / PER_SECOND), base, parents) for frame in range(frames + 1)]
    against = [own_movements.local(one, parents) for one in whole]
    control = clip.get_editor_property("controller")
    control.open_bracket("a servant's movement", False)
    control.remove_all_bone_tracks(False)
    control.set_frame_rate(unreal.FrameRate(PER_SECOND, 1), False)
    control.set_number_of_frames(unreal.FrameNumber(frames), False)
    for bone in base:
        if not control.add_bone_curve(bone, False):
            raise RuntimeError(f"{name}: no track for {bone}")
        places = [unreal.Vector(*one[bone][0]) for one in against]
        turns = [unreal.Quat(*one[bone][1]) for one in against]
        if not control.set_bone_track_keys(bone, places, turns, [unreal.Vector(1.0, 1.0, 1.0)] * (frames + 1), False):
            raise RuntimeError(f"{name}: {bone} took no keys")
    control.close_bracket(False)
    if wanted["strike"] is not None:
        unreal.AnimationLibrary.add_animation_notify_track(clip, MARKER_TRACK, unreal.LinearColor(1.0, 0.4, 0.1, 1.0))
        unreal.AnimationLibrary.remove_animation_notify_events_by_track(clip, MARKER_TRACK)
        unreal.AnimationLibrary.add_animation_notify_event(clip, MARKER_TRACK, wanted["strike"], unreal.CataclysmSwingConnectsNotify)
    if not unreal.EditorAssetLibrary.save_asset(f"{FOLDER}/{name}", only_if_is_dirty=False):
        raise RuntimeError(f"{name} was not saved")

    # READ BACK FROM THE CLIP, not from the figures it was made from, and as it is stored.
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property("should_retarget", False)
    farthest, where = 0.0, ""
    for frame in range(0, frames + 1, 3):
        there = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, frame / PER_SECOND, options)
        for bone in base:
            off = dead.far(seen(there, bone)[0], whole[frame][bone][0])
            farthest, where = max((farthest, where), (off, f"{bone} in picture {frame}"))
    unreal.log(f"DEATH CLIP| {name}: {clip.get_play_length():.3f} s, at most {farthest:.2f} cm from its poses ({where})")
    if farthest > 1.0 or abs(clip.get_play_length() - wanted["seconds"]) > 0.001:
        raise RuntimeError(f"{name} does not hold the poses it was made from")


def main():
    mesh = unreal.load_asset(MESH)
    skeleton = mesh.get_editor_property("skeleton")
    only = os.environ.get("CATACLYSM_CLIPS", "").split()
    if unknown := set(only) - set(dead.CLIPS):
        raise RuntimeError(f"there are no such clips: {sorted(unknown)}")
    names = sorted(only or dead.CLIPS)
    base, parents = at_rest(skeleton, clip_named(names[0], skeleton, mesh))
    for name in names:
        write(name, base, parents, skeleton, mesh)
    unreal.log(f"DEATH CLIP| DONE: {len(names)} clips made on {len(base)} bones.")


if __name__ == "__main__":
    main()
