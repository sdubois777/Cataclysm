"""Puts together what the editor's import of the Nexus reads, out of the folder the light body and its export were written into.

    python tools/models/void_nexus/nexus_send.py <folder of the light body> <folder to send, new or empty>

It needs no Blender. The three bodies, the seventeen movements and their table are copied as they are, and so are the normals and the third
picture of each set. THE TWO COLOUR PICTURES GO IN AT HALF THEIR LIGHT: the engine's fixed exposure draws a base colour about twice as bright
as Blender draws the same number (found on Death's boss in its first engine run, 2027-01-01), and a skin that is nearly black here stood
grey there. `tools/void_nexus_film.py` measures the skin against the floor in the game's stills and says when that is off.
"""
import pathlib
import shutil
import sys

import numpy as np
from PIL import Image

#: How much of its light a colour keeps.
KEEPS = 0.5
SETS = ("skin", "mouth")


def in_light(coded):
    """The light a picture's numbers stand for: the sRGB curve, 0 to 1."""
    return np.where(coded <= 0.04045, coded / 12.92, ((coded + 0.055) / 1.055) ** 2.4)


def coded(light):
    return np.where(light <= 0.0031308, light * 12.92, 1.055 * np.maximum(light, 0.0) ** (1 / 2.4) - 0.055)


def darker(picture, keeps=KEEPS):
    """The same picture with `keeps` of its light; what lies beside the colours, such as how much of it is there, stays."""
    numbers = np.asarray(picture.convert("RGBA"), np.float64) / 255.0
    numbers[..., :3] = coded(in_light(numbers[..., :3]) * keeps)
    return Image.fromarray(np.round(numbers * 255.0).astype(np.uint8), "RGBA").convert(picture.mode)


def main(light, send):
    light, send = pathlib.Path(light), pathlib.Path(send)
    if send.exists() and any(send.iterdir()):
        raise SystemExit(f"{send} holds something already; name a new or empty folder")
    send.mkdir(parents=True, exist_ok=True)
    copied = sorted(light.glob("VoidNexus*.fbx")) + [light / "VoidNexus_clips.json"]
    copied += [light / f"nexus_{one}_{kind}.png" for one in SETS for kind in ("normal", "rough_shade_glow")]
    for file in copied:
        shutil.copyfile(file, send / file.name)
    for one in SETS:
        darker(Image.open(light / f"nexus_{one}_colour.png")).save(send / f"nexus_{one}_colour.png")
    print(f"{len(copied)} files copied and {len(SETS)} colour pictures at {KEEPS:g} of their light, in {send}")


if __name__ == "__main__":
    main(*sys.argv[1:3])
