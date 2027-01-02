"""Today's body with the camera 8, 12 and 16 m away, on the owner's screen (2560 x 1080: as high as 16:9, more to the sides)."""
import math, pathlib, sys
sys.path[:0] = [str(pathlib.Path(__file__).resolve().parent), str(pathlib.Path(__file__).resolve().parents[1])]
import blender_kit as kit
import numpy as np
bpy = kit.bpy
WIDE = math.degrees(2 * math.atan(math.tan(math.radians(45)) * 9 / 16 * 2560 / 1080))
SIDES = {"front": (0, -1), "beside": (1, 0), "behind": (0, 1)}


def view(folder, name, size=(1280, 540), metres=(8,), sides=SIDES, ahead=500):
    # IT ALWAYS FACES THE PLAYER; only the side the camera looks from changes.
    figure = kit.person(place=(0, -ahead, 0))
    for side in sides:
        x, y = SIDES[side]
        for m in metres:
            at = np.array((0, -ahead, 90.0))
            kit.camera(at + 100 * m * np.array((0.5 * x, 0.5 * y, math.sin(math.radians(60)))), at, WIDE)
            kit.picture(folder / f"{name}_{side}_{m}.png", size)
    for part in figure:
        bpy.data.objects.remove(part)
