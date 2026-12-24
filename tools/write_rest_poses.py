"""Write the rest pose of every creature's skeleton, and how it stands in its pack's stun movements, as one JSON file. Reads only.

    python tools/run_editor_python.py tools/write_rest_poses.py

Run it in the main checkout: only there are the packs. It saves nothing in the project and changes nothing. The file goes to the folder named
by the environment variable `CATACLYSM_REST_POSES`, or to `game/Saved/RestPoses`, which git ignores. IT MUST NEVER GO INTO GIT: it is
measured from bought packs.

WHAT IT IS FOR. Every stunned enemy drops to one knee, the project owner's word of 2026-12-23. The pose for that is made from each skeleton's
rest pose, without the editor; and a pack's own stun movement is used where it already kneels, which `stuns` shows: where hips, knees and
feet are at five moments of it. Own creatures need the same bones.

FOUR PACKS ARE LEFT OUT, because the mark their licence carries on Fab is not known: Lich, Wraith, TheMessenger and the zombies.
"""

from __future__ import annotations

import json
import os
import pathlib

HEROES = "/Game/Paragon{0}/Characters/Heroes/{0}/"
MINIONS = "/Game/ParagonMinions/Characters/Minions/"
#: Each creature's body, and the folder in which its movements lie. `test_write_rest_poses.py` holds the bodies against the C++ code.
BODIES = {
    "Player": ("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple", None),
    "Imp": (MINIONS + "Down_Minions/Meshes/Minion_Lane_Melee_Dawn", MINIONS + "Down_Minions/Animations/Melee"),
    "CorruptedSentinel": (MINIONS + "Down_Minions/Meshes/Minion_Lane_Siege_Dawn", MINIONS + "Down_Minions/Animations/Siege"),
    "Voidling": (MINIONS + "Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk", None),
    "VoidNexus": (MINIONS + "Prime_Helix/Meshes/Prime_Helix", MINIONS + "Prime_Helix/Animations"),
    "Psyker": ("/Game/PsykerEpic/Mesh/SK_PsykerEpic", "/Game/PsykerEpic/Animations"),
    "RiftDuelist": ("/Game/Alien5Remake/Mesh/SK_Alien5Remake", "/Game/Alien5Remake/Animations"),
} | {name: (HEROES.format(hero) + body, HEROES.format(hero) + "Animations") for name, hero, body in (
    ("AbyssalWarden", "Grux", "Skins/Tier_2/Grux_Beetle_Molten/Meshes/GruxMolten"),
    ("Archer", "Sparrow", "Skins/Rogue/Meshes/Sparrow_Rogue"),
    ("Brute", "Rampage", "Meshes/Rampage"),
    ("Centurion", "Kwang", "Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker"),
    ("Diver", "Serath", "Skins/Tier1/Serath_Future/Meshes/Serath_Future"),
    ("Gatekeeper", "Sevarog", "Meshes/Sevarog"),
    ("Gunner", "Murdock", "Skins/CS_MatteBlack/Mesh/Murdock_SF"),
    ("Hellhound", "IggyScorch", "Meshes/IggyScorch"),
    ("Legionary", "FengMao", "Skins/Tier_2/RoyalGuard/Meshes/RoyalGuard"),
    ("Shieldbearer", "Terra", "Meshes/Terra"),
    ("Succubus", "Countess", "Meshes/SM_Countess"),
    ("Warlord", "Greystone", "Skins/WhiteTiger/Meshes/Greystone_WhiteTiger"))}
FORBIDDEN = ("/Game/Lich/", "/Game/Wraith/", "/Game/TheMessenger/", "/Game/ZombieAnimationPack/")
MOMENTS = (0.0, 0.25, 0.5, 0.75, 1.0)


def numbers(place):
    where, turn, size = place.translation, place.rotation, place.scale3d
    return {"at": [round(a, 3) for a in (where.x, where.y, where.z)], "turn": [round(a, 5) for a in (turn.x, turn.y, turn.z, turn.w)],
            "size": [round(a, 4) for a in (size.x, size.y, size.z)]}


def rest_pose(unreal, mesh):
    """Every bone from the root down: its parent, its place in the parent's space (`own`) and in the body's (`body`)."""
    reader = unreal.SkeletonModifier()
    if not reader.set_skeletal_mesh(mesh):
        raise RuntimeError(f"{mesh.get_path_name()}: its skeleton could not be read")
    bones = []
    for name in reader.get_all_bone_names():
        parent = str(reader.get_parent_name(name))
        bones.append({"name": str(name), "parent": None if parent == "None" else parent, "own": numbers(reader.get_bone_transform(name, False)),
                      "body": numbers(reader.get_bone_transform(name, True))})
    return bones


def stuns(unreal, folder, skeleton):
    """The poses of every movement in the folder whose name speaks of a stun and that belongs to this skeleton."""
    library, poses = unreal.EditorAssetLibrary, unreal.AnimPoseExtensions
    found = {}
    for path in library.list_assets(folder, recursive=True) if folder else ():
        if "stun" not in path.rsplit("/", 1)[-1].lower():
            continue
        clip = library.load_asset(path)
        if not isinstance(clip, unreal.AnimSequence) or clip.get_editor_property("skeleton") != skeleton:
            continue
        seconds = clip.get_play_length()
        # ONE MOMENT AT A TIME: the editor's Python has no `get_anim_pose_at_time_intervals` (tried on 2026-12-23, Unreal 5.9.0).
        made = [poses.get_anim_pose_at_time(clip, seconds * share, unreal.AnimPoseEvaluationOptions()) for share in MOMENTS]
        found[path] = {"seconds": round(seconds, 3), "poses": [
            {str(bone): numbers(poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)) for bone in poses.get_bone_names(pose)} for pose in made]}
    return found


def main():
    import unreal

    out = os.environ.get("CATACLYSM_REST_POSES")
    folder = pathlib.Path(out) if out else pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "RestPoses"
    folder.mkdir(parents=True, exist_ok=True)
    written, faults = {}, []
    for name, (body, movements) in BODIES.items():
        mesh = unreal.EditorAssetLibrary.load_asset(body)
        if not isinstance(mesh, unreal.SkeletalMesh):
            faults.append(f"{name}: no body at {body}")
            continue
        try:
            skeleton = mesh.get_editor_property("skeleton")
            written[name] = {"body": body, "skeleton": skeleton.get_path_name(), "bones": rest_pose(unreal, mesh), "stuns": stuns(unreal, movements, skeleton)}
        except Exception as fault:  # One body that cannot be read must not cost the others their turn in the editor.
            faults.append(f"{name}: {fault}")
            continue
        unreal.log(f"Rest pose: {name}, {len(written[name]['bones'])} bones, {len(written[name]['stuns'])} stun movements")
    (folder / "creature_rest_poses.json").write_text(json.dumps(written, indent=1), encoding="utf-8")
    unreal.log(f"Rest poses: {len(written)} of {len(BODIES)} bodies written to {folder / 'creature_rest_poses.json'}")
    if faults:
        raise RuntimeError("; ".join(faults))


if __name__ == "__main__":
    main()
