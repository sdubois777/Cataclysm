"""December's own scene (`village_scene.py`, the look sample the owner was shown, seed 7) from the GAME's camera, at places by chance.

    blender --background --factory-startup --python tools/models/village_december.py -- <out folder> <seed of the choice> <how many> [only=3] [samples=40]

It is the measure of the generated village: both are drawn with one camera (60 degrees down, 8 m, 2560 by 1080, here at half that
size) and laid side by side. A place is taken by chance in the built part of the scene, where a player could stand: not in a house, not
under the coffin makers' frame, not in an open grave. Each view is a village of its own, fine where that picture looks, as the four
pictures of December were.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import numpy as np
import village_land as vl
import village_scene as scene

#: The built part: from the first houses to the ranks before the chapel, in metres of the scene (x to the right, y away)
BUILT = ((-38.0, -8.0), (42.0, 60.0))
#: The seed the four pictures of December were drawn with, and the size of a view
SEED, SIZE = 7, (1280, 540)


def places(chance, many):
    """Where the player stands, by chance."""
    rng = np.random.default_rng(chance)
    graves = scene.Village(SEED, 16.0, 3, "C:/ws1_shots/village/human_bones.npz").graves
    pits = np.array([g[:2] for g in graves if g[2]] + [d[:2] for d in scene.DUG], float)
    out = []
    while len(out) < many:
        p = rng.uniform(*BUILT)
        in_house = any(np.hypot(*(p - h[:2])) < max(h[3], h[4]) / 2 + 1.5 for h in scene.HOUSES)
        if not in_house and np.hypot(*(p - scene.SHED[:2])) > 7.5 and np.hypot(*(p - scene.WELL)) > 2.5 and np.linalg.norm(pits - p, axis=1).min() > 1.8:
            out.append(p)
    return out


def main():
    given = sys.argv[sys.argv.index("--") + 1 :]
    folder, chance, many = pathlib.Path(given[0]), int(given[1]), int(given[2])
    options = dict(x.split("=", 1) for x in given[3:])
    folder.mkdir(parents=True, exist_ok=True)
    draw = scene.kit.picture
    # The scene draws 16 to 9; the game's picture is 2560 by 1080.
    scene.kit.picture = lambda path, size, *more, **named: draw(path, SIZE, *more, **named)
    only = {int(v) for v in options["only"].split(",")} if "only" in options else None
    for number, p in enumerate(places(chance, many), 1):
        print(f"DECEMBER view {number}, choice {chance}: the player at {p[0]:.1f}, {p[1]:.1f}", flush=True)
        if only is None or number in only:
            scene.SHOTS["view"] = ((float(p[0]), float(p[1])), 100 * vl.ARM)
            scene.one(folder, SEED, SIZE[0], {"shot": "view", "figure": f"{p[0]:.2f},{p[1]:.2f}", "name": f"december_view_{number}", "samples": options.get("samples", "40")})


if __name__ == "__main__":
    main()
