"""Write the Siege Commander's own movements onto the skeleton of the body he wears (`tools/commander_movements.py` works out the poses).

    python tools/run_editor_python.py tools/generate_commander_clips.py

Runs inside the Unreal editor, in a checkout that has the pack. A clip lies on the pack's own skeleton and holds its measures, so it is NOT IN GIT:
`game/Content/EnemyMovementsFromPacks/Commander_*`, beside the kneeling of the other creatures. Without them he moves as the Gunner does.
His walk is the pack's run with his own arms and a straighter back. A second run writes into the same clips. Each is read back and compared with its poses.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
import commander_movements as moves  # noqa: E402
import generate_kneeling as kneel  # noqa: E402
import generate_own_movements  # noqa: E402
import own_movements as own  # noqa: E402
import write_rest_poses  # noqa: E402

FOLDER, PER_SECOND = kneel.FROM_PACKS, generate_own_movements.PER_SECOND
BODY, MOVEMENTS = write_rest_poses.BODIES["Gunner"]


def put(name, whole, parents, sizes, skeleton, mesh):
    clip = generate_own_movements.the_clip(FOLDER, name, skeleton, mesh)
    generate_own_movements.put_keys(clip, name, [own.local(one, parents) for one in whole], sizes)
    moments = range(0, len(whole), 6)
    worst = kneel.farthest([kneel.places(clip, frame, mesh, list(parents)) for frame in moments], [whole[frame] for frame in moments])
    lasts = (len(whole) - 1) / PER_SECOND
    unreal.log(f"COMMANDER CLIP| {name}: {clip.get_play_length():.3f} s, off its poses at most (cm) {kneel.said(worst)}")
    if worst[0][0] > 1.0 or abs(clip.get_play_length() - lasts) > 0.001:
        kneel.take_away(name)
        raise RuntimeError(f"{name} does not hold the poses it was made from ({kneel.said(worst)})")
    if not unreal.EditorAssetLibrary.save_asset(f"{FOLDER}/{name}", only_if_is_dirty=False):
        raise RuntimeError(f"{name} was not saved")


def main():
    mesh, run = unreal.load_asset(BODY), unreal.load_asset(f"{MOVEMENTS}/Jog_Fwd")
    if not isinstance(mesh, unreal.SkeletalMesh) or not isinstance(run, unreal.AnimSequence):
        raise RuntimeError(f"no body at {BODY}, or no run beside it")
    skeleton, bones = mesh.get_editor_property("skeleton"), write_rest_poses.rest_pose(unreal, mesh)
    parents = {bone["name"]: bone["parent"] for bone in bones}
    base = {bone["name"]: (tuple(bone["body"]["at"]), own.unit(tuple(bone["body"]["turn"]))) for bone in bones}
    sizes = {bone["name"]: bone["own"]["size"] for bone in bones if any(abs(one - 1.0) > 0.001 for one in bone["own"]["size"])}
    if missing := [bone for bone in moves.NEEDS if bone not in base]:
        raise RuntimeError(f"his body has no {missing}")
    for name, told in moves.CLIPS.items():
        frames = round(told["seconds"] * PER_SECOND)
        put(name, [moves.pose(base, parents, name, frame / PER_SECOND) for frame in range(frames + 1)], parents, sizes, skeleton, mesh)
    # HE WALKS WITH A BOUGHT RUN'S LEGS.
    long = run.get_play_length()
    frames = round(long * PER_SECOND)
    whole = [moves.walks({**base, **kneel.pose_of_moment(run, long * frame / frames, parents, mesh)}, parents, frame / frames) for frame in range(frames + 1)]
    put(moves.WALK, whole, parents, sizes, skeleton, mesh)
    unreal.log(f"COMMANDER CLIP| DONE: {len(moves.CLIPS) + 1} clips on {len(base)} bones")


if __name__ == "__main__":
    main()
