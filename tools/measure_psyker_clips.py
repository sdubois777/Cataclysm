"""Measure the Psyker's body and clips, so its attacks can be lined up to their strikes.

Runs inside the Unreal editor's Python interpreter, not the system Python, and only
where the PsykerEpic pack is, which is the main checkout:

    python tools/run_editor_python.py <absolute path to this file>

Issue #3037, slice S4. `ACataclysmPsykerCharacter` plays clips chosen from the
proposal's table by length (`docs/Proposal_Psyker_Boss_Fight.md`) and stands in the
Gatekeeper's capsule. Both are provisional until this has been run. It reports:

1. **The mesh's bounds**, for the capsule: `SK_PsykerEpic`'s imported box.
2. **Every clip in the pack**: its length, and every animation notify on it. The
   proposal reads a `Hit` notify on Attack7_Flying; no other pack in this project
   has carried one (`tools/measure_attack_impact.py`, 2026-08-21), so this says
   whether any other clip does.
3. **When each attack strikes, by the three rules of `tools/measure_attack_impact.py`**
   (peak speed, furthest reach, lowest point), with an idle clip on the same rig as
   the control. THE SAME FUNCTIONS, NOT A COPY: that file is read and run without
   its last line, `main()`, so the rules cannot drift apart.

WHAT IT CHANGES. Nothing. It only reads and reports. Every line it prints begins
`IMPACT|` or `PSYKER|` in `game/Saved/Logs/run_editor_python.log`.
"""

import pathlib

import unreal

FOLDER = "/Game/PsykerEpic/Animations"
MESH = "/Game/PsykerEpic/Mesh/SK_PsykerEpic.SK_PsykerEpic"
PREFIX = "Anim_PsykerEpic_"

#: Every attack clip in the pack, the proposal's table and the two it leaves free.
ATTACKS = ("Attack1", "Attack2", "Attack3", "Attack4", "Attack5", "Attack6", "Attack7_Flying")

#: Its idle: a clip on the same rig that strikes nothing.
CONTROL = "Iddle1"

#: The interval printed beside each clip, as context only: the Gatekeeper's designed 3 s, which the Psyker's basic
#: attack is held under (`DesignedAttackIntervalSeconds`). Nothing measured depends on it.
INTERVAL = 3.0


def say(line):
    unreal.log("PSYKER| " + str(line))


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


def measure_the_mesh():
    say("")
    say("==== the mesh ====")
    mesh = unreal.load_asset(MESH)
    if mesh is None:
        say("{0} NOT FOUND -- the PsykerEpic pack is not here. Nothing below was measured.".format(MESH))
        return False
    bounds = mesh.get_imported_bounds()
    say("imported bounds: origin {0}, box extent {1}, sphere radius {2:.1f} cm".format(
        bounds.origin, bounds.box_extent, bounds.sphere_radius))
    say("so its height is {0:.1f} cm (a capsule half height of {1:.1f} cm) and it is {2:.1f} by {3:.1f} cm across".format(
        bounds.box_extent.z * 2.0, bounds.box_extent.z, bounds.box_extent.x * 2.0, bounds.box_extent.y * 2.0))
    return True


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


def main():
    say("==== the Psyker's body and clips, issue #3037 ====")
    if not measure_the_mesh():
        say("==== done, nothing measured ====")
        return
    list_every_clip()

    rules = impact_rules()
    options = unreal.AnimPoseEvaluationOptions()
    say("")
    say("==== when each attack strikes, by the three rules ====")
    for attack in ATTACKS:
        path = "{0}/{1}{2}".format(FOLDER, PREFIX, attack)
        try:
            rules["report"]("Psyker", INTERVAL, path, options)
        except Exception as problem:  # noqa: BLE001 - reported, not raised
            say("{0} FAILED: {1}".format(attack, problem))

    say("")
    say("==== THE CONTROL: the same rules on its idle ====")
    try:
        rules["control"]("Psyker", "{0}/{1}{2}".format(FOLDER, PREFIX, CONTROL), options)
    except Exception as problem:  # noqa: BLE001
        say("control FAILED: {0}".format(problem))
    say("")
    say("==== done ====")


main()
