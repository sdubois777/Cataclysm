"""The Hellhounds' movements looked at and measured: one strip of poses for each movement, and how well paws, floor and joins fit.

blender --background --python hound_film.py -- <folder> bodies                         works the four bodies out once and keeps them there
                                               <folder> measure                        what does not fit, for every hound and movement
                                               <folder> strip <hound> <movement> ...   eight poses side by side, from the side and from in front
                                               <folder> film <hound> <movement>        every picture of it, for a film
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


def kept(folder, anew=False):
    """name -> (made, joints), worked out once."""
    file = folder / "bodies.pkl"
    if anew or not file.exists():
        file.write_bytes(pickle.dumps({name: models.body(name) for name in models.HOUNDS}))
    return pickle.loads(file.read_bytes())  # our own file, written by the line above


def size(name, made, joints):
    return clips.size(name, joints, made[0], made[4])


def measure(folder):
    for name, (made, joints) in kept(folder).items():
        h = size(name, made, joints)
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


def strip(folder, name, wanted, count=8):
    """The poses stand behind each other to the left and are seen exactly from the side, then turned to half in front."""
    made, joints = kept(folder)[name]
    h = size(name, made, joints)
    for clip in wanted or clips.CLIPS:
        make, whole, repeats, _ = clips.CLIPS[clip]
        shared.stage(True)
        bpy.context.scene.cycles.samples = 16
        stuff = imp_models.material(folder / "hound")
        wide = 215
        for row, turn in enumerate((0, 50)):
            for k in range(count):
                models.put(f"{clip}_{row}_{k}", made, joints, stuff, make(h, whole * k / (count if repeats else count - 1)), (0, (k - (count - 1) / 2) * wide, 0) if row == 0 else (520, (k - (count - 1) / 2) * wide, 0), turn)
        kit.camera((-1900, 0, 900), (210, 0, 60), 50)
        kit.picture(folder / f"strip_{name}_{clip}.png", (2400, 900))


def film(folder, name, clip, rate=30):
    made, joints = kept(folder)[name]
    h = size(name, made, joints)
    make, whole, repeats, _ = clips.CLIPS[clip]
    shared.stage(True)
    stuff = imp_models.material(folder / "hound")
    thing = models.put(clip, made, joints, stuff, make(h, 0.0))
    kit.camera((-420, -330, 260), (0, -10, 55), 32)
    (folder / f"film_{name}_{clip}").mkdir(exist_ok=True)
    for k in range(int(round(whole * rate))):
        thing.data.vertices.foreach_set("co", rig.moved(joints, made[0], made[4], rig.solve(joints, make(h, k / rate))).astype(np.float32).ravel())
        thing.data.update()
        kit.picture(folder / f"film_{name}_{clip}" / f"{k:03}.png", (640, 480))


def main():
    folder, what, *rest = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    if what == "bodies":
        kept(folder, True)
    elif what == "measure":
        measure(folder)
    elif what == "strip":
        strip(folder, rest[0], rest[1:])
    else:
        film(folder, *rest)


if __name__ == "__main__":
    main()
