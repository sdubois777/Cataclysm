"""Make the loop in which a stunned enemy kneels, for the body of every kind, and the same for the player (`tools/kneeling.py` works out the pose).

    python tools/run_editor_python.py --allow-rendering tools/generate_kneeling.py

Runs inside the Unreal editor, in a checkout that has the packs. Without them set `KNEELING_ONLY=Player`: names of kinds, with a space between. A clip lies on a pack's own skeleton and holds its measures, so it is NOT IN GIT:
`game/Content/EnemyMovementsFromPacks/Kneel_<the body's file name>`. The one for the player's body, which the Corrupted Stalker and other enemies wear, is ours
and is in git, beside our other movements. The game finds a clip by the
name of the body that is worn (`FCataclysmKneel`), so a body without one stands as it stood. A second run writes into the same clips.
A CLIP IS SAVED ONLY WHEN IT PASSES ITS CHECK, and the one an earlier run left is taken away when it does not: a body that stands is better than a torn one.

MEASURED AS THE GAME DRAWS IT, with the body on. A skeleton says for each bone whether a clip's place is used, scaled by the bone's length, or left out for the
body's own; and it has a rest pose OF ITS OWN, which in some packs is not the body's. So each clip is told for which body it was made: then a length is scaled by 1.

OF A PACK IT READS the bones of a body at rest and one pose of its standing clip, the latter for where a bow lies in the hand. It leaves out the packs that
`write_rest_poses.py` leaves out, so the Lich, the risen dead and the Wraith have no clip yet. The Warlord needs none: a boss cannot be stunned.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
import generate_own_movements  # noqa: E402
import kneeling  # noqa: E402
import own_movements  # noqa: E402
import write_rest_poses  # noqa: E402

FROM_PACKS = "/Game/EnemyMovementsFromPacks"
BLADE = "the blade"
PER_SECOND = generate_own_movements.PER_SECOND


def standing_clip(folder, skeleton):
    """The pack's own standing clip on this skeleton: the shortest name with "idle" in it. An additive clip holds no pose of its own."""
    library = unreal.EditorAssetLibrary
    for path in sorted((one for one in library.list_assets(folder, recursive=True) if "idle" in one.rsplit("/", 1)[-1].lower()), key=lambda one: (len(one.rsplit("/", 1)[-1]), one)):
        clip = library.load_asset(path)
        if (isinstance(clip, unreal.AnimSequence) and clip.get_editor_property("skeleton") == skeleton
                and clip.get_editor_property("additive_anim_type") == unreal.AdditiveAnimationType.AAT_NONE):
            return clip
    return None


def drawn(clip, second, mesh):
    """The clip's pose as this body takes it. Without a body the engine answers for the skeleton's own rest pose, which nobody sees."""
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property("optional_skeletal_mesh", mesh)
    return unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, second, options)


def pose_of(clip, bones, mesh):
    """The clip's first pose, every bone in the space of the body."""
    first = drawn(clip, 0.0, mesh)
    known, pose = {str(one) for one in unreal.AnimPoseExtensions.get_bone_names(first)}, {}
    for bone in bones:
        if bone in known:
            numbers = write_rest_poses.numbers(unreal.AnimPoseExtensions.get_bone_pose(first, bone, unreal.AnimPoseSpaces.WORLD))
            pose[bone] = (tuple(numbers["at"]), tuple(numbers["turn"]))
    return pose


def places(clip, frame, mesh, bones):
    """Where the bones of the drawn body are at this frame."""
    there, found = drawn(clip, frame / PER_SECOND, mesh), {}
    for bone in bones:
        place = unreal.AnimPoseExtensions.get_bone_pose(there, bone, unreal.AnimPoseSpaces.WORLD).translation
        found[bone] = (place.x, place.y, place.z)
    return found


def farthest(poses, wanted, many=3):
    """The bones farthest from where they should be at any moment, the farthest first: [(cm, bone)]. `poses` holds places, `wanted` places and rotations."""
    far = {}
    for pose, right in zip(poses, wanted, strict=True):
        for bone, place in pose.items():
            far[bone] = max(far.get(bone, 0.0), own_movements.size(own_movements.less(place, right[bone][0])))
    return sorted(((off, bone) for bone, off in far.items()), reverse=True)[:many]


def said(worst):
    return ", ".join(f"{bone} {far:.2f}" for far, bone in worst)


def name_of(body):
    return f"Kneel_{body.rsplit('/', 1)[-1]}"


def take_away(name):
    """The clip of a pack's body that must not be worn, out of the project; only our own folder, which git does not see."""
    path = f"{FROM_PACKS}/{name}"
    file = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "EnemyMovementsFromPacks", f"{name}.uasset")
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    if os.path.exists(file):
        os.remove(file)


def make(kind, body, movements):
    mesh = unreal.load_asset(body)
    if not isinstance(mesh, unreal.SkeletalMesh):
        raise RuntimeError(f"no body at {body}")
    skeleton, bones = mesh.get_editor_property("skeleton"), write_rest_poses.rest_pose(unreal, mesh)
    parents = {bone["name"]: bone["parent"] for bone in bones}
    base = {bone["name"]: (tuple(bone["body"]["at"]), tuple(bone["body"]["turn"])) for bone in bones}
    sizes = {bone["name"]: bone["own"]["size"] for bone in bones if any(abs(one - 1.0) > 0.001 for one in bone["own"]["size"])}
    clip = standing_clip(movements, skeleton) if movements else None
    if clip:
        base = kneeling.held(base, parents, pose_of(clip, parents, mesh))
    if kind == "Player":
        # THE BLADE IN ITS HAND is no bone, but it must not go into the floor either.
        blade = generate_own_movements.blade_in_the_hand(mesh)
        there, faces = base["hand_r"]
        base[BLADE] = (own_movements.add(there, own_movements.times(own_movements.turned(faces, blade), 90.0)), faces)
        parents[BLADE] = "hand_r"
    way = kneeling.Sags(base, parents, **kneeling.SAGS[kind]) if kind in kneeling.SAGS else kneeling.Kneels(
        base, parents, carries_its_weapon=not body.startswith(kneeling.WEAPON_PUT_INTO_THE_HAND_BY_THE_GAME))

    frames = round(kneeling.SECONDS * PER_SECOND)
    whole = [way.at(frame / PER_SECOND) for frame in range(frames + 1)]
    parents.pop(BLADE, None)
    against = [own_movements.local({bone: one[bone] for bone in parents}, parents) for one in whole]
    # A BONE UNDER ONE THAT IS NOT OF SIZE 1 keeps the place it has at rest: worked out from the whole body it would be off by that size.
    under = {bone for bone in parents if any(above in sizes for above in kneeling.above(parents, bone))}
    rest = {bone["name"]: tuple(bone["own"]["at"]) for bone in bones}
    for one in against:
        for bone in under:
            one[bone] = (rest[bone], one[bone][1])

    name = name_of(body)
    folder = generate_own_movements.FOLDER if kind == "Player" else FROM_PACKS
    made = generate_own_movements.the_clip(folder, name, skeleton, mesh)
    generate_own_movements.put_keys(made, name, against, sizes)
    checked, moments = [bone for bone in parents if bone not in under], range(0, frames + 1, 12)
    if kind != "Player":
        # HOW THE GAME WOULD DRAW IT IF THE CLIP DID NOT SAY WHOSE IT IS, for the log only.
        made.clear_retarget_source_asset()
        made.update_retarget_source_asset_data()
        without = farthest([places(made, frame, mesh, checked) for frame in moments], [whole[frame] for frame in moments])
        made.set_retarget_source_asset(mesh)
        made.update_retarget_source_asset_data()
        unreal.log(f"KNEELING| {kind}: without its body named in the clip it would be drawn wrong by (cm) {said(without)}")

    # READ BACK FROM THE CLIP, not from the figures it was made from.
    poses = [places(made, frame, mesh, checked) for frame in moments]
    worst = farthest(poses, [whole[frame] for frame in moments])
    still = ["calf_r", "foot_l", "foot_r", "hand_r"] if kind not in kneeling.SAGS else [] if kneeling.SAGS[kind].get("floats") else ["foot_l", "foot_r"]
    slides = max((own_movements.size(own_movements.less(pose[bone], poses[0][bone])) for pose in poses for bone in still), default=0.0)
    unreal.log(f"KNEELING| {kind}: {name}, {made.get_play_length():.3f} s, {'sags' if kind in kneeling.SAGS else 'kneels' if way.reaches else 'KNEELS, ITS HAND DOES NOT REACH'}, "
               f"held as in {clip.get_name() if clip else 'no clip'}, off its poses at most (cm) {said(worst)}; hand, knee and feet move {slides:.2f} cm")
    if worst[0][0] > 1.0 or slides > 1.0:
        raise RuntimeError(f"{name} does not hold the poses it was made from ({said(worst)}), or slides ({slides:.2f} cm)")
    if not unreal.EditorAssetLibrary.save_asset(f"{folder}/{name}", only_if_is_dirty=False):
        raise RuntimeError(f"{name} was not saved")


def main():
    faults, made = [], 0
    only = os.environ.get("KNEELING_ONLY", "").split()
    for kind, (body, movements) in write_rest_poses.BODIES.items():
        if kind in kneeling.LEFT_OUT or (only and kind not in only):
            continue
        try:
            make(kind, body, movements)
            made += 1
        except Exception as fault:  # One body that cannot be read must not cost the others their turn in the editor.
            faults.append(f"{kind}: {fault}")
            if kind != "Player":
                try:
                    take_away(name_of(body))
                    unreal.log(f"KNEELING| {kind}: NO CLIP, it stands as it stood")
                except Exception as other:
                    faults.append(f"{kind}: ITS OLD CLIP {name_of(body)} IS STILL THERE, take it away by hand: {other}")
    unreal.log(f"KNEELING| DONE: {made} clips made.")
    if faults:
        raise RuntimeError("; ".join(faults))


if __name__ == "__main__":
    main()
