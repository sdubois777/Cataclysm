"""A look at the stone of `stone_pictures.py` in Blender: several pictures side by side, from the game's camera and from near.

    python blender_slot.py --background --factory-startup -t 4 --python stone_models.py -- <folder>
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import skill_models as shared  # noqa: E402

bpy = kit.bpy


def laid(name, corners, long, material):
    """A flat sheet of four corners, its picture repeated every `long` centimetres."""
    thing = kit.new_mesh(name, corners, [(0, 1, 2, 3)], False)
    wide, high = (sum((a - b) ** 2 for a, b in zip(corners[k], corners[0], strict=True)) ** 0.5 / long for k in (1, 3))
    thing.data.uv_layers.new(name="UVMap").uv.foreach_set("vector", [0, 0, wide, 0, wide, high, 0, high])
    thing.data.materials.append(material)
    return thing


def main():
    folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1])
    shared.stage(True)
    bpy.data.objects.remove(bpy.data.objects["floor"])
    floor, wall = (shared.worn(folder, 0.0, 0.0, f"stone_{k}", third="rough_shade_height") for k in ("floor", "wall"))
    laid("ground", [(-2400, -2400, 0), (2400, -2400, 0), (2400, 2400, 0), (-2400, 2400, 0)], 800, floor)
    laid("side", [(-2400, 420, 0), (2400, 420, 0), (2400, 420, 400), (-2400, 420, 400)], 400, wall)
    kit.person(place=(-60, 40, 0))
    kit.game_camera(800, (0, 0, 45))
    kit.picture(folder / "look_game.png", (1920, 1080))
    kit.camera((-120, -330, 160), (60, 60, 40), 30)
    kit.picture(folder / "look_near.png", (1500, 1000))
    kit.camera((-250, 40, 170), (60, 420, 150), 30)
    kit.picture(folder / "look_wall.png", (1500, 1000))


if __name__ == "__main__":
    main()
