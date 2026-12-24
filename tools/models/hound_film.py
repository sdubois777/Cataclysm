"""The Hellhounds' movements looked at and measured: one strip of poses for each movement, and how well paws, floor and joins fit.

blender --background --python hound_film.py -- <folder> bodies                         works the four bodies out once and keeps them there
                                               <folder> measure                        what does not fit, for every hound and movement
                                               <folder> strip <hound|all> <movement> ...   six poses side by side, from the side and from above
                                               <folder> film [<each so-manieth>] [<part>] ...   the pictures of the film in the dungeon's light
"""

from __future__ import annotations

import pathlib
import pickle
import sys

import bpy
import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import hound_clips as clips  # noqa: E402
import hound_models as models  # noqa: E402
import hound_rig as rig  # noqa: E402
import imp_models  # noqa: E402
import skill_models as shared  # noqa: E402
from moving import along  # noqa: E402


def kept(folder, anew=False):
    """name -> (made, joints), worked out once."""
    file = folder / "bodies.pkl"
    if anew or not file.exists():
        file.write_bytes(pickle.dumps({name: models.body(name) for name in models.HOUNDS}))
    return pickle.loads(file.read_bytes())  # our own file, written by the line above


def size_of(name, made, joints):
    return clips.size(name, joints, made[0], made[4])


def measure(folder):
    for name, (made, joints) in kept(folder).items():
        h = size_of(name, made, joints)
        for clip, (make, whole, repeats, _) in clips.CLIPS.items():
            far, deep, jump, last, slides = (0.0, ""), (0.0, 0.0), 0.0, None, 0.0
            for t in np.linspace(0, whole, 41):
                pose = make(h, t)
                bones = rig.solve(joints, pose)
                for paw in clips.PAWS:
                    toe = paw.replace("hand", "claws").replace("foot", "toes")
                    off = float(np.linalg.norm(bones[toe][1] - joints[toe] - getattr(pose, paw)))
                    far = max(far, (off, f"{paw} at {t:.2f}"))
                low = -float(rig.moved(joints, made[0][::3], made[4][::3], bones)[:, 2].min())
                deep = max(deep, (low, round(float(t), 2)))
                row = np.concatenate([bones[k][1] for k in rig.BONES])
                if last is not None:
                    jump = max(jump, float(np.abs(row - last).max()))
                last = row
            if repeats:
                slides = float(np.abs(last - np.concatenate([rig.solve(joints, make(h, 0.0))[k][1] for k in rig.BONES])).max())
            print(f"SM1 {name:8} {clip:15} paw off {far[0]:5.1f} {far[1]:16} deepest {deep[0]:5.1f} at {deep[1]:4} farthest between pictures {jump:5.1f} round {slides:4.1f}", flush=True)


def strip(folder, name, wanted, count=6):
    """Time runs from left to right: exactly from the side, and below it from the game's sixty degrees and half in front. Bright and without perspective, to judge poses."""
    made, joints = kept(folder)[name]
    h, wide = size_of(name, made, joints), 250
    for clip in wanted or clips.CLIPS:
        make, whole, repeats, _ = clips.CLIPS[clip]
        shared.stage(True)
        sun = bpy.data.lights.new("bright", "SUN")
        sun.energy, lamp = 4.0, bpy.data.objects.new("bright", sun)
        lamp.rotation_euler = np.radians((45, 0, -60))
        bpy.context.scene.collection.objects.link(lamp)
        stuff = imp_models.material(folder / "hound")
        poses = [make(h, whole * k / (count if repeats else count - 1)) for k in range(count)]
        for row, (turn, eye, at, high) in enumerate(((0, (-1500, 0, 60), (0, 0, 60), 0), (-40, (-750, 0, 1300), (0, 0, 0), 0))):
            things = [models.put(f"{clip}_{row}_{k}", made, joints, stuff, pose, (0, ((count - 1) / 2 - k) * wide, high), turn) for k, pose in enumerate(poses)]
            kit.camera(eye, at).data.type = "ORTHO"
            bpy.context.scene.camera.data.ortho_scale = count * wide
            kit.picture(folder / f"strip_{name}_{clip}_{row}.png", (2100, 300 + 60 * row))
            for thing in things:
                bpy.data.objects.remove(thing)


# the film in the dungeon's light ------------------------------------------------------------------------------------------

RATE, BLENDS, STEP = 30, 0.10, 1 / 240
#: The player's stand-in (skill-pictures made it; pictures and films only).
PERSON = "C:/sp1_shots/person/person_stands.blend"
RUN, RUSH, PROWL = clips.RUN_SPEED, clips.RUSH_SPEED, clips.PROWL_SPEED


def throws_itself(t):
    """How fast it goes while it notices somebody: it stands while it freezes and is at its full speed when the gallop begins."""
    return RUN * float(clips.ease((t - 0.14) / 0.26))


def lane(t, long=1000.0):
    """The drawn body in the charge: over the last 150 cm it falls behind its true place and slides to a stop (hellhound_handover.md)."""
    begins = (long - 150) / RUSH
    return RUSH if t < begins else 150 * 3.4 / 0.355 * max(1 - (t - begins) / 0.355, 0) ** 2.4


def weaves(t):
    """How fast it turns, in degrees a second, to its left above nought."""
    return 220 * (clips.swell(t, (1.25, 1.45), 1.85, 2.05) - clips.swell(t, (0.30, 0.50), 0.90, 1.10))


def start(x, y, turn, prowls, begins=0.0):
    """One of the pack: it prowls, notices somebody and is in the gallop."""
    return (x, y, turn), ((-begins, "Prowl", PROWL), (prowls, "Notices", throws_itself), (prowls + clips.NOTICES, "Run", RUN))


#: Each part: how long it is; how fast it is shown; where the camera stands (share of the game's way, whom it goes along with and how much of its way, and where it looks beside it);
#: where the player stands and how far it is turned; and for each hound where it begins and is turned to, and its lines `(second, clip, speed[, how fast it turns])`.
PARTS = {
    "prowl": (4.0, 1.0, (0.40, "starved", 1.0, (-20, 40)), None, {"starved": ((-430, -40, 90), ((0.0, "Prowl", PROWL),)), "heavy": ((-560, 150, 84), ((-0.7, "Prowl", PROWL),))}),
    "across": (2.6, 1.0, (0.46, "starved", 1.0, (-60, 0)), None, {"starved": start(-640, 0, 90, 0.80), "ram": start(-780, 165, 88, 0.95, 0.4), "long": start(-560, -115, 91, 0.90, 0.9), "heavy": start(-900, 20, 90, 1.05, 1.3)}),
    "towards": (2.4, 1.0, (0.50, "starved", 0.94, (20, 60)), None, {"starved": start(40, 40, 4, 0.70), "ram": start(-150, 170, 9, 0.85, 0.4), "long": start(210, 130, -7, 0.80, 0.9), "heavy": start(80, 310, 2, 0.95, 1.3)}),
    "slow": (0.84, 0.3, (0.44, "starved", 1.0, (0, 0)), None, {"starved": ((-300, 0, 90), ((0.0, "Run", RUN),))}),
    "curve": (2.5, 1.0, (0.44, "starved", 1.0, (0, 0)), None, {"starved": ((-600, -40, 100), ((0.0, "Run", RUN, weaves),))}),
    "charge": (3.1, 1.0, (0.42, "heavy", 0.95, (20, -45)), (170, 5, -70), {"heavy": ((-600, 95, 90), ((-0.4, "Wait", 0), (0.35, "Rush_WindUp", 0), (1.18, "Rush", lane), (1.88, "Rush_End", lambda t: lane(t + 0.70)), (2.48, "Wait", 0)))}),
}


def pose_of(h, clip, t):
    make, whole, repeats, _ = clips.CLIPS[clip]
    return make(h, t % whole if repeats else min(t, whole))


def way_of(first, lines, long):
    """Where a hound is, how it is turned and how fast it turns, for each small step of the time."""
    (x, y, turn), out = first, []
    for t in np.arange(0, long + STEP, STEP):
        begins, _, speed, *turns = [one for one in lines if one[0] <= t][-1]
        speed, rate = (float(k(t - begins)) if callable(k) else k for k in (speed, turns[0] if turns else 0.0))
        out.append((x, y, turn, rate))
        turn += rate * STEP
        x, y = x + np.sin(np.radians(turn)) * speed * STEP, y - np.cos(np.radians(turn)) * speed * STEP
    return np.array(out)


def at_time(h, lines, way, t):
    """The pose, the place, the turn and how much it glows at a moment; each clip is let into the next in a tenth of a second, as the game does it."""
    k = max(n for n, one in enumerate(lines) if one[0] <= t)
    begins, clip = lines[k][:2]
    pose = pose_of(h, clip, t - begins)
    if k and t - begins < BLENDS:
        pose = along([(0.0, pose_of(h, lines[k - 1][1], t - lines[k - 1][0])), (BLENDS, pose)], t - begins)
    pose = rig.into_a_curve(pose, lambda late: way[max(int((t - late) / STEP), 0), 3])
    glows = 1.0
    if clip == "Rush_WindUp":
        glows = 1 + min((t - begins) / clips.WIND_UP, 1)
    elif clip == "Rush":
        glows = 2.0
    elif clip == "Rush_End":
        glows = 2 - float(clips.ease((t - begins) / 0.4))
    return pose, way[int(t / STEP), :2], way[int(t / STEP), 2], glows


def in_the_room(folder, only=(), every=1, size=(1280, 720), dots=20):
    """The film's pictures, named by their number. `only`: which parts; `every`: only each so-manieth picture."""
    bpy.ops.wm.open_mainfile(filepath=models.ROOM)
    scene, there = bpy.context.scene, set(bpy.data.objects)
    for k in there:
        if "ball" in k.name.lower():
            k.hide_render = True
    # ONLY HOW IT IS WORKED OUT is changed, neither light nor view: on the graphics card and with fewer samples.
    settings = bpy.context.preferences.addons["cycles"].preferences
    settings.compute_device_type = "OPTIX"
    settings.get_devices()
    for one in settings.devices:
        one.use = one.type == "OPTIX"
    scene.cycles.device, scene.cycles.samples, scene.render.use_persistent_data = "GPU", dots, True
    scene.render.threads_mode, scene.render.threads = "FIXED", 4
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = *size, 100
    away = scene.camera.location.copy()
    small = bpy.data.objects.new("metres", None)
    small.scale = (0.01,) * 3
    scene.collection.objects.link(small)
    with bpy.data.libraries.load(PERSON, link=False) as (_, want):
        want.collections = ["person"]
    scene.collection.children.link(want.collections[0])
    player = bpy.data.objects.new("player", None)
    scene.collection.objects.link(player)
    player.parent = small
    for k in want.collections[0].all_objects:
        if k.parent is None:
            k.parent = player
    actors = {}
    for name, (made, joints) in kept(folder).items():
        stuff = imp_models.material(folder / "hound").copy()
        thing = models.put(name, made, joints, stuff)
        thing.parent = small
        lamp = next(k for k in stuff.node_tree.nodes if k.type == "BSDF_PRINCIPLED").inputs["Emission Strength"]
        actors[name] = thing, made, joints, size_of(name, made, joints), lamp, lamp.default_value
    number = 0
    for part, (whole, shown, (near, whom, follows, beside), stands, hounds) in PARTS.items():
        ways = {name: way_of(first, lines, whole) for name, (first, lines) in hounds.items()}
        for k in want.collections[0].all_objects:
            k.hide_render = stands is None
        if stands:
            player.location, player.rotation_euler = (*stands[:2], 0), (0, 0, np.radians(stands[2]))
        for k in range(round(whole / shown * RATE)):
            number += 1
            if (only and part not in only) or k % every:
                continue
            t = k / RATE * shown
            at = follows * at_time(actors[whom][3], hounds[whom][1], ways[whom], t)[1] + beside
            scene.camera.location = away * near + kit.Vector((at[0] / 100, at[1] / 100, 0))
            for name, (thing, made, joints, h, lamp, full) in actors.items():
                thing.hide_render = name not in hounds
                if name not in hounds:
                    continue
                pose, place, turn, glows = at_time(h, hounds[name][1], ways[name], t)
                thing.data.vertices.foreach_set("co", rig.moved(joints, made[0], made[4], rig.solve(joints, pose)).astype(np.float32).ravel())
                thing.data.update()
                thing.location, thing.rotation_euler, lamp.default_value = (*place, 0), (0, 0, np.radians(turn)), full * glows
            scene.render.filepath = str(folder / f"film_{number:04}_{part}.png")
            bpy.ops.render.render(write_still=True)
    print("SM1 film", number, "pictures", round(number / RATE, 1), "seconds", flush=True)


def main():
    folder, what, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    if what == "bodies":
        kept(folder, True)
    elif what == "measure":
        measure(folder)
    elif what == "strip":
        for name in models.HOUNDS if rest[0] == "all" else [rest[0]]:
            strip(folder, name, rest[1:])
    else:
        every = int(rest[0]) if rest and rest[0].isdigit() else 1
        in_the_room(folder, [k for k in rest if not k.isdigit()], every)


if __name__ == "__main__":
    main()
