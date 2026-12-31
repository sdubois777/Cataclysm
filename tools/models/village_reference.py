"""The pictures of Death's village that the owner was shown, measured as `village_measure.py` measures a view of a floor. Blender.

    blender --background --python tools/models/village_reference.py -- <the look sample's tools/models> <out folder> road,graves

The look sample (`death_village.py`, on its own branch) is built once more exactly as it was for each picture, and where it would draw the
picture, `village_measure.cast` reads from the scene what each point of it shows. Nothing is written into the sample's folder.
"""

import pathlib
import sys

sys.dont_write_bytecode = True
given = sys.argv[sys.argv.index("--") + 1 :]
sys.path.insert(0, given[0])
sys.path.append(str(pathlib.Path(__file__).parent))

import death_village  # noqa: E402
import numpy as np  # noqa: E402
import village_measure  # noqa: E402

out = pathlib.Path(given[1])
out.mkdir(parents=True, exist_ok=True)


def instead(path, size):
    np.savez_compressed(out / f"{pathlib.Path(path).stem}.npz", **village_measure.cast(size[0] // 5, size[1] // 5))
    print("CAST", out / f"{pathlib.Path(path).stem}.npz")


death_village.kit.picture = instead
for shot in given[2].split(","):
    death_village.one(out, 7, 1920, {"figure": death_village.FIGURES[shot], "shot": shot, "samples": "4"})
