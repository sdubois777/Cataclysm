"""The loincloths whose loose end would stand off the body are cut back to what lies on it.

    python light_trim.py <light folder>

A corpse's loincloth has no bone of its own: it turns with its corpse. Where one hangs free below the hip, it hangs down only while
the giant stands as it was modelled; on a corpse that is turned over with an arm, or that lies under the creeping chest, the loose
end stands off as a stiff strip (measured 2027-01-01: the four below stood more than 60 degrees off from hanging down in 185 to 693
of the 1,617 pictures of the 26 clips, one of them in every creeping picture). The body has its 150 bones, so they cannot hang by
themselves. So of these four the faces that are nowhere near the body are taken away, in all three levels; what is wrapped round the
hip stays. No corner is taken away or moved, so every bone's lever and every clip stay as they were.

What it has cut carries the array `trimmed`. A body without it is a new build: that one is kept beside it as
`body_<n>_untrimmed.npz`, and the cut is always made from that copy, so running it twice changes nothing more.
"""
import json
import pathlib
import shutil
import sys

import numpy as np

#: The corpses whose loincloth has a loose end of more than 10 cm off the body, 40 cm and longer (cloth_free.py of the work folder).
LOOSE = ("c_arm_l_20", "c_arm_r_24", "c_belly_0", "c_belly_1")
OFF = 8.0                 # a face goes when each of its corners is farther than this from everything that is not cloth, in cm
CLOTH = ("hipcloth", "cloth", "torn", "rope")


def trim(folder: pathlib.Path, level: int, names: list[str]) -> tuple[int, int]:
    """Faces before and after."""
    here, whole = folder / f"body_{level}.npz", folder / f"body_{level}_untrimmed.npz"
    if "trimmed" not in np.load(here, allow_pickle=False).files:
        shutil.copyfile(here, whole)
    body = dict(np.load(whole, allow_pickle=False))
    corners, faces, stuff = body["corners"], body["faces"], body["stuff"]
    main = body["bone"][np.arange(len(corners)), body["weight"].argmax(1)]
    solid = np.ones(len(corners), bool)
    solid[np.unique(faces[np.isin(stuff, CLOTH)])] = False
    firm = corners[solid]
    goes = np.zeros(len(faces), bool)
    for name in LOOSE:
        mine = np.where((stuff == "hipcloth") & (main[faces] == names.index(name)).all(1))[0]
        ids = np.unique(faces[mine])
        far = {int(i): float(np.linalg.norm(firm - corners[i], axis=1).min()) for i in ids}
        goes[mine] = [all(far[int(i)] > OFF for i in faces[f]) for f in mine]
    for key, value in body.items():
        if value.shape[:1] == (len(faces),):
            body[key] = value[~goes]
    np.savez_compressed(here, trimmed=np.asarray(int(goes.sum())), **body)
    return len(faces), int((~goes).sum())


def main():
    folder = pathlib.Path(sys.argv[1])
    names = [bone["name"] for bone in json.load(open(folder / "bones.json"))["bones"]]
    for level in range(3):
        before, after = trim(folder, level, names)
        print(f"LIGHT TRIM: level {level}: {before} faces, {before - after} of loose loincloth taken away, {after} left", flush=True)


if __name__ == "__main__":
    main()
