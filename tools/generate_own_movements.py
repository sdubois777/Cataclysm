"""Make the clips that no bought pack has, on the player's skeleton, from the key poses in `tools/own_movements.py`
and the files `tools/own_movements_<damage type>.py`.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/generate_own_movements.py

They are ours, so they are in git: `game/Content/Characters/Mannequins/Anims/Skills/`. Each begins and ends in the first pose of
`MM_Idle`, and carries the marker its blow waits for. The poses go to `game/Saved/PlayerMovements/own.json`, which
`tools/draw_player_movements.py` draws. A SECOND RUN WRITES INTO THE SAME CLIPS.
"""
import json
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
import own_movements  # noqa: E402

FOLDER = "/Game/Characters/Mannequins/Anims/Skills"
STANDS = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"
MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"
GRIP = "HandGrip_R"
PER_SECOND = 60
MARKER_TRACK = "Cataclysm"


def standing():
    """The pose the clips are bent from, and each bone's parent."""
    clip = unreal.load_asset(STANDS)
    first = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, 0.0, unreal.AnimPoseEvaluationOptions())
    base, parents = {}, {}
    for bone in map(str, unreal.AnimPoseExtensions.get_bone_names(first)):
        there = unreal.AnimPoseExtensions.get_bone_pose(first, bone, unreal.AnimPoseSpaces.WORLD)
        place, turned = there.translation, there.rotation
        base[bone] = ((place.x, place.y, place.z), (turned.x, turned.y, turned.z, turned.w))
        path = [str(one) for one in unreal.AnimationLibrary.find_bone_path_to_root(clip, bone)]
        parents[bone] = path[1] if len(path) > 1 else None
    return base, parents


def blade_in_the_hand(mesh):
    """Which way a weapon points, in the space of the right hand: along the grip socket's +Z (`UCataclysmWeaponMeshes`)."""
    socket = mesh.find_socket(GRIP)
    if not socket or str(socket.get_editor_property("bone_name")) != "hand_r":
        raise RuntimeError(f"{GRIP} is not on hand_r")
    q = socket.get_editor_property("relative_rotation").quaternion()
    return own_movements.turned((q.x, q.y, q.z, q.w), (0.0, 0.0, 1.0))


def the_clip(folder, name, skeleton, mesh):
    """The clip of that name, made if there is none, so that a second run writes into the same one."""
    path = f"{folder}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(f"{path}.{name}")
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", skeleton)
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.AnimSequence, factory)


def put_keys(clip, name, against, sizes=None):
    """Writes the whole clip: `against` holds, for each frame, every bone's place and turn within the bone above; `sizes` those that are not 1.

    EVERY ROTATION IS BROUGHT TO LENGTH 1. A clip stores three angles, and for a bone that points straight up or down the engine finds them only from such a
    rotation (`FQuat::Rotator`); from one that was rounded it lost the tilt, and what hangs on that bone was drawn up to six metres away (2026-12-24)."""
    frames = len(against) - 1
    control = clip.get_editor_property("controller")
    control.open_bracket("own movement", False)
    control.remove_all_bone_tracks(False)
    control.set_frame_rate(unreal.FrameRate(PER_SECOND, 1), False)
    control.set_number_of_frames(unreal.FrameNumber(frames), False)
    for bone in against[0]:
        if not control.add_bone_curve(bone, False):
            raise RuntimeError(f"{name}: no track for {bone}")
        places = [unreal.Vector(*one[bone][0]) for one in against]
        turns = [unreal.Quat(*own_movements.unit(one[bone][1])) for one in against]
        if not control.set_bone_track_keys(bone, places, turns, [unreal.Vector(*(sizes or {}).get(bone, (1.0, 1.0, 1.0)))] * (frames + 1), False):
            raise RuntimeError(f"{name}: {bone} took no keys")
    control.close_bracket(False)
    # WITHOUT THIS THE GAME IS GIVEN EVERY SECOND PICTURE: the engine packs at 30 a second what a script writes at 60.
    if not unreal.CataclysmAnimationAuthoring.pack_every_picture_of(clip):
        raise RuntimeError(f"{name} is not packed at the {PER_SECOND} pictures a second it is made at")


def write(name, wanted, base, parents, blade, skeleton, mesh):
    path = f"{FOLDER}/{name}"
    clip = the_clip(FOLDER, name, skeleton, mesh)
    frames = round(wanted["seconds"] * PER_SECOND)
    whole = [own_movements.pose(base, parents, wanted["keys"], frame / PER_SECOND, blade) for frame in range(frames + 1)]
    put_keys(clip, name, [own_movements.local(one, parents) for one in whole])
    if wanted["strike"] is not None:
        unreal.AnimationLibrary.add_animation_notify_track(clip, MARKER_TRACK, unreal.LinearColor(1.0, 0.4, 0.1, 1.0))
        unreal.AnimationLibrary.remove_animation_notify_events_by_track(clip, MARKER_TRACK)
        unreal.AnimationLibrary.add_animation_notify_event(clip, MARKER_TRACK, wanted["strike"], unreal.CataclysmSwingConnectsNotify)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError(f"{name} was not saved")

    # READ BACK FROM THE CLIP, not from the figures it was made from.
    read = {}
    options = unreal.AnimPoseEvaluationOptions()
    farthest = 0.0
    for frame in range(0, frames + 1, 3):
        there = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, frame / PER_SECOND, options)
        for bone in base:
            place = unreal.AnimPoseExtensions.get_bone_pose(there, bone, unreal.AnimPoseSpaces.WORLD).translation
            read.setdefault(bone, []).append((place.x, place.y, place.z))
            farthest = max(farthest, own_movements.size(own_movements.less(read[bone][-1], whole[frame][bone][0])))
    unreal.log(f"OWN MOVEMENT| {name}: {clip.get_play_length():.3f} s, the clip is {farthest:.2f} cm from its poses at most")
    if farthest > 1.0:
        raise RuntimeError(f"{name} does not hold the poses it was made from")
    return {"seconds": wanted["seconds"], "strike": wanted["strike"], "bones": read}


def main():
    mesh = unreal.load_asset(MESH)
    base, parents = standing()
    blade = blade_in_the_hand(mesh)
    skeleton = mesh.get_editor_property("skeleton")
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Saved", "PlayerMovements")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "standing.json"), "w", encoding="utf-8") as file:
        json.dump({"base": base, "parents": parents, "blade": blade}, file)
    made = {name: write(name, wanted, base, parents, blade, skeleton, mesh) for name, wanted in own_movements.every_clip().items()}
    with open(os.path.join(folder, "own.json"), "w", encoding="utf-8") as file:
        json.dump(made, file)
    unreal.log(f"OWN MOVEMENT| DONE: {len(made)} clips made.")


if __name__ == "__main__":
    main()
