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

RATE, BLENDS = 30, 0.10
#: The player's stand-in (skill-pictures made it; pictures and films only).
PERSON = "C:/sp1_shots/person/person_stands.blend"
RUN, RUSH = clips.RUN_SPEED, clips.RUSH_SPEED
#: Each part: how long it is; how the player is turned; and for each hound its places, `(second, clip, x, y, degrees, speed)`: from that second it plays the clip, there, looking that way, and moves ahead so fast.
#: What a hound does before its first line is not shown.
PARTS = {
    "past": (2.7, 20, {"ram": ((0.0, "Run", -760, 75, 90, RUN),), "starved": ((0.6, "Run", 800, -115, -86, RUN),)}),
    "bites": (3.9, -62, {"long": ((0.0, "Run", -530, -20, 86, RUN), (0.50, "Wait", -140, 7, 86, 0), (0.85, "Bite_Left", -140, 7, 86, 0), (1.95, "Bite_Right", -140, 7, 86, 0), (2.85, "Wait", -140, 7, 86, 0))}),
    "warning": (2.2, -70, {"heavy": ((0.0, "Wait", -330, 95, 90, 0), (0.70, "Rush_WindUp", -330, 95, 90, 0), (1.53, "Rush", -330, 95, 90, RUSH))}),
    "slide": (2.0, 80, {"heavy": ((0.0, "Rush", -760, 95, 90, RUSH), (0.70, "Rush_End", 240, 95, 90, 0), (1.30, "Wait", 240, 95, 90, 0))}),
    "deaths": (4.4, 15, {"starved": ((0.0, "Run", -790, 40, 88, RUN), (0.75, "Death_GoesOn", -228, 20, 88, 0)), "ram": ((0.0, "Wait", 60, 175, 30, 0), (1.25, "Death_Thrown", 60, 175, 30, 0)), "long": ((0.0, "Wait", 250, -30, -70, 0), (1.9, "Death_BurnsOut", 250, -30, -70, 0))}),
}


def pose_of(h, clip, t):
    make, whole, repeats, _ = clips.CLIPS[clip]
    return make(h, t % whole if repeats else min(t, whole))


def at_time(h, lines, t):
    """The pose, the place, the turn and how much it still glows at a moment; each clip is let into the next in a tenth of a second, as the game does it."""
    k = max((n for n, one in enumerate(lines) if one[0] <= t), default=None)
    if k is None:
        return None
    begins, clip, x, y, turn, speed = lines[k]
    pose = pose_of(h, clip, t - begins)
    if k and t - begins < BLENDS:
        pose = along([(0.0, pose_of(h, lines[k - 1][1], t - lines[k - 1][0])), (BLENDS, pose)], t - begins)
    way = np.array((np.sin(np.radians(turn)), -np.cos(np.radians(turn))))
    burn = 1.0
    if clip.startswith("Death"):
        whole = clips.CLIPS[clip][1]
        burn = float(1 - clips.ease((t - begins) / whole)) if clip == "Death_BurnsOut" else float(1 - 0.92 * clips.ease((t - begins - 0.3) / (whole - 0.3)))
    return pose, np.array((x, y)) + way * speed * (t - begins), turn, burn


def in_the_room(folder, only=(), every=1, size=(1280, 720), dots=32):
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
    scene.camera.location *= 5 / 8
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
    for part, (whole, faces, hounds) in PARTS.items():
        player.rotation_euler = (0, 0, np.radians(faces))
        for k in range(round(whole * RATE)):
            number += 1
            if (only and part not in only) or k % every:
                continue
            for name, (thing, made, joints, h, lamp, full) in actors.items():
                now = at_time(h, hounds[name], k / RATE) if name in hounds else None
                thing.hide_render = now is None
                if now is None:
                    continue
                pose, place, turn, burn = now
                thing.data.vertices.foreach_set("co", rig.moved(joints, made[0], made[4], rig.solve(joints, pose)).astype(np.float32).ravel())
                thing.data.update()
                thing.location, thing.rotation_euler, lamp.default_value = (*place, 0), (0, 0, np.radians(turn)), full * burn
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
