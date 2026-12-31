"""The picture of chance that Death's village reads in the game: `python tools/village_noise.py <folder>` writes `village_noise.png`.

512 points a side, and it comes again without a seam. Red: lumps an eighth of the picture wide with two finer sizes in them;
green: lumps an eighth wide and nothing finer; blue: lumps a thirty-second wide. EVERY VALUE IS AS COMMON AS EVERY OTHER, so
"above one half" is half of the ground whatever size the picture is read at. The ground's material reads it at several sizes and
turns where the drawing read the picture `which`, whose cells showed at the frost's rim (`docs/Death_Village_Plan.md`).
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

SIDE = 512


def lumps(rng, many: int) -> np.ndarray:
    """Smooth chance that comes again: `many` lumps along each side."""
    table = rng.uniform(-1, 1, (many, many))
    at = np.arange(SIDE) * many / SIDE
    i, s = np.floor(at).astype(int), at - np.floor(at)
    s = s * s * (3 - 2 * s)
    rows = table[i % many] * (1 - s)[:, None] + table[(i + 1) % many] * s[:, None]
    return rows[:, i % many] * (1 - s)[None, :] + rows[:, (i + 1) % many] * s[None, :]


def even(values: np.ndarray) -> np.ndarray:
    """The same picture with every value as common as every other, 0 to 1."""
    order = np.argsort(values.ravel(), kind="stable")
    out = np.empty(values.size)
    out[order] = (np.arange(values.size) + 0.5) / values.size
    return out.reshape(values.shape)


def picture(seed: int = 4141) -> np.ndarray:
    """(512, 512, 3) bytes."""
    rng = np.random.default_rng(seed)
    red = lumps(rng, 8) + 0.5 * lumps(rng, 16) + 0.25 * lumps(rng, 32)
    return np.round(np.stack((even(red), even(lumps(rng, 8)), even(lumps(rng, 32))), -1) * 255).astype(np.uint8)


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    from PIL import Image

    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    Image.fromarray(picture(), "RGB").save(folder / "village_noise.png")
    print(f"wrote {folder / 'village_noise.png'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
