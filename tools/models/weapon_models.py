"""The whip and the wand of `weapon_shapes.py` in Blender: their pictures, a look at them, and the files for the game.

    blender --background --factory-startup -t 4 --python weapon_models.py -- pictures <folder> [<part> ...]
    blender --background --factory-startup -t 4 --python weapon_models.py -- look <folder>
    blender --background --factory-startup -t 4 --python weapon_models.py -- export <folder>

`pictures` writes the one set both wear, 1024 dots each way: `weapon_colour.png`, `weapon_normal.png`, `weapon_rough_shade_glow.png`
(nothing glows: its third part is black). `export` writes `Whip.fbx` and `Wand.fbx`; `weapon_import.py` brings them into the game.

NOTHING HERE USES AN ART PACK, so the models and their pictures may go into git.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import skill_models as models  # noqa: E402
import skill_shapes as shapes  # noqa: E402
import weapon_shapes as weapons  # noqa: E402

models.SIZE = 1024
MODELS = {"Whip": weapons.whip, "Wand": weapons.wand}


def old_wood():
    """Dark wood and iron as `models.grip` makes them, and bone that is older and browner than there, without its grain of sand."""
    n = kit.Nodes("fine_wand")
    open_, rim, iron, tip = (n.layer(k) for k in ("open", "rim", "iron", "tip"))
    fine, wide = n.noise(0.35, 6, 0.65), n.noise(2.4, 4, 0.6)
    wood = n.mix((0.020, 0.013, 0.009), (0.066, 0.040, 0.024), n.fit(wide, 0.34, 0.68))
    wood = n.mix(wood, (0.110, 0.071, 0.043), n.math("MULTIPLY", rim, n.fit(fine, 0.4, 0.7, 0.1, 0.7)))
    bone = n.mix((0.17, 0.115, 0.066), (0.47, 0.40, 0.29), n.math("ADD", n.fit(tip, 0.55, 1.0, 0.0, 0.85), n.fit(fine, 0.3, 0.7, 0.0, 0.15)))
    metal = n.mix((0.055, 0.052, 0.050), (0.17, 0.165, 0.16), n.math("MULTIPLY", rim, n.fit(fine, 0.3, 0.7, 0.3, 1.0)))
    metal = n.mix(metal, (0.060, 0.030, 0.017), n.fit(wide, 0.50, 0.66, 0, 0.75))
    colour = n.mix(n.mix(wood, bone, n.fit(tip, 0.2, 0.5)), metal, iron)
    n.set(Base_Color=n.mix((0.006, 0.004, 0.003), colour, n.fit(open_, 0.10, 0.80)), Roughness=n.fit(fine, 0.3, 0.7, 0.46, 0.72), Emission_Strength=0.0, Normal=n.bump(fine, 0.03))
    return n.material


def pairs():
    boxes = weapons.BOXES
    yield "handle", shapes.fine_handle(), models.grip(), shapes._rod(shapes.handle_place, boxes["handle"], np.linspace(0, 1, 140), 32), 0.35
    yield "wand", weapons.fine_wand(), old_wood(), shapes._rod(weapons.wand_place, boxes["wand"], np.linspace(0, 1, 160), 32), 0.5
    yield "plait", shapes.fine_plait(), models.grip(), shapes._rod(shapes.plait_place, boxes["plait"], np.linspace(0, 1, 120), 28), 0.35


def further(one, _kind):
    """What the material reads of a corner, besides its colour: where it hangs (along the handle, across it, up) and how much it follows that."""
    return [one.shut[:, :2] * (one.late > 0)[:, None], np.stack((one.shut[:, 2] * (one.late > 0), one.late), 1)]


def colours(one):
    """Red says how far a corner may sway, green when it begins."""
    return np.stack((one.sway, one.phase, 0 * one.sway, 0 * one.sway + 1), 1)


def turned(pitch, yaw, roll=0.0):
    """A hand's turn: +Z tipped by `pitch` degrees from upright toward `yaw`, after a roll about itself."""
    c, s = np.cos(np.radians((pitch, yaw, roll))), np.sin(np.radians((pitch, yaw, roll)))
    tip = np.array(((c[0], 0, s[0]), (0, 1, 0), (-s[0], 0, c[0])))
    about = lambda k: np.array(((c[k], -s[k], 0), (s[k], c[k], 0), (0, 0, 1)))  # noqa: E731
    return about(1) @ tip @ about(2)


def put(name, material, turn, place):
    one = MODELS[name]()
    thing = models.light_thing(name, one, weapons.hanging(one, turn, place))
    thing.data.materials.append(material)
    return thing


def scene(folder, light):
    models.stage(light)
    wears = models.worn(folder, 0.0, 0.0, "weapon")
    kit.person(place=(0, 0, 0))
    # AS A PLAYER HOLDS THEM: the whip in the right hand, the wand in the left; then each again alone, turned another way.
    put("Whip", wears, turned(78, -80, 90), (-29, -6, 84))
    put("Wand", wears, turned(60, -70), (29, -6, 84))
    put("Whip", wears, turned(35, 200, 40), (-150, 0, 95))
    put("Wand", wears, turned(25, 240), (130, -10, 95))


def look(folder):
    for floor in ("dark", "light"):
        scene(folder, floor == "light")
        kit.game_camera(800, (0, 0, 70))
        kit.picture(folder / f"game_{floor}.png", (3840, 2160), (0.34, 0.33, 0.66, 0.67))
    for name, place, at, wide in (("whip", (-260, -190, 130), (-148, 0, 68), 30), ("whip_low", (-150, -230, 60), (-148, 0, 62), 26), ("wand", (165, -95, 130), (126, -14, 108), 27), ("hand", (-90, -260, 170), (0, 0, 80), 34)):
        kit.camera(place, at, wide)
        kit.picture(folder / f"near_{name}.png", (1000, 1000))


def main():
    what, folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if what == "pictures":
        models.pictures(folder, names, pairs, weapons.BOXES, "weapon")
    elif what == "look":
        look(folder)
    else:
        models.export(folder, names, MODELS, further, colours, "weapon")


if __name__ == "__main__":
    main()
