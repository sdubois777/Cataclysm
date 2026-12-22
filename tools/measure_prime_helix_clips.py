"""Measure the Void Nexus's Prime Helix body and clips, so its attacks can be lined up to their strikes.

Runs inside the Unreal editor's Python interpreter, not the system Python, and only where the
ParagonMinions pack is (gitignored, so the main checkout, or a worktree the pack has been copied into):

    python tools/run_editor_python.py <absolute path to this file>

It ran on 2026-12-21, and the clip strike times in `game/Source/Cataclysm/Character/CataclysmVoidNexusCharacter.cpp`
and `.h` were read off what it printed under 4 below. It reports:

1. **The body, `Prime_Helix`**: its imported bounds (for the capsule and the size), its bone count, its
   material slots, and every socket with its place in the reference pose, which says where a shot leaves it.
2. **Every clip in the folder**: its length, its notifies, whether root motion is switched on, and how far
   the root moves across the ground.
3. **When each attack strikes, by the three rules of `tools/measure_attack_impact.py`** (peak speed, furthest
   reach, lowest point), with `Idle` as the control.
4. **Where each hand is, and how high, at every tenth of a second of each attack**, because the rules choose
   one bone and the golem strikes the floor with both fists.
5. **How far the body moves** in the clips with no strike: the death, the landing and the turns.

THE SAME FUNCTIONS AS THE WAR BOSS'S RUN, NOT A COPY: `tools/measure_greystone_clips.py` is read without its
last line, `main()`, and its listing of clips and its report on a moving body are used with this body's folder.

WHAT IT CHANGES. Nothing. It loads assets and evaluates poses, and saves, writes and sets nothing
(`tools/tests/test_prime_helix_clip_measurement.py` checks the source for that). Every line it prints begins
`IMPACT|` or `PRIME|` in `game/Saved/Logs/run_editor_python.log`.
"""

import pathlib

import unreal

ROOT = "/Game/ParagonMinions/Characters/Minions/Prime_Helix"
FOLDER = ROOT + "/Animations"
BODY = ROOT + "/Meshes/Prime_Helix.Prime_Helix"

#: The clips with a strike: Erase, Devour, Smash and the Black Shot, in that order, and the roar of its phase change.
ATTACKS = ("Attack_Special_1", "Attack_Special_2", "Attack_Special_3", "Primary_Fire", "Spawn")

#: Clips with no strike whose movement matters: its death, a landing and its turns.
MOVERS = ("Death", "Land", "Turn_90_Left", "Turn_90_Right", "Turn_180_Left", "Turn_180_Right")

#: Its idle: a clip on the same rig that strikes nothing.
CONTROL = "Idle"

#: Context only, printed beside each attack: the seconds from one Smash to the next. Nothing measured depends on it.
INTERVAL = 3.0

#: Both fists. `measure_attack_impact.py` reports the one bone that travels furthest.
HANDS = ("hand_l", "hand_r")

#: Seconds between two samples of the hands.
HAND_STEP = 0.1


def say(line):
    unreal.log("PRIME| " + str(line))


def greystone_script():
    """`tools/measure_greystone_clips.py`'s functions, saying `PRIME|` and reading this body's folder."""
    candidates = []
    try:
        candidates.append(pathlib.Path(__file__).resolve().parent / "measure_greystone_clips.py")
    except NameError:
        pass
    project = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    candidates.append(project.parent / "tools" / "measure_greystone_clips.py")
    for path in candidates:
        if path.is_file():
            source = path.read_text(encoding="utf-8").rstrip()
            if not source.endswith("main()"):
                raise RuntimeError("{0} no longer ends with main(), so it cannot be read without running".format(path))
            names = {"__name__": "measure_greystone_clips"}
            exec(compile(source[: -len("main()")], str(path), "exec"), names)  # noqa: S102 - this repository's file
            names["say"] = say
            names["FOLDER"] = FOLDER
            say("the listing and the movement report are read from {0}".format(path))
            return names
    raise RuntimeError("measure_greystone_clips.py was not found beside this file or in {0}".format(project.parent))


def measure_the_body(shared):
    """The body's size, bones, material slots and sockets."""
    say("")
    say("==== the body ====")
    mesh = unreal.load_asset(BODY)
    if mesh is None:
        say("{0} NOT FOUND -- the ParagonMinions pack is not here.".format(BODY))
        return
    bounds = mesh.get_imported_bounds()
    say("imported bounds: origin {0}, box extent {1}".format(bounds.origin, bounds.box_extent))
    for slot in mesh.get_editor_property("materials"):
        material = slot.get_editor_property("material_interface")
        say("material slot {0}: {1}".format(slot.get_editor_property("material_slot_name"),
                                            material.get_path_name() if material else "none"))
    pose = unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property("skeleton"))
    bones = [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(pose)]
    say("{0} bones: {1}".format(len(bones), ", ".join(bones)))
    for index in range(mesh.num_sockets()):
        socket = mesh.get_socket_by_index(index)
        parent = str(socket.get_editor_property("bone_name"))
        where = "its bone is not on this rig"
        if parent in bones:
            base = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, parent, unreal.AnimPoseSpaces.WORLD)
            where = "at ({0:.0f}, {1:.0f}, {2:.0f}) in the reference pose".format(
                *shared["vector"](base.transform_location(socket.get_editor_property("relative_location"))))
        say("socket {0} on bone {1}, {2}".format(socket.get_editor_property("socket_name"), parent, where))


def follow_the_hands(shared, name, options):
    """Each hand's place at every `HAND_STEP` of one clip."""
    clip = unreal.load_asset("{0}/{1}.{1}".format(FOLDER, name))
    if clip is None:
        say("{0} NOT FOUND in the pack. Its hands were not followed.".format(name))
        return
    length = clip.get_play_length()
    say("{0}: {1:.4f} s; sideways, forward and height of each hand, cm".format(name, length))
    at = 0.0
    while at <= length:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, at, options)
        places = ["{0} ({1:.0f}, {2:.0f}, {3:.0f})".format(hand, *shared["vector"](
            unreal.AnimPoseExtensions.get_bone_pose(pose, hand, unreal.AnimPoseSpaces.WORLD).translation))
            for hand in HANDS]
        say("  {0:.1f} s: {1}".format(at, "; ".join(places)))
        at += HAND_STEP


def main():
    say("==== the Void Nexus's Prime Helix body and clips ====")
    shared = greystone_script()
    options = unreal.AnimPoseEvaluationOptions()
    measure_the_body(shared)
    if shared["list_every_clip"]() == 0:
        say("NO CLIPS FOUND -- the ParagonMinions pack is not here. Nothing was measured.")
        say("==== done, nothing measured ====")
        return

    rules = shared["impact_rules"]()
    say("")
    say("==== when each attack strikes, by the three rules, and its idle as the control ====")
    for attack in ATTACKS:
        rules["report"]("Prime Helix", INTERVAL, "{0}/{1}".format(FOLDER, attack), options)
    rules["control"]("Prime Helix", "{0}/{1}".format(FOLDER, CONTROL), options)

    say("")
    say("==== where the hands are ====")
    for attack in ATTACKS:
        follow_the_hands(shared, attack, options)

    say("")
    say("==== the clips with no strike ====")
    for name in MOVERS:
        shared["report_movement"](rules, name, options)
    say("==== done ====")


main()
