"""Measure the Death boss's Sevarog clips, so its attacks can be lined up to their strikes.

Runs inside the Unreal editor's Python interpreter, not the system Python, and only
where the ParagonSevarog pack is (gitignored, so the main checkout, or a worktree the
pack has been copied into):

    python tools/run_editor_python.py <absolute path to this file>

`ACataclysmGraveGatekeeperCharacter` played these clips until 2027-01-01, when The Cursed
Abomination took its fight with clips of its own; the Gatekeeper still plays some of them. Dread Cleave's `Swing1_Slow` (0.527 s) and Soulfall's
`Swing_In_Air` (0.287 s) were measured on 2026-12-10 by an uncommitted copy of
`tools/measure_attack_impact.py` (the pull request body of #3279). This file is that
measurement made repeatable, for the clips still unmeasured. It reports:

1. **Every clip in the pack's Animations folder**: its length and its notifies, so a clip
   name the game code loads can be checked against the pack.
2. **When each attack strikes or releases, by the three rules of
   `tools/measure_attack_impact.py`** (peak speed, furthest reach, lowest point), with
   `Idle` as the control. `Swing1_Slow` and `Swing_In_Air` are measured again as a check
   on the method: they should repeat 0.527 s and 0.287 s. THE SAME FUNCTIONS, NOT A COPY:
   that file is read and run without its last line, `main()`, so the rules cannot drift
   apart.
3. **Root motion and how far the body moves** in the clips with no strike: the hover start
   and the held loops. The game moves the boss itself (`SetActorLocation`), so root motion
   in a clip would fight that.

WHAT IT CHANGES. Nothing. It only reads and reports. Every line it prints begins
`IMPACT|` or `SEVAROG|` in `game/Saved/Logs/run_editor_python.log`.
"""

import pathlib

import unreal

FOLDER = "/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations"

#: Clips with a strike or a release: the two already measured (a check on the method), the Grasp's
#: `Cast`, and the Harvest's and the Reaping's blow.
ATTACKS = ("Swing1_Slow", "Swing_In_Air", "Cast", "Ultimate_Swing_120fps")

#: Clips with no strike: the hover start and the held loops. The proposal's "Ultimate_Loop" and
#: "Soul_Siphon_Loop" are not names in the pack; the `_Targeting_Loop` clips are measured so their
#: lengths can be set beside the proposal's 2.233 s and 1.533 s.
MOVERS = ("Travel_Mode_Start", "Ultimate_Targeting", "Ultimate_Targeting_Loop", "Soul_Siphon_Targeting_Loop")

#: Its idle: a clip on the same rig that strikes nothing.
CONTROL = "Idle"

#: Context only, printed beside each attack: the boss's attack interval. Nothing measured depends on it.
INTERVAL = 2.5

#: Bones whose movement says whether the body travels. The first present is used.
BODY_BONES = ("root", "pelvis")


def say(line):
    unreal.log("SEVAROG| " + str(line))


def impact_rules():
    """`tools/measure_attack_impact.py`'s functions, without running its own list of clips."""
    candidates = []
    try:
        candidates.append(pathlib.Path(__file__).resolve().parent / "measure_attack_impact.py")
    except NameError:
        pass
    project = pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    candidates.append(project.parent / "tools" / "measure_attack_impact.py")
    for path in candidates:
        if path.is_file():
            source = path.read_text(encoding="utf-8").rstrip()
            if not source.endswith("main()"):
                raise RuntimeError("{0} no longer ends with main(), so it cannot be read without running".format(path))
            rules = {"__name__": "measure_attack_impact"}
            exec(compile(source[: -len("main()")], str(path), "exec"), rules)  # noqa: S102 - this repository's file
            say("the three rules are read from {0}".format(path))
            return rules
    raise RuntimeError("measure_attack_impact.py was not found beside this file or in {0}".format(project.parent))


def list_every_clip():
    say("")
    say("==== every clip, its length and its notifies ====")
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = registry.get_assets_by_path(FOLDER, recursive=True)
    clips = sorted((str(data.asset_name), data) for data in found
                   if str(data.asset_class_path.asset_name) == "AnimSequence")
    say("{0} clips in {1}".format(len(clips), FOLDER))
    for name, data in clips:
        clip = data.get_asset()
        notifies = unreal.AnimationLibrary.get_animation_notify_events(clip)
        named = ["{0} at {1:.4f} s".format(event.get_editor_property("notify_name"),
                                         unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event))
                 for event in notifies]
        say("{0}: {1:.4f} s; notifies: {2}".format(name, clip.get_play_length(), ", ".join(named) or "none"))
    return len(clips)


def report_movement(rules, name, options):
    """Root motion, and how far and how high the body goes, in a clip with no strike."""
    say("")
    clip = unreal.load_asset("{0}/{1}.{1}".format(FOLDER, name))
    if clip is None:
        say("{0} NOT FOUND in the pack. Not measured.".format(name))
        return
    root_motion = clip.get_editor_property("enable_root_motion")
    pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, 0.0, options)
    names = [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(pose)]
    say("{0}: {1:.4f} s; root motion {2}".format(name, clip.get_play_length(), "ON" if root_motion else "off"))
    for bone in BODY_BONES:
        if bone not in names:
            say("  bone {0} is not on this rig".format(bone))
            continue
        samples = list(rules["positions"](clip, bone, options))
        first, last = samples[0][1], samples[-1][1]
        heights = [where.z for _, where in samples]
        lowest, highest = min(heights), max(heights)
        top_at = samples[heights.index(highest)][0]
        say("  {0}: start ({1:.1f}, {2:.1f}, {3:.1f}), end ({4:.1f}, {5:.1f}, {6:.1f}); moved {7:.1f} cm across the "
            "ground; height {8:.1f} to {9:.1f} cm, highest at {10:.4f} s".format(
                bone, first.x, first.y, first.z, last.x, last.y, last.z,
                ((last.x - first.x) ** 2 + (last.y - first.y) ** 2) ** 0.5, lowest, highest, top_at))


def main():
    say("==== the Death boss's Sevarog clips ====")
    if list_every_clip() == 0:
        say("NO CLIPS FOUND -- the ParagonSevarog pack is not here. Nothing was measured.")
        say("==== done, nothing measured ====")
        return

    rules = impact_rules()
    options = unreal.AnimPoseEvaluationOptions()
    say("")
    say("==== when each attack strikes or releases, by the three rules ====")
    for attack in ATTACKS:
        try:
            rules["report"]("Sevarog", INTERVAL, "{0}/{1}".format(FOLDER, attack), options)
        except Exception as problem:  # noqa: BLE001 - reported, not raised
            say("{0} FAILED: {1}".format(attack, problem))

    say("")
    say("==== THE CONTROL: the same rules on its idle ====")
    try:
        rules["control"]("Sevarog", "{0}/{1}".format(FOLDER, CONTROL), options)
    except Exception as problem:  # noqa: BLE001
        say("control FAILED: {0}".format(problem))

    say("")
    say("==== the clips with no strike: root motion and movement ====")
    for name in MOVERS:
        try:
            report_movement(rules, name, options)
        except Exception as problem:  # noqa: BLE001
            say("{0} FAILED: {1}".format(name, problem))
    say("")
    say("==== done ====")


main()
