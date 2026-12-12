"""Measure the War boss's Greystone body, helm and clips, so the Warlord's attacks can be lined up to their strikes.

Runs inside the Unreal editor's Python interpreter, not the system Python, and only
where the ParagonGreystone pack is (gitignored, so the main checkout, or a worktree the
pack has been copied into):

    python tools/run_editor_python.py <absolute path to this file>

`docs/Proposal_War_Cataclysm_Boss.md`, "What happens next", item 2, asks for this run. The
proposal's clip lengths were read from the files' bytes; nothing below has been measured in
the editor before. It reports:

1. **The body, `Greystone_WhiteTiger`**: its imported bounds (for the capsule), its bone count,
   its level-of-detail count and vertex count, its material slots, and every socket on the mesh
   and its skeleton.
2. **The helm, `SM_Greystone_TigerHelm`**: its bounds, triangle count and sockets, and WHERE IT
   GOES. The helm is a static mesh of its own and no body wears it, so the run sets the helm's
   bounds beside the reference-pose position of every bone and socket near the head. A helm
   whose box centre sits at head height was modelled in the body's space and goes on with an
   offset or on the root; a helm whose box centre sits near its own origin goes on a bone as it
   is. The proposal's guess is the bone `mask_geo`; this says whether that bone exists and
   where it is.
3. **Every clip in the pack's Animations folder**: its length, its notifies, whether root motion
   is switched on, and how far the root moves across the ground, so a clip name the game code
   loads can be checked against the pack and a clip that walks can be found.
4. **When each attack strikes, by the three rules of `tools/measure_attack_impact.py`** (peak
   speed, furthest reach, lowest point), with `Idle` as the control. THE SAME FUNCTIONS, NOT A
   COPY: that file is read and run without its last line, `main()`, so the rules cannot drift
   apart.
5. **Root motion and how far the body moves** in the clips with no strike that the proposal
   names: the charge's run, the crash, the turn, the point, the stone. The game moves the boss
   itself, so root motion in a clip would fight that.

WHAT IT CHANGES. Nothing. It only reads and reports: it loads assets and evaluates poses, and
saves, writes and sets nothing (`tools/tests/test_greystone_clip_measurement.py` checks the
source for that). Every line it prints begins `IMPACT|` or `GREYSTONE|` in
`game/Saved/Logs/run_editor_python.log`.
"""

import math
import pathlib

import unreal

ROOT = "/Game/ParagonGreystone/Characters/Heroes/Greystone"
FOLDER = ROOT + "/Animations"
BODY = ROOT + "/Skins/WhiteTiger/Meshes/Greystone_WhiteTiger.Greystone_WhiteTiger"
HELM = ROOT + "/Skins/WhiteTiger/Meshes/SM_Greystone_TigerHelm.SM_Greystone_TigerHelm"

#: Clips with a strike. The proposal's sword chain (`Attack_A_Med`, `Attack_B_Med`, `Attack_C_Med`) and every other
#: swing in the pack, so the chain can be re-chosen from measured strikes; the clips of Make Way (`Ability_Q`), the
#: Reforged leap (`Ability_E`) and break-out (`Ability_Ultimate`), and Kingsfall's blow (`Ultimate_Part2`).
ATTACKS = (
    "Attack_A_Med", "Attack_B_Med", "Attack_C_Med", "Attack_D_Med",
    "Attack_A_Fast", "Attack_B_Fast", "Attack_C_Fast", "Attack_D_Fast",
    "Attack_A_Slow", "Attack_B_Slow", "Attack_C_Slow", "Attack_D_Slow",
    "Attack_PrimaryA", "Attack_PrimaryB", "Attack_PrimaryC", "Attack_RMB", "Jump_Melee",
    "Ability_Q", "Ability_E", "Ability_R", "Ability_Ultimate", "Ultimate_Part2",
)

#: Clips with no strike that the proposal names: the Shield Charge's run, its crash and its turn; Deflect; the
#: Volley's point and its alternative; Kingsfall's wind-up.
MOVERS = (
    "TravelMode_Fwd_Start", "TravelMode_Fwd", "TravelMode_Fwd_Stop",
    "Stun_Start", "Stun_Idle", "HitReact_Front", "Deflect_InPlace",
    "Emote_Taunt_SwordPoint_T1", "Cast", "Ultimate_Entry", "Ultimate_Part1",
)

#: Its idle: a clip on the same rig that strikes nothing.
CONTROL = "Idle"

#: Context only, printed beside each attack: the sword chain's interval in the proposal. Nothing measured depends on it.
INTERVAL = 1.5

#: Bones whose movement says whether the body travels. The first present is used.
BODY_BONES = ("root", "pelvis")

#: Parts of a bone or socket name that mark it as near the head, for where the helm goes. No "ear": the run of
#: 2026-12-11 showed it matching `rear_cloth_1_l`, a cloth bone at the waist.
HEAD_PARTS = ("head", "neck", "mask", "helm", "hat", "face", "jaw", "eye")

#: Samples across a clip when only the root's travel is wanted, in the listing of every clip.
ROOT_SAMPLES = 30


def say(line):
    unreal.log("GREYSTONE| " + str(line))


# ---- pure helpers: plain numbers in, plain numbers out, so the system Python can test them ----

def is_near_the_head(name):
    """True when a bone or socket name holds one of HEAD_PARTS, case ignored."""
    lowered = name.lower()
    return any(part in lowered for part in HEAD_PARTS)


def distance(a, b):
    """Straight-line distance between two (x, y, z) points."""
    return math.sqrt(sum((p - q) ** 2 for p, q in zip(a, b, strict=True)))


def ground_travel(points):
    """(net, furthest): how far the last point is from the first across the ground, and the furthest any point gets.

    Height is left out: a body that crouches has not travelled.
    """
    if not points:
        return 0.0, 0.0
    x0, y0 = points[0][0], points[0][1]
    across = [math.hypot(x - x0, y - y0) for x, y, _ in points]
    return across[-1], max(across)


def where_the_helm_was_modelled(helm_centre, head_points, origin_tolerance_cm=10.0):
    """Say whether the helm's box centre sits at its own origin or beside a head bone, and which bone is nearest.

    `helm_centre` is the helm's bounds origin in its own space. `head_points` maps a name to that bone's or
    socket's reference-pose position in the body's space. Returns (verdict, nearest name or None, distance cm).
    """
    nearest, gap = None, None
    for name, point in sorted(head_points.items()):
        here = distance(helm_centre, point)
        if gap is None or here < gap:
            nearest, gap = name, here
    if distance(helm_centre, (0.0, 0.0, 0.0)) <= origin_tolerance_cm:
        return "at its own origin, so it goes on a bone or socket as it is", nearest, gap
    if nearest is not None:
        return "in the body's space, nearest {0} at {1:.1f} cm".format(nearest, gap), nearest, gap
    return "away from its origin, and no head bone was found to set it beside", None, None


# ---- the editor's side ----

def vector(v):
    return (float(v.x), float(v.y), float(v.z))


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


def measure_the_body():
    """The body's size, bones, slots and sockets. Returns (mesh, {head name: position}) or (None, {})."""
    say("")
    say("==== the body ====")
    mesh = unreal.load_asset(BODY)
    if mesh is None:
        say("{0} NOT FOUND -- the ParagonGreystone pack is not here.".format(BODY))
        return None, {}
    bounds = mesh.get_imported_bounds()
    say("imported bounds: origin {0}, box extent {1}, sphere radius {2:.1f} cm".format(
        bounds.origin, bounds.box_extent, bounds.sphere_radius))
    say("so its height is {0:.1f} cm (a capsule half height of {1:.1f} cm) and it is {2:.1f} by {3:.1f} cm across".format(
        bounds.box_extent.z * 2.0, bounds.box_extent.z, bounds.box_extent.x * 2.0, bounds.box_extent.y * 2.0))
    try:
        editor = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        lods = editor.get_lod_count(mesh)
        say("levels of detail: {0}; vertices at the first: {1}".format(lods, editor.get_num_verts(mesh, 0)))
    except Exception as problem:  # noqa: BLE001 - reported, not raised
        say("levels of detail and vertices NOT READ: {0}".format(problem))
    try:
        for slot in mesh.get_editor_property("materials"):
            material = slot.get_editor_property("material_interface")
            say("material slot {0}: {1}".format(slot.get_editor_property("material_slot_name"),
                                                material.get_path_name() if material else "none"))
    except Exception as problem:  # noqa: BLE001
        say("material slots NOT READ: {0}".format(problem))

    skeleton = mesh.get_editor_property("skeleton")
    say("skeleton: {0}".format(skeleton.get_path_name() if skeleton else "NONE"))
    pose = unreal.AnimPoseExtensions.get_reference_pose(skeleton)
    bones = [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(pose)]
    say("{0} bones: {1}".format(len(bones), ", ".join(bones)))

    head = {}
    for bone in bones:
        if is_near_the_head(bone):
            where = vector(unreal.AnimPoseExtensions.get_ref_bone_pose(
                pose, bone, unreal.AnimPoseSpaces.WORLD).translation)
            head["bone " + bone] = where
            say("near the head: bone {0} at ({1:.1f}, {2:.1f}, {3:.1f}) in the reference pose".format(bone, *where))
    say("the proposal's guess, mask_geo, is {0}".format("a bone" if "mask_geo" in bones else "NOT a bone"))

    count = mesh.num_sockets()
    say("{0} sockets on the mesh and its skeleton".format(count))
    for index in range(count):
        socket = mesh.get_socket_by_index(index)
        name = str(socket.get_editor_property("socket_name"))
        parent = str(socket.get_editor_property("bone_name"))
        offset = socket.get_editor_property("relative_location")
        turn = socket.get_editor_property("relative_rotation")
        say("socket {0} on bone {1}, offset {2}, rotation {3}".format(name, parent, offset, turn))
        if is_near_the_head(name) or is_near_the_head(parent):
            if parent in bones:
                base = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, parent, unreal.AnimPoseSpaces.WORLD)
                where = vector(base.transform_location(offset))
                head["socket " + name] = where
                say("  near the head: socket {0} at ({1:.1f}, {2:.1f}, {3:.1f}) in the reference pose".format(
                    name, *where))
    return mesh, head


def measure_the_helm(head):
    say("")
    say("==== the helm, and where it goes ====")
    helm = unreal.load_asset(HELM)
    if helm is None:
        say("{0} NOT FOUND. Where the helm goes was NOT measured.".format(HELM))
        return
    bounds = helm.get_bounds()
    say("bounds: origin {0}, box extent {1}, sphere radius {2:.1f} cm".format(
        bounds.origin, bounds.box_extent, bounds.sphere_radius))
    say("triangles at the first level of detail: {0}".format(helm.get_num_triangles(0)))
    try:
        sockets = helm.get_editor_property("sockets")
        say("{0} helm sockets".format(len(sockets)))
        for socket in sockets:
            say("helm socket {0}, offset {1}, rotation {2}".format(
                socket.get_editor_property("socket_name"), socket.get_editor_property("relative_location"),
                socket.get_editor_property("relative_rotation")))
    except Exception as problem:  # noqa: BLE001 - reported, not raised
        say("helm sockets NOT READ (the property is not exposed to scripts): {0}".format(problem))
    try:
        for slot in helm.get_editor_property("static_materials"):
            material = slot.get_editor_property("material_interface")
            say("helm material slot {0}: {1}".format(slot.get_editor_property("material_slot_name"),
                                                     material.get_path_name() if material else "none"))
    except Exception as problem:  # noqa: BLE001
        say("helm material slots NOT READ: {0}".format(problem))
    verdict, nearest, gap = where_the_helm_was_modelled(vector(bounds.origin), head)
    say("THE HELM WAS MODELLED {0}".format(verdict))
    if verdict.startswith("at its own origin"):
        # Its box is in its own space and the bones are in the body's, so a distance between them means nothing.
        return
    for name, point in sorted(head.items(), key=lambda item: distance(vector(bounds.origin), item[1])):
        say("  {0}: {1:.1f} cm from the helm's box centre".format(name, distance(vector(bounds.origin), point)))


def list_every_clip():
    say("")
    say("==== every clip: its length, its notifies, root motion, and how far the root moves ====")
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = registry.get_assets_by_path(FOLDER, recursive=True)
    clips = sorted((str(data.asset_name), data) for data in found
                   if str(data.asset_class_path.asset_name) == "AnimSequence")
    say("{0} clips in {1}".format(len(clips), FOLDER))
    options = unreal.AnimPoseEvaluationOptions()
    for name, data in clips:
        clip = data.get_asset()
        length = clip.get_play_length()
        notifies = unreal.AnimationLibrary.get_animation_notify_events(clip)
        named = ["{0} at {1:.4f} s".format(event.get_editor_property("notify_name"),
                                         unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event))
                 for event in notifies]
        travel = "root not measured"
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, 0.0, options)
        if "root" in [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(pose)]:
            points = []
            for step in range(ROOT_SAMPLES + 1):
                at = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, length * step / ROOT_SAMPLES, options)
                points.append(vector(unreal.AnimPoseExtensions.get_bone_pose(
                    at, "root", unreal.AnimPoseSpaces.WORLD).translation))
            net, furthest = ground_travel(points)
            travel = "root moves {0:.1f} cm across the ground, furthest {1:.1f} cm".format(net, furthest)
        say("{0}: {1:.4f} s; notifies: {2}; root motion {3}; {4}".format(
            name, length, ", ".join(named) or "none",
            "ON" if clip.get_editor_property("enable_root_motion") else "off", travel))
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
        net, furthest = ground_travel([vector(where) for _, where in samples])
        heights = [where.z for _, where in samples]
        top_at = samples[heights.index(max(heights))][0]
        say("  {0}: moved {1:.1f} cm across the ground, furthest {2:.1f} cm; height {3:.1f} to {4:.1f} cm, highest at "
            "{5:.4f} s".format(bone, net, furthest, min(heights), max(heights), top_at))


def main():
    say("==== the War boss's Greystone body, helm and clips ====")
    mesh, head = None, {}
    try:
        mesh, head = measure_the_body()
    except Exception as problem:  # noqa: BLE001 - reported, not raised
        say("the body FAILED part way: {0}".format(problem))
    try:
        measure_the_helm(head)
    except Exception as problem:  # noqa: BLE001
        say("the helm FAILED: {0}".format(problem))
    if list_every_clip() == 0:
        say("NO CLIPS FOUND -- the ParagonGreystone pack is not here. Nothing was measured.")
        say("==== done, nothing measured ====")
        return

    rules = impact_rules()
    options = unreal.AnimPoseEvaluationOptions()
    say("")
    say("==== when each attack strikes, by the three rules ====")
    for attack in ATTACKS:
        try:
            rules["report"]("Greystone", INTERVAL, "{0}/{1}".format(FOLDER, attack), options)
        except Exception as problem:  # noqa: BLE001 - reported, not raised
            say("{0} FAILED: {1}".format(attack, problem))

    say("")
    say("==== THE CONTROL: the same rules on its idle ====")
    try:
        rules["control"]("Greystone", "{0}/{1}".format(FOLDER, CONTROL), options)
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
