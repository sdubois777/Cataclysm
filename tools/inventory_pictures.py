"""The inventory's own pictures: the panel, the bag's grid, and a picture in its own shape for every piece that is not square.

    python tools/inventory_pictures.py screen                     the five of the screen, drawn from numbers alone
    python tools/inventory_pictures.py grid [folder with Up_*]    `T_Grid_<base>` for every base that takes more cells one way than the other
    python tools/inventory_pictures.py state

`screen` READS THE SCREEN'S OWN NUMBERS out of the C++ (`CataclysmInventoryScreen.h`, `CataclysmGearPanel.cpp`), so a slot that is moved there is
sunk in its new place here. `grid` takes a weapon, a chest piece and a belt from a folder of `Up_<base>.png`: `tools/models/grid_pictures.py`
photographs the finished weapons upright. A relic comes from its square picture (`item_pictures.py`), cut to its outline. The sides are powers of two, because the engine makes no
smaller copies of a picture otherwise; the screen draws it in the shape of its cells again.

`tools/import_inventory_pictures.py`, run in the editor, makes the assets and notes in each folder's `imported.json` what they were made from.
"""

from __future__ import annotations

import json
import pathlib
import re
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import item_pictures  # noqa: E402
from skill_pictures import digest  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[1]
INTERFACE = ROOT / "game" / "Source" / "Cataclysm" / "Interface"
#: Where a kind's pictures lie, and the content folder their assets go to.
FOLDERS = {ROOT / "game" / "SourceArt" / "Inventory": "/Game/Interface/Inventory",
           ROOT / "game" / "SourceArt" / "GridPictures": "/Game/Interface/GridPictures"}
SCREEN, GRID = FOLDERS
#: Dots for each shape in cells. 48 pixels is a cell at 1080 lines, 64 at 1440.
DOTS = {(1, 3): (64, 256), (1, 6): (64, 512), (2, 6): (128, 512), (2, 3): (128, 256), (2, 4): (128, 256), (2, 1): (128, 64), (1, 2): (64, 128)}


#: The slots whose square picture would leave half their cells empty: theirs is taken of the model again.
UPRIGHT = ("Weapon", "Chest", "Belt")


def name_for(base: str) -> str:
    return f"T_Grid_{base}"


def cells_of(row: dict) -> tuple[int, int]:
    return int(row["CellsWide"]), int(row["CellsHigh"])


def recorded(folder: pathlib.Path) -> dict[str, str]:
    record = folder / "imported.json"
    return json.loads(record.read_text(encoding="utf-8")) if record.exists() else {}


def to_import(folder: pathlib.Path) -> list[str]:
    """The pictures whose asset is missing, or was made from another picture than the one that lies there now."""
    record = recorded(folder)
    assets = ROOT / "game" / "Content" / FOLDERS[folder].removeprefix("/Game/")
    return [file.stem for file in sorted(folder.glob("*.png"))
            if record.get(file.stem) != digest(file) or not (assets / f"{file.stem}.uasset").exists()]


def size_of(file: pathlib.Path) -> tuple[int, int]:
    """A PNG's width and height, from its first bytes: the editor's Python has no picture library."""
    return struct.unpack(">II", file.read_bytes()[16:24])


def keep(image, file: pathlib.Path) -> bool:
    """Writes it, unless the same dots lie there already: then the file is left alone, to the byte."""
    from PIL import Image

    file.parent.mkdir(parents=True, exist_ok=True)
    if file.exists() and Image.open(file).convert("RGBA").tobytes() == image.convert("RGBA").tobytes():
        return False
    image.save(file, optimize=True)
    return True


# --------------------------------------------------------------------------------------------------------------------
# A piece in the shape of its cells
# --------------------------------------------------------------------------------------------------------------------

def shaped(picture, wide: int, high: int):
    """The piece, cut to its outline, as large as it goes into its cells, in the dots of its shape. The screen adds 2 of its pixels at each side."""
    from PIL import Image

    unit, free = 96, 6                      # 3 pixels of the screen at each side, whatever the piece's size
    room = Image.new("RGBA", (unit * wide, unit * high))
    box = picture.getchannel("A").point(lambda value: 255 * (value > 24)).getbbox()
    cut = picture.crop(box)
    factor = min((room.width - 2 * free) / cut.width, (room.height - 2 * free) / cut.height)
    cut = cut.resize((max(1, round(cut.width * factor)), max(1, round(cut.height * factor))), Image.LANCZOS)
    room.alpha_composite(cut, ((room.width - cut.width) // 2, (room.height - cut.height) // 2))
    return room.resize(DOTS[wide, high], Image.LANCZOS)


def grid(uprights: pathlib.Path | None) -> None:
    from PIL import Image

    made = changed = 0
    without = []
    for base, row in item_pictures.rows().items():
        wide, high = cells_of(row)
        square = item_pictures.SOURCE / f"{item_pictures.name_for(base)}.png"
        if wide == high or not square.exists():
            continue
        source = square
        if row["Slot"] in UPRIGHT:
            source = uprights / f"Up_{base}.png" if uprights else GRID / "none"
            if not source.exists():
                if not (GRID / f"{name_for(base)}.png").exists():
                    without.append(base)
                continue
        made += 1
        changed += keep(shaped(Image.open(source).convert("RGBA"), wide, high), GRID / f"{name_for(base)}.png")
    print(f"{made} pictures in {GRID}, {changed} new or changed")
    if without:
        raise SystemExit(f"no upright picture for {without}: run tools/models/grid_pictures.py and name its folder here")


# --------------------------------------------------------------------------------------------------------------------
# The screen
# --------------------------------------------------------------------------------------------------------------------

def screen_numbers() -> tuple[dict[str, float], list[tuple[float, float, int, int]], tuple[float, ...]]:
    """The screen's lengths, each slot's place and cells, and the figure's box, out of the C++."""
    header = (INTERFACE / "CataclysmInventoryScreen.h").read_text(encoding="utf-8")
    gear = (INTERFACE / "CataclysmGearPanel.cpp").read_text(encoding="utf-8")
    lengths = {name: float(value) for name, value in re.findall(r"constexpr float (\w+Px) = ([\d.]+)f;", header)}
    slots = [(float(x), float(y), int(wide), int(high)) for x, y, wide, high in
             re.findall(r"\{ECataclysmGearSlot::\w+, FVector2f\((\d+), (\d+)\), FIntPoint\((\d), (\d)\)", gear)]
    figure = re.search(r"FBox2f\(FVector2f\(([\d.]+)f, ([\d.]+)f\), FVector2f\(([\d.]+)f, ([\d.]+)f\)\)", gear)
    if len(slots) != 19 or not figure:
        raise SystemExit("CataclysmGearPanel.cpp no longer holds nineteen places and the figure's box in the form this reads")
    return lengths, slots, tuple(float(edge) for edge in figure.groups())


def noise(wide: int, high: int, scale: float, seed: int):
    """Clouds: smooth random numbers in coarse steps, and finer ones on top."""
    import numpy as np
    from PIL import Image

    random = np.random.default_rng(seed)
    out, strength, total = np.zeros((high, wide)), 1.0, 0.0
    while scale >= 1.5:
        points = random.random((int(high / scale) + 3, int(wide / scale) + 3)).astype("f4")
        size = int(points.shape[1] * scale), int(points.shape[0] * scale)
        out += np.asarray(Image.fromarray(points).resize(size, Image.BICUBIC))[:high, :wide] * strength
        total += strength
        strength *= 0.6
        scale /= 2.1
    return out / total


def stone(wide: int, high: int, colour, depth: float, seed: int, scale: float = 90.0):
    """Worn stone or iron, lit from the upper left, as (high, wide, 3) of 255."""
    import numpy as np

    clouds = noise(wide, high, scale, seed)
    down, across = np.gradient(clouds)
    light = (clouds - 0.5) * 1.1 - (across + down) * 7.0
    return np.clip(np.array(colour)[None, None] * (1 + light[..., None] * depth), 0, 255)


class Panel:
    """One picture that is built up in layers, in the panel's own coordinates."""

    def __init__(self, wide: int, high: int, over: int):
        import numpy as np

        self.over = over
        self.dots = np.zeros((high + 2 * over, wide + 2 * over, 4))

    def lay(self, colour, alpha, x: int, y: int) -> None:
        import numpy as np

        high, wide = colour.shape[:2]
        part = self.dots[y + self.over : y + self.over + high, x + self.over : x + self.over + wide]
        cover = (alpha if isinstance(alpha, np.ndarray) else np.full((high, wide), alpha))[..., None]
        part[..., :3] = colour * cover + part[..., :3] * (1 - cover)
        part[..., 3:] = np.maximum(part[..., 3:], cover * 255)

    def edge(self, x: int, y: int, wide: int, high: int, thick: int, colour, seed: int) -> None:
        """A rounded iron bar round a box, lit from the upper left."""
        import numpy as np

        down, across = np.mgrid[0:high, 0:wide]
        far = np.minimum.reduce([across, down, wide - 1 - across, high - 1 - down])
        curve = np.where(far < thick, np.sin((far + 0.5) / thick * np.pi), 0)
        upper = np.minimum(across, down) < np.minimum(wide - 1 - across, high - 1 - down)
        light = np.where(far < thick / 2, np.where(upper, 1.3, 0.5), np.where(upper, 0.5, 1.15))
        self.lay(np.clip(stone(wide, high, colour, 0.45, seed, 70) * ((curve * 0.6 + 0.35) * light)[..., None], 0, 255), (far < thick) * 1.0, x, y)

    def well(self, x: int, y: int, wide: int, high: int, seed: int) -> None:
        """A sunk place: darker stone in the shadow of its upper and left edge, and a thin light on the other two."""
        import numpy as np

        down, across = np.mgrid[0:high, 0:wide]
        shade = np.clip(0.35 + down / 26, 0, 1) * np.clip(0.6 + across / 18, 0, 1)
        ground = stone(wide, high, (15, 18, 20), 0.8, seed, 40) * shade[..., None]
        ground[0], ground[-1], ground[:, 0], ground[:, -1] = (3, 4, 5), (3, 4, 5), (3, 4, 5), (3, 4, 5)
        self.lay(ground, 1.0, x, y)
        self.lay(np.full((1, wide, 3), (46, 50, 54.0)), 1.0, x, y + high)
        self.lay(np.full((high, 1, 3), (38, 42, 46.0)), 1.0, x + wide, y)

    def image(self):
        from PIL import Image

        return Image.fromarray(self.dots.round().astype("u1"))


def corner():
    """A plate of old bronze for a corner of the panel, 60 dots each way."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter

    fine, wide = 4, 60
    mask = Image.new("L", (wide * fine, wide * fine))
    draw = ImageDraw.Draw(mask)
    outline = ((0, 0), (56, 0), (48, 7), (30, 8), (24, 14), (20, 20), (14, 24), (8, 30), (7, 48), (0, 56))
    draw.polygon([(x * fine, y * fine) for x, y in outline], fill=255)
    draw.ellipse((9 * fine, 9 * fine, 19 * fine, 19 * fine), fill=150)
    down, across = np.gradient(np.asarray(mask.filter(ImageFilter.GaussianBlur(5))).astype("f4") / 255)
    light = np.clip(0.58 + (across + down) * 11, 0.12, 1.45)
    colour = np.clip(stone(wide * fine, wide * fine, (92, 71, 43), 0.7, 8, 60) * light[..., None], 0, 255)
    dots = np.dstack([colour, np.asarray(mask.point(lambda value: 255 * (value > 0)))]).astype("u1")
    return np.asarray(Image.fromarray(dots).resize((wide, wide), Image.LANCZOS)).astype(float)


def screen() -> None:
    import numpy as np
    from PIL import Image

    lengths, slots, figure = screen_numbers()
    cell = round(lengths["CellPx"])
    wide, high, over = round(lengths["PanelWidthPx"]), round(lengths["PanelHeightPx"]), round(lengths["PanelPictureOverPx"])
    bag = round(lengths["BagLeftPx"]), round(lengths["BagTopPx"])
    columns, rows = (int(re.search(rf"constexpr int32 {name} = (\d+);", (INTERFACE.parent / "Items" / "CataclysmInventoryComponent.h").read_text(
        encoding="utf-8")).group(1)) for name in ("Columns", "Rows"))

    # THE PANEL: stone, an iron edge, the sunk places, and bronze at the corners.
    panel = Panel(wide, high, over)
    panel.lay(stone(wide, high, (20, 24, 27), 0.85, 2, 120), 1.0, 0, 0)
    panel.edge(0, 0, wide, high, 10, (52, 52, 51), 3)
    left, top, right, bottom = (round(edge) for edge in figure)
    around = min(slot[0] for slot in slots) - 10, min(slot[1] for slot in slots) - 10
    panel.well(round(around[0]), round(around[1]), round(max(x + w * cell for x, _, w, _ in slots) + 10 - around[0]),
               round(max(y + h * cell for _, y, _, h in slots) + 10 - around[1]), 9)
    for x, y, w, h in slots:
        panel.well(round(x), round(y), w * cell, h * cell, round(x * 7 + y))
    plate = corner()
    for k, (x, y) in enumerate(((-over, -over), (wide + over - 60, -over), (-over, high + over - 60), (wide + over - 60, high + over - 60))):
        turned = plate[:: -1 if k > 1 else 1, :: -1 if k % 2 else 1]
        panel.lay(turned[..., :3], turned[..., 3] / 255, x, y)

    # ROUND THE FIGURE: the panel's own dots, whole at the edge of its picture and gone 48 dots further in, so that no rectangle is seen.
    veil = panel.dots[top + over : bottom + over, left + over : right + over].copy()
    down, across = np.mgrid[0 : bottom - top, 0 : right - left]
    inward = np.minimum.reduce([across, down, right - left - 1 - across, bottom - top - 1 - down]) / 48
    veil[..., 3] = 255 * (1 - np.clip(inward, 0, 1) ** 0.8)

    # THE BAG: one sunk place with a thin line between two cells.
    ground = Panel(columns * cell, rows * cell, 0)
    ground.well(0, 0, columns * cell - 1, rows * cell - 1, 21)
    for k in range(1, columns):
        ground.lay(np.zeros((rows * cell, 1, 3)), 0.6, k * cell, 0)
        ground.lay(np.full((rows * cell - 2, 1, 3), (120, 128, 134.0)), 0.13, k * cell + 1, 1)
    for k in range(1, rows):
        ground.lay(np.zeros((1, columns * cell, 3)), 0.6, 0, k * cell)
        ground.lay(np.full((1, columns * cell - 2, 3), (120, 128, 134.0)), 0.13, 1, k * cell + 1)

    # A PIECE'S GROUND: white, and the screen gives it the rarity's colour. At full strength at the lower edge, a fifth of it at the upper.
    down, across = np.mgrid[0:64, 0:64] / 63.0
    strength = (0.2 + 0.8 * down ** 1.6) * (1 - 0.3 * (2 * across - 1) ** 2)
    tint = np.dstack([np.full((64, 64, 3), 255.0), strength / strength.max() * 255])

    button = Panel(120, 40, 0)
    button.lay(stone(120, 40, (32, 36, 39), 0.9, 5), 1.0, 0, 0)
    button.edge(0, 0, 120, 40, 4, (84, 79, 70), 6)

    changed = sum(keep(image, SCREEN / f"T_Inventory_{name}.png") for name, image in (
        ("Panel", panel.image()), ("Veil", Image.fromarray(veil.round().astype("u1"))), ("Grid", ground.image()), ("Ground", Image.fromarray(tint.round().astype("u1"))), ("Button", button.image())))
    print(f"5 pictures in {SCREEN}, {changed} new or changed; the figure stands from {left}, {top} to {right}, {bottom}; bag at {bag}")


def state() -> None:
    for folder in FOLDERS:
        print(f"{folder.name}: {len(list(folder.glob('*.png')))} pictures, {len(to_import(folder))} to import: {to_import(folder)}")


if __name__ == "__main__":
    if sys.argv[1:] == ["screen"]:
        screen()
    elif sys.argv[1:2] == ["grid"] and len(sys.argv) < 4:
        grid(pathlib.Path(sys.argv[2]) if len(sys.argv) == 3 else None)
    elif sys.argv[1:] == ["state"]:
        state()
    else:
        raise SystemExit(__doc__)
