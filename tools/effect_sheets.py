"""Lay the simulated effect pictures out as sheets, write the record a test holds them to, and show them at the game's size.

    python tools/effect_sheets.py pack Puff [Burst ...]     # frames -> game/SourceArt/Effects/T_FX_Seq_<name>_{Sides,Body}.png and .json
    python tools/effect_sheets.py liquid <folder> blunt_1 blunt_2   # a liquid simulation's pictures, torn into strings and drops -> the frames of Blood
    python tools/effect_sheets.py swing <folder> war_1 war_2        # two runs of `tools/models/swing_drag.py` -> the frames of Drag, a sweep of 150 degrees
    python tools/effect_sheets.py show <picture.jpg>        # every packed sheet at five moments, turned by 0, 90 and 180 degrees
    python tools/effect_sheets.py measure                   # how light and how dark dust is seen with the material's numbers

The frames come from `tools/models/effect_sequences.py`, one file a variant, in `ROOT/frames` outside the repository (the
blood's from `tools/models/blood_liquid.py`, through `liquid`). The
numbers of a sheet are in `tools/effect_sheet_table.py`, and that file says what the two pictures of a sheet hold.

`A` OF THE FIRST PICTURE IS NEVER 0. Unreal's importer gives every point whose alpha is 0 the colour of its neighbours, so
that a cut-out has no dark rim; here the alpha is a light like the other three and its nought is no hole.

THE RECORD (`T_FX_Seq_<name>.json`) holds the sheet's row of the table as it was when the sheet was made and the mean of
every channel in every cell. The frames cannot be made again without Blender, so this is how a test knows that the two
pictures in the repository are the ones this script wrote from that row.
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import effect_sheet_table as table  # noqa: E402

ROOT = pathlib.Path("C:/fx1_shots/kit")
FOLDER = pathlib.Path(__file__).resolve().parents[1] / "game" / "SourceArt" / "Effects"
#: A person 180 cm high is 200 points high in the game's picture.
POINTS_PER_CM = 200.0 / 180.0


sun_in_the_picture, side_weights, turned = table.sun_in_the_picture, table.side_weights, table.turned


def inside(cell: int) -> np.ndarray:
    """1 inside a cell, 0 on its empty border, and a soft step between them as wide as the border."""
    edge = table.BORDER * cell // 256
    near = np.minimum(np.arange(cell), cell - 1 - np.arange(cell))
    ramp = np.clip((near - edge + 1) / edge, 0.0, 1.0)
    ramp = ramp * ramp * (3 - 2 * ramp)
    return np.minimum.outer(ramp, ramp)


def frames_of(name: str, root: pathlib.Path = ROOT) -> tuple[np.ndarray, np.ndarray]:
    """Every picture of a sheet in its order: (sides, body), each cells x height x width x 4."""
    sheet = table.SHEETS[name]
    runs = sheet["variants"] if sheet["frames"] > 1 else 1
    files = [np.load(root / "frames" / f"{name}_{run}.npz") for run in range(runs)]
    sides, body = (np.concatenate([f[which].astype(np.float32) for f in files]) for which in ("sides", "body"))
    if len(sides) != sheet["variants"] * sheet["frames"]:
        raise SystemExit(f"{name}: {len(sides)} pictures, the table says {sheet['variants']} x {sheet['frames']}")
    if sheet.get("flies_up"):
        # RENDERED FLYING TO THE RIGHT, KEPT FLYING UP: a sprite that follows its speed has its picture's top ahead. A quarter
        # turn against the clock, and each light with it: what came from the right now comes from above.
        sides, body = (np.rot90(one, 1, axes=(1, 2)) for one in (sides, body))
        sides = np.roll(sides, 1, axis=-1)
    return sides, body


def lay_out(frames: np.ndarray, across: int) -> np.ndarray:
    count, high, wide, deep = frames.shape
    sheet = np.zeros((across * high, across * wide, deep), frames.dtype)
    for i, frame in enumerate(frames):
        y, x = divmod(i, across)
        sheet[y * high:(y + 1) * high, x * wide:(x + 1) * wide] = frame
    return sheet


def cells_of(sheet: np.ndarray, across: int) -> np.ndarray:
    high, wide = sheet.shape[0] // across, sheet.shape[1] // across
    return np.stack([sheet[y * high:(y + 1) * high, x * wide:(x + 1) * wide] for y in range(across) for x in range(across)])


def as_bytes(name: str, sides: np.ndarray, body: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """The two pictures as they are written: 8 bits a channel, the lights raised by the sheet's own gain."""
    sheet = table.SHEETS[name]
    keep = inside(sides.shape[1])[None, :, :, None]
    lights = np.clip(sides * sheet["gain"] * keep, 0.0, 1.0)
    # THE THIRD NUMBER of a liquid is how thick it is, which its frames hold fourth; of everything else it is heat.
    third = body[..., 3] if sheet.get("thick") else body[..., 2]
    rest = np.stack([np.clip(body[..., 0] * sheet["sky_gain"], 0, 1), np.clip(body[..., 1], 0, 1), np.clip(third, 0, 1)], -1) * keep
    first = np.rint(lay_out(lights, sheet["across"]) * 255).astype(np.uint8)
    first[..., 3] = np.maximum(first[..., 3], 1)
    return first, np.rint(lay_out(rest, sheet["across"]) * 255).astype(np.uint8)


def means(first: np.ndarray, second: np.ndarray, across: int) -> list[list[float]]:
    """The mean of each of the seven channels in each cell, of 255."""
    both = np.concatenate([cells_of(first, across), cells_of(second, across)], -1).astype(np.float64)
    return [[round(float(v), 2) for v in cell.mean((0, 1))] for cell in both]


def paths(name: str, folder: pathlib.Path = FOLDER) -> tuple[pathlib.Path, pathlib.Path, pathlib.Path]:
    return folder / f"T_FX_Seq_{name}_Sides.png", folder / f"T_FX_Seq_{name}_Body.png", folder / f"T_FX_Seq_{name}.json"


def pack(name: str, root: pathlib.Path = ROOT, folder: pathlib.Path = FOLDER) -> None:
    first, second = as_bytes(name, *frames_of(name, root))
    one, two, record = paths(name, folder)
    Image.fromarray(first, "RGBA").save(one, optimize=True)
    Image.fromarray(second, "RGB").save(two, optimize=True)
    record.write_text(json.dumps({"table": table.SHEETS[name], "border": table.BORDER, "means": means(first, second, table.SHEETS[name]["across"])},
                                 indent=1) + "\n", encoding="utf-8", newline="\n")
    covered = second[..., 1] > 128
    print(f"{name}: {first.shape[1]} x {first.shape[0]}; where it covers, the brightest side has a mean of {first[..., :4].max(-1)[covered].mean():.0f} "
          f"and the sky {second[..., 0][covered].mean():.0f} of 255; clipped at 255: {(first == 255).mean() * 100:.2f}% of the lights")


#: A LIQUID'S STRINGS TEAR INTO DROPS in its second half: from `from_s` on, what is thinner than a rising limit goes, thin strings first, and the thick
#: places between them are left as drops. `most` is the limit at the last picture, as coded thickness (0.5 is 2.8 cm of liquid).
TEARS = {"from_s": 0.2, "most": 0.5, "soft": 0.08}


def liquid(folder: pathlib.Path, runs: list[str], root: pathlib.Path = ROOT, name: str = "Blood") -> None:
    """The pictures of `tools/models/blood_liquid.py` (`<folder>/<run>.npz`) as the frames of a sheet: torn, and made as small as its cells.

    Every light, the coverage and the thickness lose the same share where it tears, so the lights stay multiplied by the coverage."""
    sheet = table.SHEETS[name]
    for variant, run in enumerate(runs):
        data = np.load(folder / f"{run}.npz")
        sides, body, seconds = data["sides"].astype(np.float32), data["body"].astype(np.float32), data["seconds"]
        said = (round(float(data["width_m"]), 4), round(float(seconds[0]), 4), round(1 / float(seconds[1] - seconds[0]), 2))
        if said != (sheet["width_m"], sheet["first_s"], sheet["fps"]):
            raise SystemExit(f"{run}: {said[0]} m wide, the first picture at {said[1]} s, {said[2]} a second; the table says otherwise")
        late = np.clip((seconds - TEARS["from_s"]) / (seconds[-1] - TEARS["from_s"]), 0, 1) ** 1.5 * TEARS["most"]
        thick = np.clip(body[..., 3] / np.maximum(body[..., 1], 1e-3), 0, 1)
        kept = np.clip((thick - late[:, None, None]) / TEARS["soft"] + 0.5, 0, 1)
        kept = np.where(late[:, None, None] > 0, kept * kept * (3 - 2 * kept), 1.0)[..., None]
        by = sides.shape[1] // sheet["cell"]
        sides, body = ((a * kept).reshape(len(a), sheet["cell"], by, sheet["cell"], by, 4).mean((2, 4)).astype(np.float16) for a in (sides, body))
        np.savez_compressed(root / "frames" / f"{name}_{variant}.npz", sides=sides, body=body)
        print(f"{root / 'frames' / name}_{variant}.npz from {run}: {sides.shape}")


#: WHAT A BLADE DRAGS, made of two runs of `tools/models/swing_drag.py`. Each run is a sweep of 100 degrees about a pivot (`from`: where the pivot is in
#: its picture and how many points the blade's tip is from it). The sheet's sweep is 150 degrees: the first run turned 25 degrees toward where the
#: blade comes from, at `thin` of its coverage, and the second turned 25 degrees the other way and `late` pictures later, so that the matter is thin
#: where the sweep began and thicker where it ends. The sheet shows the first `shown_s` seconds of that, after which nothing is left. `to`: the pivot and the tip's distance in the sheet's picture, as shares of its width.
DRAGGED = {"from": (273.0, 435.0, 256.0), "of": 512, "turn": 25.0, "thin": 0.6, "late": 3, "to": (0.5, 0.775, 0.4395), "run_s": 0.01, "shown_s": 0.24}


def dragged(folder: pathlib.Path, runs: list[str], root: pathlib.Path = ROOT, name: str = "Drag") -> None:
    """Two runs of the swing (`<folder>/<run>.npz`) as the frames of the sheet `name`: each variant begins with one of them and ends with the other."""
    sheet = table.SHEETS[name]
    cell, fine = sheet["cell"], sheet["cell"] * 2
    loaded = [np.load(folder / f"{run}.npz") for run in runs]
    x_from, y_from, far_from = DRAGGED["from"]
    scale = DRAGGED["to"][2] * fine / (far_from * fine / DRAGGED["of"])

    def placed(pictures: np.ndarray, degrees: float) -> np.ndarray:
        """Every channel of every picture turned clockwise by `degrees` about the pivot, the pivot moved to its place in the sheet's picture."""
        pictures = pictures.astype(np.float32)
        if pictures.shape[1] != DRAGGED["of"]:
            raise SystemExit(f"{name}: a run's pictures are {pictures.shape[1]} points, not {DRAGGED['of']}")
        a = math.radians(degrees)
        cos, sin = math.cos(a) / scale, math.sin(a) / scale
        x_to, y_to = DRAGGED["to"][0] * fine, DRAGGED["to"][1] * fine
        # FOR EACH POINT OF THE NEW PICTURE, where it is taken from in the old one.
        matrix = (cos, sin, x_from - cos * x_to - sin * y_to, -sin, cos, y_from + sin * x_to - cos * y_to)
        out = np.zeros((len(pictures), cell, cell, pictures.shape[-1]), np.float32)
        for number, picture in enumerate(pictures):
            for channel in range(pictures.shape[-1]):
                turned_ = np.asarray(Image.fromarray(picture[..., channel]).transform((fine, fine), Image.Transform.AFFINE, matrix, Image.Resampling.BILINEAR))
                out[number, ..., channel] = turned_.reshape(cell, 2, cell, 2).mean((1, 3))
        return out

    (root / "frames").mkdir(parents=True, exist_ok=True)
    for variant in range(sheet["variants"]):
        begins, ends = loaded[variant % len(loaded)], loaded[(variant + 1) % len(loaded)]
        early = [placed(begins[which][:sheet["frames"]], DRAGGED["turn"]) * DRAGGED["thin"] for which in ("sides", "body")]
        after = [np.concatenate([np.zeros_like(one[:DRAGGED["late"]]), one[:sheet["frames"] - DRAGGED["late"]]])
                 for one in (placed(ends[which][:sheet["frames"]], -DRAGGED["turn"]) for which in ("sides", "body"))]
        # THE LATER ONE LIES OVER THE EARLIER: every light is already multiplied by its coverage.
        shows = 1.0 - np.clip(after[1][..., 1:2], 0.0, 1.0)
        sides, body = after[0] + early[0] * shows, after[1] + early[1] * shows
        # ONLY AS LONG AS SOMETHING IS SEEN: the runs' first `shown_s` seconds, spread over the sheet's pictures (a run has one every `run_s`).
        spots = np.linspace(0.0, DRAGGED["shown_s"] / DRAGGED["run_s"] - 1.0, sheet["frames"])
        low, share = np.floor(spots).astype(int), (spots - np.floor(spots))[:, None, None, None]
        sides, body = (one[low] * (1 - share) + one[np.minimum(low + 1, len(one) - 1)] * share for one in (sides, body))
        body[..., 2] = 0.0          # no heat: the run's third number was a bright edge, and ash has none
        body[..., 3] = 1.0
        np.savez_compressed(root / "frames" / f"{name}_{variant}.npz", sides=sides.astype(np.float16), body=body.astype(np.float16))
        print(f"{root / 'frames' / name}_{variant}.npz from {runs[variant % len(runs)]} then {runs[(variant + 1) % len(runs)]}: {sides.shape}; "
              f"coverage at most {body[..., 1].max():.2f}")


def read(name: str, folder: pathlib.Path = FOLDER) -> tuple[np.ndarray, np.ndarray]:
    one, two, _ = paths(name, folder)
    return np.asarray(Image.open(one).convert("RGBA")), np.asarray(Image.open(two).convert("RGB"))


# HOW THE GAME DRAWS IT, for pictures to judge by -------------------------------------------------------------------------


def to_screen(linear):
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * np.clip(linear, 0.0031308, None) ** (1 / 2.4) - 0.055)


def to_linear(screen):
    return np.where(screen <= 0.04045, screen / 12.92, ((screen + 0.055) / 1.055) ** 2.4)


#: The dark floor as the game shows it, and dust in the floor's own hue: its lit side and what the sky alone gives it.
FLOOR = np.array([72, 70, 66]) / 255.0
#: What each sheet is drawn with here: the colour its effect gives it, the numbers of its material (`tools/generate_lit_effect_materials.py`), and its size.
LOOKS = {
    "Puff": {"colour": (0.175, 0.16, 0.14), "sun": 0.96, "sky": 0.4, "steep": 1.0, "cm": 130},
    "Burst": {"colour": (0.175, 0.16, 0.14), "sun": 0.95, "sky": 0.3, "steep": 3.0, "cm": 430},
    "Wave": {"colour": (0.175, 0.16, 0.14), "sun": 0.95, "sky": 0.3, "steep": 3.0, "cm": 700},
    "Drag": {"colour": (0.16, 0.156, 0.15), "sun": 0.95, "sky": 0.3, "steep": 1.0, "cm": 341},
    "Stones": {"colour": (0.085, 0.075, 0.064), "sun": 0.85, "sky": 0.33, "steep": 1.0, "cm": 26},
    "Blood": {"colour": (0.063, 0.00175, 0.00125), "sun": 1.1, "sky": 0.85, "steep": 1.0, "cm": 320, "thin_bright": 0.9, "opaque_at": 0.3, "thin_clear": 0.35},
}


def lit_as_the_material_does(lit, sky, cover, sun: float, sky_much: float, steep: float):
    """The light of `M_FX_Lit` for a white particle, for each of red, green and blue, before the coverage: the sun's, made steeper, and the sky's."""
    there = np.maximum(cover, 1e-4)
    sunlit = np.minimum(lit / there, 1.5) ** steep
    return sunlit[..., None] * (sun * np.array(table.SUN_HUE)) + (sky / there)[..., None] * (sky_much * np.array(table.SKY_HUE))


def thin_as_the_material_does(thick, cover, thin_bright: float, opaque_at: float, thin_clear: float):
    """What `M_FX_Lit` does with a liquid's thickness (`Thick`): by how much a place is brighter, and how much of what it covers is kept.

    A place as thick as `opaque_at` or thicker is as it was. A place of no thickness is `1 + thin_bright` times as bright and only `thin_clear` of it is
    seen: light comes through a thin skin of blood, and so does the floor."""
    full = np.clip(np.clip(thick / np.maximum(cover, 1e-4), 0, 1) / opaque_at, 0, 1)
    full = full * full * (3 - 2 * full)
    return 1 + thin_bright * (1 - full), thin_clear + (1 - thin_clear) * full


def seen(name: str, sun: float, sky: float, steep: float, colour: float = table.DUST, folder: pathlib.Path = FOLDER) -> tuple[float, float, float]:
    """How dark the darkest twentieth and how light the lightest is seen, of 255, at each variant's strongest moment where more than 60% is covered; and
    its GRAIN there: by how many of 255 a point differs from the one beside it, in the middle of all such pairs. Noise of the renders is seen as grain
    that crawls, and a steep curve on the light multiplies it."""
    first, second = read(name, folder)
    sheet = table.SHEETS[name]
    weights = side_weights(*(table.sun_on_the_floor() if sheet.get("lies") else sun_in_the_picture()[:2]))
    found, beside = [], []
    for variant in range(sheet["variants"]):
        # ONE PICTURE of the sheet and no blend of two: blending two halves the noise, and the game shows each picture unblended at some moment.
        cells = [moment(name, first, second, variant, number / max(sheet["frames"] - 1, 1)) for number in range(sheet["frames"])]
        sides, body = max(cells, key=lambda both: both[1][..., 1].sum())
        cover = body[..., 1]
        lit = sum(w * sides[..., k] for k, w in enumerate(weights))
        light = to_screen(lit_as_the_material_does(lit, body[..., 0], cover, sun, sky, steep).mean(-1) * colour * table.SEEN) * 255
        found.append(light[cover > 0.6])
        both = (cover[:, 1:] > 0.6) & (cover[:, :-1] > 0.6)
        beside.append(np.abs(light[:, 1:] - light[:, :-1])[both])
    dark, light = np.percentile(np.concatenate(found), (5, 95))
    return float(dark), float(light), float(np.median(np.concatenate(beside)))


def stones_seen(colour: tuple, sun: float, sky: float, folder: pathlib.Path = FOLDER) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """How a stone told this colour is seen, of 255, in red, green and blue, over all sixteen where they are solid: its shaded side (the darkest
    twentieth), its middle, and its lit side (the lightest twentieth)."""
    first, second = read("Stones", folder)
    across = table.SHEETS["Stones"]["across"]
    sides, body = cells_of(first, across).astype(np.float32) / 255, cells_of(second, across).astype(np.float32) / 255
    cover = body[..., 1]
    lit = sum(w * sides[..., k] for k, w in enumerate(side_weights(*sun_in_the_picture()[:2])))
    light = to_screen(lit_as_the_material_does(lit, body[..., 0], cover, sun, sky, 1.0) * np.array(colour) * table.SEEN)[cover > 0.9] * 255
    return tuple(np.percentile(light, share, 0) for share in (5, 50, 95))


def thrown(name: str, variant: int, seconds: float, folder: pathlib.Path = FOLDER) -> dict:
    """What a thrown sheet of liquid is `seconds` after the blow, played at the speed it was made at: how long and how wide in metres (the span that
    holds 98% of what is covered more than half, so that one drop far ahead does not count), how much of that is opaque, and the colours seen of 255 in
    its opaque part: the darkest twentieth, the lightest twentieth, and the lightest five hundredth, which is the wet light."""
    sheet = table.SHEETS[name]
    first, second = read(name, folder)
    light, cover = drawn(name, *moment(name, first, second, variant, min((seconds - sheet["first_s"]) * sheet["fps"] / (sheet["frames"] - 1), 1.0)), 0, sheet["cell"])
    there = cover > 0.5
    rows, columns = np.where(there)
    metre = sheet["width_m"] / sheet["cell"]
    solid = cover > 0.9
    colours = to_screen(light[solid] / cover[solid][:, None]) * 255
    return {"long": float(np.subtract(*np.percentile(rows, (99, 1))) * metre), "wide": float(np.subtract(*np.percentile(columns, (99, 1))) * metre),
            "opaque": float(solid.sum() / max(there.sum(), 1)), "dark": np.percentile(colours, 5, 0), "light": np.percentile(colours, 95, 0),
            "wet": np.percentile(colours, 99.8, 0)}


def moment(name: str, first: np.ndarray, second: np.ndarray, variant: int, age: float) -> tuple[np.ndarray, np.ndarray]:
    """Two neighbouring pictures of a variant blended as the material blends them, as floats: (sides, body)."""
    sheet = table.SHEETS[name]
    a, b = cells_of(first, sheet["across"]).astype(np.float32) / 255, cells_of(second, sheet["across"]).astype(np.float32) / 255
    at = min(max(age, 0.0), 1.0) * (sheet["frames"] - 1)
    low = int(math.floor(at))
    high, share = min(low + 1, sheet["frames"] - 1), at - math.floor(at)
    base = variant * sheet["frames"]
    return a[base + low] * (1 - share) + a[base + high] * share, b[base + low] * (1 - share) + b[base + high] * share


def drawn(name: str, sides: np.ndarray, body: np.ndarray, clockwise: int, points: int, left: float = 1.0) -> tuple[np.ndarray, np.ndarray]:
    """A sprite as the material draws it, turned by a multiple of 90 degrees: (light, coverage) at `points` across.

    `left` is the particle's alpha: how much of it is left (see `thinned`)."""
    look = LOOKS[name]
    right, up = table.sun_on_the_floor() if table.SHEETS[name].get("lies") else sun_in_the_picture()[:2]
    weights = side_weights(*turned(right, up, clockwise))
    lit = sum(w * sides[..., k] for k, w in enumerate(weights))
    light = lit_as_the_material_does(lit, body[..., 0], body[..., 1], look["sun"], look["sky"], look["steep"]) * np.array(look["colour"]) * table.SEEN
    _, _, cover = thinned(lit, body[..., 0], body[..., 1], left)
    if table.SHEETS[name].get("thick"):
        brighter, kept = thin_as_the_material_does(body[..., 2], body[..., 1], look["thin_bright"], look["opaque_at"], look["thin_clear"])
        light, cover = light * brighter[..., None], cover * kept
    light = light * cover[..., None]
    both = np.concatenate([light, cover[..., None]], -1)
    both = np.rot90(both, -(clockwise // 90) % 4)
    small = np.stack([np.asarray(Image.fromarray(both[..., k]).resize((points, points), Image.Resampling.BOX if points < both.shape[0] else Image.Resampling.BILINEAR))
                      for k in range(4)], -1)
    return small[..., :3], small[..., 3]


#: How far the holes open as a particle's alpha falls, and from which alpha on the whole thins.
OPENS = 0.35


def thinned(lit, sky, cover, left: float, opens: float = OPENS):
    """What a particle's alpha does: it thins the cloud evenly and opens its holes a little further, and never eats it from outside at once."""
    hole = (1.0 - left) * opens
    kept = np.clip((cover - hole) / (1.0 - hole), 0.0, 1.0) * left
    share = np.where(cover > 1e-4, kept / np.maximum(cover, 1e-4), 0.0)
    return lit * share, sky * share, kept


def over(ground: np.ndarray, light: np.ndarray, cover: np.ndarray, x: int, y: int) -> None:
    high, wide = cover.shape
    part = ground[y:y + high, x:x + wide]
    part[:] = part * (1 - cover[..., None]) + light


def show(out: pathlib.Path, names: list[str], folder: pathlib.Path = FOLDER) -> None:
    """Every sheet at five moments at the game's size on the dark floor, turned by 0, 90 and 180 degrees."""
    ages, turns, gap = (0.04, 0.2, 0.42, 0.65, 0.88), (0, 90, 180), 16
    sizes = {name: int(LOOKS[name]["cm"] * POINTS_PER_CM) for name in names}
    wide = max(240 + 5 * (sizes[name] + gap) for name in names)
    high = sum(len(turns) * (sizes[name] + gap) + 2 * gap for name in names)
    ground = np.zeros((high, wide, 3)) + to_linear(FLOOR)
    y = gap
    for name in names:
        first, second = read(name, folder)
        size, sheet = sizes[name], table.SHEETS[name]
        for turn in turns:
            # A person 200 points high beside each row, for the size.
            ground[y + max(size - 200, 0) // 2:y + max(size - 200, 0) // 2 + min(200, size), 8:12] = 0.5
            for column, age in enumerate(ages):
                x = 30 + column * (size + gap)
                if sheet["frames"] > 1:
                    over(ground, *drawn(name, *moment(name, first, second, column % sheet["variants"], age), turn, size), x, y)
                else:
                    # STONES: a clump of them at their own sizes, each its own cell, and one four times as large beside it.
                    dice = np.random.default_rng(column + 7)
                    for _ in range(9):
                        cell, at = int(dice.integers(sheet["variants"])), dice.integers(0, size * 3, 2)
                        small = int(size * dice.uniform(0.3, 1.0))
                        over(ground, *drawn(name, *moment(name, first, second, cell, 0.0), turn, small), x + int(at[0]) // 2, y + int(at[1]) // 6)
            if sheet["frames"] == 1:
                for cell in range(sheet["variants"]):
                    over(ground, *drawn(name, *moment(name, first, second, cell, 0.0), turn, size * 2), 30 + 5 * (size + gap) * 2 // 2 + 60 + cell * (size * 2 + 4), y)
            y += size + gap
        y += 2 * gap
    Image.fromarray(np.rint(np.clip(to_screen(ground), 0, 1) * 255).astype(np.uint8), "RGB").save(out, quality=92)
    print(f"{out}: {wide} x {high}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    one = what.add_parser("pack")
    one.add_argument("names", nargs="+", choices=list(table.SHEETS))
    two = what.add_parser("show")
    two.add_argument("out", type=pathlib.Path)
    two.add_argument("names", nargs="*", default=list(table.SHEETS))
    what.add_parser("measure")
    swing = what.add_parser("swing")
    swing.add_argument("folder", type=pathlib.Path)
    swing.add_argument("runs", nargs=2)
    three = what.add_parser("liquid")
    three.add_argument("folder", type=pathlib.Path)
    three.add_argument("runs", nargs="+")
    asked = parser.parse_args(argv)
    if asked.what == "pack":
        for name in asked.names:
            pack(name)
    elif asked.what == "swing":
        dragged(asked.folder, asked.runs)
    elif asked.what == "liquid":
        liquid(asked.folder, asked.runs)
    elif asked.what == "measure":
        for name in ("Puff", "Burst"):
            look = LOOKS[name]
            dark, light, grain = seen(name, look["sun"], look["sky"], look["steep"])
            print(f"{name}: Sun {look['sun']}, Sky {look['sky']}, Steep {look['steep']}: its darkest twentieth is seen at {dark:.0f} of 255 and its lightest at {light:.0f}; "
                  f"a point differs from the one beside it by {grain:.2f} of 255")
        for variant in range(table.SHEETS["Blood"]["variants"]):
            for seconds in (0.03, 0.08, 0.15, 0.25, 0.4, 0.55):
                is_now = thrown("Blood", variant, seconds)
                print(f"Blood {variant} at {seconds:.2f} s: {is_now['long']:.2f} m long, {is_now['wide']:.2f} m wide, {is_now['opaque'] * 100:.0f}% of it opaque; seen from "
                      f"{tuple(int(v) for v in is_now['dark'].round())} to {tuple(int(v) for v in is_now['light'].round())}, its wet light {tuple(int(v) for v in is_now['wet'].round())}")
    else:
        show(asked.out, asked.names)
    return 0


if __name__ == "__main__":
    sys.exit(main())
