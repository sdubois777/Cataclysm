"""War's Spear, the third round: the cloth that hangs over a shield's upper edge, and the iron post again with its worn edges pale.

    python war_spear_round_3.py                                     triangles and sizes, no Blender
    blender --background --factory-startup --python-exit-code 1 --python war_spear_round_3.py -- <folder> [names]    one FBX for each part

THE SHIELDS STOOD IN THEIR OWN SHADE and the banner's strip, nailed under the upper band, was not seen as blue-grey (the films of 2026-12-30). They lean
back by 22 degrees now (`FCataclysmWarSpearLooks::LeansBackDegrees`), and THIS CLOTH LIES OVER THE UPPER EDGE of the middle one: 30 cm wide and 45 long,
a hand of it behind the planks and the rest down their front, where the light is. It is made where it lies on the planks of `war_spear_round_2.tall_shield`
and turns about their axle with them. THE POST is `war_machines_more.spike_post`, which says what changed; it is written out from here so that one run
makes all that this round changes. Lengths are centimeters, z is up, a thing looks along +x.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_machines_more import spike_post  # noqa: E402
from war_spear_round_2 import Seen, tall_shield  # noqa: E402
from war_spear_things import AXLE  # noqa: E402

#: From which plank edge to which the cloth lies, how much of it hangs behind, how much lies over the edge and how much hangs down the front.
CLOTH_FROM, CLOTH_WIDE = -17.0, 30.0
BEHIND, OVER, BEFORE = 13.0, 6.5, 25.5
#: How far behind the planks' middle its back hangs and how far before it its front begins: the planks are 4.6 cm thick and the upper band's rivets stand 4.3 out.
BACK, FRONT = -3.4, 3.4


def edge_cloth(seed=561):
    """A torn blue-grey cloth laid over the shield's crooked upper edge: it follows each plank's own height, and only its front swings."""
    cloth = Seen(seed)
    planks = np.vstack(tall_shield()["shield"][0].corners)
    planks = planks[np.abs(planks[:, 0]) < 3.5]
    # `cloth` ends each strip at 0.95 of its length, and the most torn of these three at 0.8 of that: 36 to 45 cm.
    long = (BEHIND + OVER + BEFORE) / 0.95
    cloth.cloth((0, CLOTH_FROM, 0), (0, CLOTH_FROM + CLOTH_WIDE, 0), long, strips=3, rows=14, sag=0.3, folds=1.2, ragged=0.2)
    for part in cloth.corners:
        down, wave = -part[:, 2], part[:, 0].copy()
        # AS HIGH AS THE HIGHEST PLANK WITHIN A HAND TO EITHER SIDE: cloth bridges the steps between two planks and does not fall into them.
        top = np.array([planks[np.abs(planks[:, 1] - y) < 3.5, 2].max() for y in part[:, 1]]) + 1.0
        over, before = np.clip((down - BEHIND) / OVER, 0, 1), np.maximum(down - BEHIND - OVER, 0)
        part[:, 0] = np.where(down < BEHIND, BACK - 0.2 * np.abs(wave), np.where(over < 1, -np.cos(np.pi * over) * FRONT, FRONT + 0.07 * before + 0.5 * np.abs(wave)))
        part[:, 2] = np.where(down < BEHIND, top - 1.0 - (BEHIND - down), np.where(over < 1, top - 1.0 + 1.6 * np.sin(np.pi * over), top - 1.0 - before))
    for face, colour in zip(cloth.faces, cloth.colours, strict=True):
        hangs = np.vstack(cloth.corners)[list(face), 0] > FRONT
        # ONLY WHAT HANGS DOWN THE FRONT SWINGS, more the lower it is; what lies on the edge and behind it is held.
        colour[:, 0] = np.where(hangs, np.clip(colour[:, 0] * long - BEHIND - OVER - 4.0, 0, None) / BEFORE * 0.8, 0.0)
        # AS LIGHT AS THE CLOTH'S PICTURE GIVES IT.
        colour[:, 2] = np.maximum(colour[:, 2], 0.88)
    return {"cloth": (cloth, (0, 0, AXLE))}


THINGS = {"EdgeCloth": edge_cloth, "SpikePost": spike_post}
#: The most triangles each may have: what it has, and a tenth more.
MOST = {"EdgeCloth": 260, "SpikePost": 3000}


def count():
    for name, make in THINGS.items():
        parts = make()
        each = {part: p.triangles() for part, (p, _) in parts.items()}
        low, high = np.min([p.size()[0] for p, _ in parts.values()], 0), np.max([p.size()[1] for p, _ in parts.values()], 0)
        print(f"{name}: {sum(each.values())} triangles of {MOST[name]} {each}, {np.round(high - low).astype(int)} cm, from {np.round(low).astype(int)} to {np.round(high).astype(int)}")


def main():
    import war_machines

    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    from blender_kit import fresh_scene, plain

    fresh_scene()
    grey = plain("grey", (0.2, 0.2, 0.2))  # Unreal puts on M_War, and M_War_Cloth on what is called cloth
    for name in names or THINGS:
        for part, (pile, about) in THINGS[name]().items():
            war_machines.save_fbx(war_machines.build(f"{name}_{part}", pile, np.asarray(about, float), grey), folder)
            print("SM1 file", f"{name}_{part}.fbx", pile.triangles())


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()


__all__ = ["BACK", "BEFORE", "BEHIND", "CLOTH_FROM", "CLOTH_WIDE", "FRONT", "MOST", "OVER", "THINGS", "edge_cloth"]
