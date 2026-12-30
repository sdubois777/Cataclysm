"""Carry attack clips of a hero pack over onto the player's skeleton, and mark when each one strikes.

Runs inside the Unreal editor's Python interpreter, not the system Python:

    python tools/run_editor_python.py tools/generate_player_movements.py
    python tools/draw_player_movements.py          # then: pictures of what came out, without Unreal

WHY. Issue #1126 and the owner's rule of 2026-12-22: every skill has a movement that fits it. The owner chose on 2026-09-01 to
carry the Paragon packs' attacks over onto the Mannequin instead of buying clips.

WHAT IT READS. `tools/player_movements.json`: which packs, which of their clips, and the second in which each strikes.

WHAT IT WRITES. Clips named `PM_<pack>_<clip>` into `game/Content/PlayerMovementsFromPacks/`, with the two rigs and the retargeter it
made for them. **GIT IGNORES THAT FOLDER, AND IT MUST STAY SO**: this repository is public, and a clip made from a pack is the pack's.
And `game/Saved/PlayerMovements/readings.json`: the length of each clip, when each hand moves fastest and when it is
furthest in front, and where the main bones are at several moments, in the pack's clip and in ours, for the pictures.

THE BONES ARE MATCHED BY NAME, from `CHAINS` below. A pack's skeleton has fewer spine bones than the Mannequin's, so each chain ends at
the last of its bones that the skeleton has. A chain of the arms, legs, spine or head that a skeleton lacks stops the script.

A SECOND RUN REPLACES the first one's clips. A pack that is not on this computer is named and left out.
"""
import json
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "..", "tools"))
sys.dont_write_bytecode = True
from turn_roots_of_bought_movements import turn_the_root  # noqa: E402

FOLDER = "/Game/PlayerMovementsFromPacks"
PLAYER_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
MARKER_TRACK = "Cataclysm"
PELVIS = "pelvis"

#: Chain, its bones from the first to the last a skeleton may have, and whether it must be there.
CHAINS = [
    ("Spine", ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"], True),
    ("Head", ["neck_01", "neck_02", "head"], True),
]
for _side in ("l", "r"):
    CHAINS += [
        (f"Clavicle_{_side}", [f"clavicle_{_side}"], True),
        (f"Arm_{_side}", [f"upperarm_{_side}", f"lowerarm_{_side}", f"hand_{_side}"], True),
        (f"Leg_{_side}", [f"thigh_{_side}", f"calf_{_side}", f"foot_{_side}", f"ball_{_side}"], True),
    ] + [
        (f"{_finger}_{_side}", [f"{_finger}_01_{_side}", f"{_finger}_02_{_side}", f"{_finger}_03_{_side}"], False)
        for _finger in ("thumb", "index", "middle", "ring", "pinky")
    ]

#: The bones the pictures are drawn from.
DRAWN = ["pelvis", "spine_01", "spine_03", "neck_01", "head"] + [
    f"{bone}_{side}" for side in ("l", "r")
    for bone in ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball")]

#: Moments of a clip that are drawn, evenly spread from its start to its end.
MOMENTS = 9
#: Moments at which the hand's speed is asked.
SAMPLES = 120


def ends_of(bones, there):
    """The first and the last bone of a chain that a skeleton has, or None when it lacks the first."""
    if bones[0] not in there:
        return None
    last = bones[0]
    for bone in bones[1:]:
        if bone in there:
            last = bone
    return bones[0], last


def chains_for(there):
    """The chains a skeleton has: (name, first bone, last bone). Raises when one of the body's is missing."""
    found, missing = [], []
    for name, bones, needed in CHAINS:
        ends = ends_of(bones, there)
        if ends:
            found.append((name, ends[0], ends[1]))
        elif needed:
            missing.append(name)
    if missing:
        raise RuntimeError("the skeleton lacks " + ", ".join(missing) + "; it has: " + ", ".join(sorted(there)[:80]))
    return found


def fastest_at(hand, body, seconds):
    """The second in which the hand moves fastest, seen from the body, and that speed in cm a second.

    From the body, so that a clip that carries the whole character forward does not count that as the hand's."""
    seen = [tuple(h - b for h, b in zip(one, middle, strict=True)) for one, middle in zip(hand, body, strict=True)]
    step = seconds / float(len(seen) - 1)
    best, at = 0.0, 0.0
    for index, (before, after) in enumerate(zip(seen, seen[1:], strict=False)):
        speed = sum((a - b) ** 2 for a, b in zip(after, before, strict=True)) ** 0.5 / step
        if speed > best:
            best, at = speed, (index + 0.5) * step
    return at, best


def furthest_forward_at(hand, body, seconds):
    """The second in which the hand is furthest in front of the body, and how far in cm. Forward is +Y in both skeletons.

    WHERE A CUT CONNECTS. The hand is fastest while it still comes round from the side, so that moment is early for a cut."""
    ahead = [one[1] - middle[1] for one, middle in zip(hand, body, strict=True)]
    best = max(range(len(ahead)), key=ahead.__getitem__)
    return best * seconds / float(len(ahead) - 1), ahead[best]


def say(line):
    unreal.log("MOVEMENT| " + str(line))


def load(path):
    return unreal.load_asset(f"{path}.{path.rsplit('/', 1)[1]}") if unreal.EditorAssetLibrary.does_asset_exist(path) else None


def poses(clip, times):
    options = unreal.AnimPoseEvaluationOptions()
    return [unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, time, options) for time in times]


def bones_in(clip):
    return [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(poses(clip, [0.0])[0])]


def place(pose, bone):
    where = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
    return (where.x, where.y, where.z)


def asset(name, kind, factory):
    """The rig or retargeter of this name, made when it is not there. ONE THAT IS THERE IS USED AGAIN AND EMPTIED by its caller: the
    editor refuses to make an asset whose name it has only just deleted."""
    there = load(f"{FOLDER}/Rigs/{name}")
    made = there or unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, f"{FOLDER}/Rigs", kind, factory)
    if not made:
        raise RuntimeError(f"{FOLDER}/Rigs/{name} was not made")
    return made


def rig_for(name, mesh, there):
    rig = asset(f"IK_{name}", unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    control = unreal.IKRigController.get_controller(rig)
    if not control.set_skeletal_mesh(mesh):
        raise RuntimeError(f"the rig of {name} refused its mesh")
    if not control.set_retarget_root(PELVIS):
        raise RuntimeError(f"the rig of {name} refused {PELVIS} as its middle")
    for old in list(control.get_retarget_chains()):
        control.remove_retarget_chain(old.get_editor_property("chain_name"))
    for chain, first, last in chains_for(there):
        made = str(control.add_retarget_chain(chain, first, last, ""))
        if made != chain:
            raise RuntimeError(f"the rig of {name} made the chain {made} and not {chain}")
    return rig


def retargeter_for(name, source_rig, source_mesh, target_rig, target_mesh):
    retargeter = asset(f"RTG_{name}_To_Player", unreal.IKRetargeter, unreal.IKRetargetFactory())
    control = unreal.IKRetargeterController.get_controller(retargeter)
    source, target = unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET
    control.set_ik_rig(source, source_rig)
    control.set_ik_rig(target, target_rig)
    control.set_preview_mesh(source, source_mesh)
    control.set_preview_mesh(target, target_mesh)
    control.remove_all_ops()
    control.add_default_ops()
    control.assign_ik_rig_to_all_ops(source, source_rig)
    control.assign_ik_rig_to_all_ops(target, target_rig)
    control.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    # THE PACK'S HERO AND THE MANNEQUIN DO NOT STAND ALIKE in their reference poses, so ours is turned to the pack's first.
    control.reset_retarget_pose(control.get_current_retarget_pose_name(target), [], target)
    control.auto_align_all_bones(target)
    say(f"{name}: {control.get_num_retarget_ops()} steps in the retargeter: "
        + ", ".join(str(control.get_op_name(index)) for index in range(control.get_num_retarget_ops())))
    return retargeter


def mark(clip, second):
    unreal.AnimationLibrary.add_animation_notify_track(clip, MARKER_TRACK, unreal.LinearColor(1.0, 0.4, 0.1, 1.0))
    unreal.AnimationLibrary.remove_animation_notify_events_by_track(clip, MARKER_TRACK)
    unreal.AnimationLibrary.add_animation_notify_event(clip, MARKER_TRACK, second, unreal.CataclysmSwingConnectsNotify)
    placed = [event for event in unreal.AnimationLibrary.get_animation_notify_events(clip)
              if isinstance(event.notify, unreal.CataclysmSwingConnectsNotify)]
    if len(placed) != 1:
        raise RuntimeError(f"{clip.get_name()} holds {len(placed)} markers and not one")


def read(clip):
    """Its length, when its right hand is fastest, and where the drawn bones are."""
    length = clip.get_play_length()
    there = bones_in(clip)
    fine = poses(clip, [length * step / SAMPLES for step in range(SAMPLES + 1)])
    body = [place(pose, PELVIS) for pose in fine]
    hands = {}
    for side, name in (("r", "right"), ("l", "left")):
        hand = [place(pose, f"hand_{side}") for pose in fine]
        at, speed = fastest_at(hand, body, length)
        front_at, front = furthest_forward_at(hand, body, length)
        hands.update({f"{name}_hand_fastest_at": at, f"{name}_hand_cm_per_s": speed,
                      f"{name}_hand_in_front_at": front_at, f"{name}_hand_in_front_cm": front,
                      f"{name}_hand_ahead": [one[1] - middle[1] for one, middle in zip(hand, body, strict=True)]})
    coarse = [fine[round(step * SAMPLES / (MOMENTS - 1))] for step in range(MOMENTS)]
    return {
        "seconds": length, **hands,
        "bones": {bone: [place(pose, bone) for pose in coarse] for bone in DRAWN if bone in there},
        "hand_bones": sorted(bone for bone in there if "weapon" in bone.lower() or "dagger" in bone.lower()),
    }


def carry(name, pack, player_mesh, player_bones):
    """Every wanted clip of one pack. Answers what was read of each."""
    mesh = load(pack["mesh"])
    if mesh is None:
        say(f"{name}: NOT ON THIS COMPUTER. None of its clips was made.")
        return {}
    wanted, absent = [], []
    for take in pack["take"]:
        clip = load(f"{pack['clips']}/{take['clip']}")
        if clip:
            wanted.append((take, clip))
        else:
            absent.append(take["clip"])
    if absent or not wanted:
        raise RuntimeError(f"{name} has no " + ", ".join(absent or ["clip that is wanted"]))
    source_rig = rig_for(name, mesh, bones_in(wanted[0][1]))
    target_rig = rig_for(f"Player_For_{name}", player_mesh, player_bones)
    asks = unreal.IKRetargetBatchOperationInputs()
    for field, value in {
        "assets_to_retarget": [unreal.EditorAssetLibrary.find_asset_data(clip.get_path_name()) for _, clip in wanted],
        "source_mesh": mesh, "target_mesh": player_mesh,
        "ik_retarget_asset": retargeter_for(name, source_rig, mesh, target_rig, player_mesh),
        "prefix": f"PM_{name}_", "target_path": FOLDER,
        "include_referenced_assets": False, "overwrite_existing_files": True,
    }.items():
        asks.set_editor_property(field, value)
    unreal.IKRetargetBatchOperation.run_batch_retarget(asks)

    skeleton = player_mesh.get_editor_property("skeleton")
    readings = {}
    for take, source in wanted:
        made_name = f"PM_{name}_{take['clip']}"
        made = load(f"{FOLDER}/{made_name}")
        if made is None or made.get_editor_property("skeleton") != skeleton:
            raise RuntimeError(f"{made_name} was not made for the player's skeleton")
        ours = read(made)
        strike = take["strike"] if take["strike"] is not None else ours["right_hand_in_front_at"]
        if not 0.0 <= strike <= ours["seconds"]:
            raise RuntimeError(f"{made_name} is {ours['seconds']:.3f} s long and cannot strike at {strike:.3f} s")
        turn_the_root(made)
        mark(made, strike)
        # FORCED: a marker does not make the editor think that a clip has changed (`tools/place_swing_markers.py`).
        if not unreal.EditorAssetLibrary.save_asset(f"{FOLDER}/{made_name}", only_if_is_dirty=False):
            raise RuntimeError(f"{made_name} was not saved")
        readings[made_name] = {"strike": strike, "stated": take["strike"] is not None, "ours": ours, "packs": read(source)}
        say(f"{made_name}: {ours['seconds']:.3f} s, strikes at {strike:.3f} s; " + "; ".join(
            f"{name} hand {ours[f'{name}_hand_cm_per_s']:.0f} cm/s at {ours[f'{name}_hand_fastest_at']:.3f} s and "
            f"{ours[f'{name}_hand_in_front_cm']:.0f} cm in front at {ours[f'{name}_hand_in_front_at']:.3f} s"
            for name in ("right", "left")))
    unreal.EditorAssetLibrary.save_directory(f"{FOLDER}/Rigs", only_if_is_dirty=False)
    return readings


def main():
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    # ANOTHER LIST, while clips are being chosen (`CATACLYSM_MOVEMENTS`).
    listed = os.environ.get("CATACLYSM_MOVEMENTS") or os.path.join(project, "..", "tools", "player_movements.json")
    with open(listed, encoding="utf-8") as file:
        packs = json.load(file)["packs"]
    player_mesh = load(PLAYER_MESH)
    if player_mesh is None:
        raise RuntimeError(f"{PLAYER_MESH} is not here")
    player_bones = bones_in(load("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"))
    readings = {}
    for name, pack in packs.items():
        readings.update(carry(name, pack, player_mesh, player_bones))
    folder = os.path.join(project, "Saved", "PlayerMovements")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "readings.json"), "w", encoding="utf-8") as file:
        json.dump(readings, file)
    say(f"DONE: {len(readings)} clips made.")


if __name__ == "__main__":
    main()
