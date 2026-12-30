"""Where a clip puts the body it plays on, step by step: does it move it away, or shrink it?

Runs inside the Unreal editor's Python interpreter, not the system Python, and only where the clip's
pack is (the Paragon packs are gitignored):

    python tools/run_editor_python.py <absolute path to this file>

WHY THIS EXISTS. The project owner, 2026-12-27, of War's last boss: "he glitched out and went
invisible". The fight played by itself on 2026-12-30 showed it: about 1.5 s into `Ability_Ultimate`,
the clip of his stone, his body and his shadow are gone between two pictures, and he is not drawn
again. The log's line said his bones were their own size and his mesh was where it rests. What was
not known is what the clip does to his bones there. This prints it.

WHAT IT PRINTS, for each clip, at 61 moments from its beginning to its end (60 steps):

* where the root and the pelvis are in the body's own space, and how large (their scale there);
* the middle of all bones, how far it is from the middle of the pose the body was made in, and how
  far the furthest bone is from that middle;
* how many bones are under half their size or over twice it, and the smallest;
* and after the table, every bone that jumps more than `JUMP_CM` between two moments, or whose
  size crosses half or twice, with the moment.

WHAT IT FOUND, 2026-12-30 (362 lines). `Ability_Ultimate`, 4.367 s, is Greystone's leap into the sky and
his landing: the ROOT bone is at nought until 1.528 s and 3,944 cm up at 1.601 s, climbs to 4,106 cm at
2.4 s, is 138 cm up at 3.275 s and on the ground at 3.348 s; he then rises from a crouch and stands by
3.93 s. At the Warlord's size that is 98 m: his body leaves the screen, and the engine brings the bones
of a body up to date only while it was drawn in the last second, so he stayed gone. No bone changes its
size. The Warlord now plays the clip's first 1.3 s, holds that pose, and plays its last second
(`ACataclysmWarlordCharacter::StoneClipHoldAtSeconds`); `Cataclysm.ClipBody.` reads every clip an enemy
or a minion has loaded for the same fault, in the editor's tests.

A CLIP OF ANOTHER PACK: set `CATACLYSM_CLIP_PATHS` to its asset paths, separated by `;`.

WHAT IT CHANGES. Nothing. It loads assets and evaluates poses, and saves, writes and sets nothing.
Every line it prints begins `CLIPBODY|` in `game/Saved/Logs/run_editor_python.log`.
"""

import math
import os

import unreal

GREYSTONE = "/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/"

#: The stone of War's last boss, the single pose the pack holds beside it, and for comparison the leap before it
#: and his idle.
CLIPS = (
    GREYSTONE + "Ability_Ultimate",
    GREYSTONE + "Ability_Ultimate_FrozenPose",
    GREYSTONE + "Ability_E",
    GREYSTONE + "Idle",
)

#: Steps across a clip: 61 moments.
STEPS = 60

#: A bone that goes further than this between two moments has jumped. A swung sword's tip does about 60 cm in a
#: sixtieth of a 4 s clip.
JUMP_CM = 100.0

#: Under this share of its size, or over the other, a bone is the wrong size.
SMALL = 0.5
LARGE = 2.0

#: The bones the body hangs on. The first of each present is printed.
ROOT_NAMES = ("root", "Root")
PELVIS_NAMES = ("pelvis", "Pelvis", "hips", "Hips")


def say(line):
    unreal.log("CLIPBODY| " + str(line))


# ---- pure helpers: plain numbers in, plain numbers out, so the system Python can test them ----

def distance(a, b):
    """Straight-line distance between two (x, y, z) points."""
    return math.sqrt(sum((p - q) ** 2 for p, q in zip(a, b, strict=True)))


def middle_and_reach(points):
    """(the middle of the box round `points`, how far the furthest of them is from it)."""
    if not points:
        return (0.0, 0.0, 0.0), 0.0
    low = [min(point[axis] for point in points) for axis in range(3)]
    high = [max(point[axis] for point in points) for axis in range(3)]
    middle = tuple((low[axis] + high[axis]) / 2.0 for axis in range(3))
    return middle, max(distance(point, middle) for point in points)


def size_of(scale):
    """One number for a bone's (x, y, z) scale: the largest of the three by its amount."""
    return max(abs(part) for part in scale)


def wrong_sizes(sizes, small=SMALL, large=LARGE):
    """(how many of `sizes` are under `small` or over `large`, the smallest, the largest)."""
    wrong = sum(1 for size in sizes if size < small or size > large)
    return wrong, (min(sizes) if sizes else 1.0), (max(sizes) if sizes else 1.0)


def jumps(before, after, most_cm=JUMP_CM):
    """The bones that are further than `most_cm` apart in two poses, as (name, cm), the furthest first.

    Both poses map a bone's name to its (x, y, z).
    """
    found = [(name, distance(before[name], after[name])) for name in after if name in before]
    return sorted(((name, far) for name, far in found if far > most_cm), key=lambda one: -one[1])


def crossings(before, after, small=SMALL, large=LARGE):
    """The bones whose size is wrong in `after` and was not in `before`, as (name, size)."""
    def wrong(size):
        return size < small or size > large
    return sorted((name, size) for name, size in after.items() if wrong(size) and not wrong(before.get(name, 1.0)))


def clips_asked_for(setting, default=CLIPS):
    """The clips named in `CATACLYSM_CLIP_PATHS`, or the default ones."""
    named = tuple(part.strip() for part in (setting or "").split(";") if part.strip())
    return named or tuple(default)


# ---- the editor's side ----

def vector(v):
    return (float(v.x), float(v.y), float(v.z))


def pose_of(pose, bones):
    """({bone: place}, {bone: size}) of a pose, in the body's own space."""
    places, sizes = {}, {}
    for bone in bones:
        transform = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        places[bone] = vector(transform.translation)
        sizes[bone] = size_of(vector(transform.scale3d))
    return places, sizes


def first_of(names, bones):
    return next((name for name in names if name in bones), None)


def measure(path, options):
    say("")
    say("==== {0} ====".format(path))
    clip = unreal.load_asset(path)
    if clip is None:
        say("NOT FOUND -- its pack is not here.")
        return
    length = clip.get_play_length()
    start = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, 0.0, options)
    bones = [str(bone) for bone in unreal.AnimPoseExtensions.get_bone_names(start)]
    root, pelvis = first_of(ROOT_NAMES, bones), first_of(PELVIS_NAMES, bones)
    say("{0:.3f} s long, {1} bones; root bone: {2}; pelvis bone: {3}".format(length, len(bones), root, pelvis))

    made_places = {}
    try:
        made = unreal.AnimPoseExtensions.get_reference_pose(clip.get_editor_property("skeleton"))
        for bone in bones:
            made_places[bone] = vector(unreal.AnimPoseExtensions.get_ref_bone_pose(
                made, bone, unreal.AnimPoseSpaces.WORLD).translation)
    except Exception as problem:  # noqa: BLE001 - said, and the clip's first moment stands in
        say("the pose the body was made in was NOT READ ({0}); the clip's first moment stands in for it".format(problem))
        made_places, _ = pose_of(start, bones)
    made_middle, made_reach = middle_and_reach(list(made_places.values()))
    say("as it was made: the bones' middle at ({0:.0f}, {1:.0f}, {2:.0f}), the furthest bone {3:.0f} cm from it{4}".format(
        made_middle[0], made_middle[1], made_middle[2], made_reach,
        "; pelvis at ({0:.0f}, {1:.0f}, {2:.0f})".format(*made_places[pelvis]) if pelvis else ""))
    say("   time | root place          size | pelvis place        size | middle from made | furthest bone | wrong size (smallest)")

    events = []
    furthest_middle, smallest_ever = (0.0, 0.0), (1.0, 0.0)
    before_places, before_sizes = None, None
    for step in range(STEPS + 1):
        time = length * step / float(STEPS)
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, time, options)
        places, sizes = pose_of(pose, bones)
        middle, reach = middle_and_reach(list(places.values()))
        away = distance(middle, made_middle)
        wrong, smallest, _ = wrong_sizes(list(sizes.values()))
        if away > furthest_middle[0]:
            furthest_middle = (away, time)
        if smallest < smallest_ever[0]:
            smallest_ever = (smallest, time)

        def part(bone, places=places, sizes=sizes):
            if bone is None:
                return "           none          "
            where = places[bone]
            return "({0:6.0f},{1:6.0f},{2:6.0f}) {3:5.2f}".format(where[0], where[1], where[2], sizes[bone])
        say("{0:7.3f} | {1} | {2} | {3:13.0f} cm | {4:10.0f} cm | {5:3d} of {6} ({7:.2f})".format(
            time, part(root), part(pelvis), away, reach, wrong, len(bones), smallest))

        if before_places is not None:
            for name, far in jumps(before_places, places)[:8]:
                events.append("{0:.3f} s: {1} jumps {2:.0f} cm, to ({3:.0f}, {4:.0f}, {5:.0f})".format(
                    time, name, far, *places[name]))
            for name, size in crossings(before_sizes, sizes)[:8]:
                events.append("{0:.3f} s: {1} is {2:.2f} of its size".format(time, name, size))
        before_places, before_sizes = places, sizes

    say("the bones' middle is furthest from where it was made at {0:.3f} s: {1:.0f} cm".format(
        furthest_middle[1], furthest_middle[0]))
    say("the smallest bone of the whole clip is {0:.2f} of its size, at {1:.3f} s".format(*smallest_ever))
    if events:
        say("{0} jumps of more than {1:.0f} cm between two moments, and sizes that cross {2} or {3} (at most 8 a moment):".format(
            len(events), JUMP_CM, SMALL, LARGE))
        for event in events[:80]:
            say("  " + event)
    else:
        say("no bone jumps more than {0:.0f} cm between two moments, and none crosses {1} or {2} of its size".format(
            JUMP_CM, SMALL, LARGE))


def main():
    say("==== where each clip puts the body, at {0} steps ====".format(STEPS))
    options = unreal.AnimPoseEvaluationOptions()
    for path in clips_asked_for(os.environ.get("CATACLYSM_CLIP_PATHS")):
        try:
            measure(path, options)
        except Exception as problem:  # noqa: BLE001 - reported, not raised
            say("{0} FAILED: {1}".format(path, problem))
    say("")
    say("==== done ====")


main()
