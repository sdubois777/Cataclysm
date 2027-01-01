"""Mail and wool FOR THE GAME: the pictures of the light nets (`player_mail_light.py`), baked from the fine set in its materials (`player_mail_colour.py`).

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_mail_bake.py --
    B <bodies' folder> <work folder> <Sex> [tag=_f] [slots=Chest,...] [size=1.0]

writes `<work folder>/game/bake_<Sex>_<Slot>_<Solid|Soft>_<colour|normal|orm|wear>.png`, as `player_robes_bake.baked` writes the robes': the CLEAN piece, and
as a picture of its own how early each place of it wears. THE RINGS ARE IN THE NORMAL PICTURE, at the finest level they have: what the engine makes of
them from afar is its own sum (`mail_rings.roughened`; `COMPOSED` in `gear_look_mail.py`).
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import blender_kit as kit  # noqa: E402
import mail_rings as mr  # noqa: E402
import player_clothes_body as pb  # noqa: E402
import player_mail_colour as colour  # noqa: E402
import player_mail_laid as pl  # noqa: E402
import player_mail_light as light  # noqa: E402
import player_robes_bake as bake  # noqa: E402

#: How far over the light net a ray begins, cm: over all that lies on a piece, and under nothing of its own. In the armpit one length is
#: too short for the folds and the next already inside the arm: each place takes the first that meets the cloth from outside.
REACH = {("Chest", "Gear_Solid"): (1.0, 0.45, 1.6, 2.4), ("Chest", "Gear_Soft"): (1.0, 0.3), ("Pants", "Gear_Solid"): (1.0, 0.4), "Chest": 1.0, "Shoulders": 0.5, "Hands": 0.5, "Belt": 0.7, "Pants": 1.0, "Boots": 0.6, "Head": 0.7}

#: What the fine pieces show a ray that comes from behind, in the picture's numbers.
INSIDE = (13, 11, 10)


def main(words):
    import bpy

    options = dict(w.split("=", 1) for w in words if "=" in w)
    bodies, work, sex = (w for w in words if "=" not in w)
    work = pathlib.Path(work)
    kit.fresh_scene()
    kit.use_graphics_card(16)
    bpy.context.scene.cycles.use_denoising = False
    body = pb.body_now(pathlib.Path(bodies), sex, "Middle")
    parts = pl.parts_of(work / f"laid_{sex}_Middle{options.get('tag', '_f')}.npz")
    things = colour.dressed(body, parts, 1.0, mr.levels(np.load(work / "rings.npz")["tile"]), 0.02)
    bake.baked(work / "game", sex, {name: thing for name, (_, thing) in things.items()}, options, light.SIDES, REACH, INSIDE)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1:])
