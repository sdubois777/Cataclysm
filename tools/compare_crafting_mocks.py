"""Put each crafting screen capture beside its approved mock, and measure where they differ.

    python tools/compare_crafting_mocks.py --captures <dir of tab_1.png..tab_5.png> --mocks <dir of the mocks> --out <dir>
    python tools/compare_crafting_mocks.py --screen merchant --captures <dir of tab_1.png..tab_3.png> --mocks ... --out ...

WHY THIS EXISTS. The owner asked on 2026-12-17 for the crafting screen to look like the five mocks they approved, and
the coordinating session ruled that every crafting screen slice ends with its captures set beside the mocks and every
difference listed. Looking at two images is how differences of look are found; this makes the looking easier and
measures what can be measured, so "it looks about right" is not the only evidence.

WHAT IT WRITES, for each tab:
- `<n>_<tab>_side_by_side.png`: the mock on the left, the capture on the right, at full size.
- `<n>_<tab>_overlay.png`: the two drawn over each other at half strength each. A line in one place in both reads as
  one sharp line; a line that moved reads as two faint ones.
And it prints, and writes to `differences.md`, a table per tab: each measured point, where it is in the mock, where it
is in the capture, and the difference.

WHAT IT MEASURES. Points the mocks fix exactly: the panel's four frame lines, the columns' top rules, the left edges
of the second and third columns, the rule over the preview, the confirm button's right edge, and the colour at a few
places. Each edge is found the same way in both images -- the first pixel, along a named line, within `TOLERANCE` of
the colour it should be -- so the mock is measured, not assumed. "not found" means no such pixel is on that line.

WHAT IT DOES NOT. Text. A browser and Slate draw letters differently, so text is compared by eye from the
side-by-side images. A tolerance or a verdict: the table says how far apart each point is, and the slice's
difference table says what is fixed and what is ruled kept.

Needs Pillow (`tools/requirements.txt`). Not used by the simulation.
"""
from __future__ import annotations

import argparse
import pathlib
import sys

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import crafting_screen_spec as spec  # noqa: E402

# THE CAPTURE COMMAND'S FILE NAMES, `Cataclysm.ForgeShots`, and the mock images', in tab order.
TABS = ("Forge", "Enchanter", "Jeweler", "Dismantle", "Learned")
MOCKS = ("1_forge.png", "2_enchanter.png", "3_jeweler.png", "4_dismantle.png", "5_learned.png")
CAPTURE = "tab_{}.png"

# THE MERCHANT'S SCREEN, crafting slice 5: `Cataclysm.MerchantShots` captures its three tabs in this order, and the
# window names them `tab_1.png` to `tab_3.png` as it names the forge's. The same panel, columns and buttons, so the
# same probes measure it.
MERCHANT_TABS = ("Sell", "Buy", "Buy back")
MERCHANT_MOCKS = ("6_merchant.png", "6_merchant_buy.png", "6_merchant_buyback.png")
SCREENS = {"forge": (TABS, MOCKS), "merchant": (MERCHANT_TABS, MERCHANT_MOCKS)}

# HOW FAR A PIXEL MAY BE FROM A COLOUR, in any one 0-255 channel, and still be that colour. Anti-aliasing and the
# browser's colour handling move a line's pixels a few steps; ten keeps the panel's near-black from matching a rule.
TOLERANCE = 10


def rgb(hex_colour: str) -> tuple[int, int, int]:
    return tuple(int(hex_colour[i:i + 2], 16) for i in (0, 2, 4))


def near(pixel, colour, tolerance=TOLERANCE) -> bool:
    return all(abs(int(a) - int(b)) <= tolerance for a, b in zip(pixel[:3], colour, strict=True))


# AN EDGE IS A STRAIGHT LINE: a probe accepts a pixel only when EDGE_RUN pixels in a line across the search, centred on
# it, are all the edge colour. Before crafting screen slice 2b a single pixel was enough, and grey text of nearly the
# edge colour read as the card's frame: "+37 px" and "+67 px" on the slice 2a windows, where the frame had not moved.
EDGE_RUN = 15


def first_along(image: Image.Image, colour, *, row=None, column=None, start: int, stop: int):
    """The first coordinate from `start` towards `stop` (either direction) on that row or column where a straight run
    of EDGE_RUN pixels across the search, centred there, is all `colour`: an edge, not a mark. None when there is
    none."""
    step = 1 if stop >= start else -1
    pixels = image.load()
    width, height = image.size
    half = EDGE_RUN // 2
    for position in range(start, stop + step, step):
        if row is not None:
            run = [(position, y) for y in range(row - half, row + half + 1)]
        else:
            run = [(x, position) for x in range(column - half, column + half + 1)]
        if all(0 <= x < width and 0 <= y < height and near(pixels[x, y], colour) for x, y in run):
            return position
    return None


EDGE = rgb(spec.COLOURS["edge"])
CONFIRM_EDGE = rgb(spec.COLOURS["confirm_edge"])

# (what, colour, along a row (y) or a column (x), at, from, to). Positions are the mocks' pixels at 1920 by 1080.
EDGE_PROBES = (
    ("panel frame, left (x)", EDGE, "row", 540, 0, 400),
    ("panel frame, right (x)", EDGE, "row", 540, 1919, 1500),
    ("panel frame, top (y)", EDGE, "column", 1000, 0, 200),
    ("panel frame, bottom (y)", EDGE, "column", 1000, 1079, 900),
    ("pieces column rule (y)", EDGE, "column", 300, 100, 320),
    ("card column rule (y)", EDGE, "column", 800, 100, 320),
    ("actions column rule (y)", EDGE, "column", 1500, 100, 320),
    ("card frame, left (x)", EDGE, "row", 400, 400, 700),
    ("rule over the preview (y)", EDGE, "column", 1500, 1000, 650),
    ("confirm button, right (x)", CONFIRM_EDGE, "row", 967, 1919, 1600),
)

# THE CHOSEN PIECE'S GROUND. In the pieces column, the pixel row holding the most pixels of the lifted ground colour is
# the chosen piece's row, and its first and last lifted pixels are the ground's edges. Added after the slice 2a window
# of 2026-12-17, whose captures showed each piece as a short box centred in the column (its ground 211 to 397, 187
# pixels, against the mock's 114 to 493, 380) while every test passed. A capture whose chosen ground is narrower than
# CHOSEN_GROUND_SHARE of the mock's FAILS THE RUN, so that bug is caught by the run and not only by a reader.
# A ROW COUNTS AS GROUND ONLY WHEN THE LIFTED PIXELS FILL CHOSEN_GROUND_FILL OF THE SPAN BETWEEN ITS FIRST AND LAST: the
# run 4 merchant capture had no piece chosen, and the grey note under its list, whose letters' anti-aliased edges come
# near the lifted colour, was read as a ground 304 pixels wide (88 lifted pixels between x 128 and 431, 29% of it).
# A ground's rows above and below its words are lifted edge to edge. AND ONLY WHEN IT HOLDS CHOSEN_GROUND_LEAST_PX: the
# same capture has a lone pixel near the lifted colour, which fills its own span. The slice 2a bug's ground was 187.
LIFT = rgb(spec.COLOURS["lift"])
PIECES_COLUMN = (80, 150, 520, 900)  # left, top, right, bottom: the pieces column inside the panel
CHOSEN_GROUND_SHARE = 0.9
CHOSEN_GROUND_FILL = 0.9
CHOSEN_GROUND_LEAST_PX = 40
GROUND_LEFT = "chosen piece ground, left (x)"
GROUND_RIGHT = "chosen piece ground, right (x)"


def chosen_ground(image: Image.Image):
    """The left and right edges of the widest row of lifted ground in the pieces column, or None when there is none. A
    row whose lifted pixels are scattered, as a text's edges are, is not ground (`CHOSEN_GROUND_FILL`)."""
    pixels = image.load()
    left, top, right, bottom = PIECES_COLUMN
    best = None
    for y in range(top, bottom):
        lifted = [x for x in range(left, right) if near(pixels[x, y], LIFT)]
        if len(lifted) < CHOSEN_GROUND_LEAST_PX or len(lifted) < CHOSEN_GROUND_FILL * (lifted[-1] - lifted[0] + 1):
            continue
        if best is None or len(lifted) > best[2]:
            best = (lifted[0], lifted[-1], len(lifted))
    return None if best is None else best[:2]


# (what, x, y): a single pixel whose colour is compared.
COLOUR_PROBES = (
    ("behind the panel", 40, 30),
    ("panel, bottom left", 300, 1000),
    ("panel, under the title", 200, 140),
)


def measure(image: Image.Image) -> dict[str, object]:
    found: dict[str, object] = {}
    for what, colour, axis, at, start, stop in EDGE_PROBES:
        if axis == "row":
            found[what] = first_along(image, colour, row=at, start=start, stop=stop)
        else:
            found[what] = first_along(image, colour, column=at, start=start, stop=stop)
    ground = chosen_ground(image)
    found[GROUND_LEFT], found[GROUND_RIGHT] = (None, None) if ground is None else ground
    pixels = image.load()
    for what, x, y in COLOUR_PROBES:
        found[what] = tuple(pixels[x, y][:3])
    return found


def difference(mock_value, capture_value) -> str:
    if mock_value is None or capture_value is None:
        return "not found in " + ("the mock" if mock_value is None else "the capture")
    if isinstance(mock_value, tuple):
        return "largest channel {}".format(max(abs(a - b) for a, b in zip(mock_value, capture_value, strict=True)))
    return "{:+d} px".format(capture_value - mock_value)


def show(value) -> str:
    if value is None:
        return "not found"
    if isinstance(value, tuple):
        return "#{:02X}{:02X}{:02X}".format(*value)
    return str(value)


def ground_check(in_mock: dict, in_capture: dict) -> tuple[str, bool]:
    """The table row for the chosen ground's width, and whether it fails the run."""
    if None in (in_mock[GROUND_LEFT], in_capture[GROUND_LEFT]):
        side = "the mock" if in_mock[GROUND_LEFT] is None else "the capture"
        return "| chosen piece ground, width | - | - | not found in {}; not checked |".format(side), False
    mock_width = in_mock[GROUND_RIGHT] - in_mock[GROUND_LEFT] + 1
    capture_width = in_capture[GROUND_RIGHT] - in_capture[GROUND_LEFT] + 1
    narrow = capture_width < CHOSEN_GROUND_SHARE * mock_width
    verdict = "FAILS: narrower than {:.0%} of the mock's".format(CHOSEN_GROUND_SHARE) if narrow else "{:+d} px".format(
        capture_width - mock_width)
    return "| chosen piece ground, width | {} | {} | {} |".format(mock_width, capture_width, verdict), narrow


def compare(mock_path: pathlib.Path, capture_path: pathlib.Path, out: pathlib.Path,
            stem: str) -> tuple[list[str], bool]:
    mock = Image.open(mock_path).convert("RGB")
    capture = Image.open(capture_path).convert("RGB")
    if capture.size != mock.size:
        # SAID, NOT HIDDEN: a capture at another size cannot be measured against the mock's pixels.
        return ["| size | {} | {} | the capture is not 1920 by 1080; nothing measured |".format(
            "x".join(map(str, mock.size)), "x".join(map(str, capture.size)))], False

    side = Image.new("RGB", (mock.width * 2, mock.height))
    side.paste(mock, (0, 0))
    side.paste(capture, (mock.width, 0))
    side.save(out / f"{stem}_side_by_side.png")
    Image.blend(mock, capture, 0.5).save(out / f"{stem}_overlay.png")

    in_mock, in_capture = measure(mock), measure(capture)
    rows = ["| {} | {} | {} | {} |".format(what, show(in_mock[what]), show(in_capture[what]),
                                           difference(in_mock[what], in_capture[what])) for what in in_mock]
    width_row, failed = ground_check(in_mock, in_capture)
    return rows + [width_row], failed


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--captures", required=True, type=pathlib.Path)
    parser.add_argument("--mocks", required=True, type=pathlib.Path)
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--screen", choices=sorted(SCREENS), default="forge",
                        help="which screen's tabs and mocks: the forge's five (the default) or the merchant's three")
    args = parser.parse_args(argv)
    args.out.mkdir(parents=True, exist_ok=True)
    tabs, mocks = SCREENS[args.screen]

    report: list[str] = []
    compared = 0
    failed_tabs: list[str] = []
    for number, (tab, mock_name) in enumerate(zip(tabs, mocks, strict=True), start=1):
        mock_path = args.mocks / mock_name
        capture_path = args.captures / CAPTURE.format(number)
        report += ["", f"## {number}. {tab}", ""]
        missing = [str(p) for p in (mock_path, capture_path) if not p.is_file()]
        if missing:
            report.append("Not compared: missing " + ", ".join(missing))
            continue
        report += ["| What | Mock | Capture | Difference |", "| :-- | :-- | :-- | :-- |"]
        rows, failed = compare(mock_path, capture_path, args.out, f"{number}_{tab.lower().replace(' ', '_')}")
        report += rows
        compared += 1
        if failed:
            failed_tabs.append(tab)

    title = "Crafting screen" if args.screen == "forge" else "Merchant screen"
    report.insert(0, f"# {title} captures against the mocks: {compared} of {len(tabs)} tabs compared")
    report.insert(1, "Chosen piece ground narrower than the mock's on: " + (", ".join(failed_tabs) or "no tab"))
    text = "\n".join(report) + "\n"
    (args.out / "differences.md").write_text(text, encoding="utf-8")
    print(text)
    # A TAB NOT COMPARED IS A FAILURE OF THE RUN, so a window cannot report comparisons it did not make.
    # SO DOES A CHOSEN PIECE GROUND NARROWER THAN THE MOCK'S, on any tab.
    return 0 if compared == len(tabs) and not failed_tabs else 1


if __name__ == "__main__":
    sys.exit(main())
