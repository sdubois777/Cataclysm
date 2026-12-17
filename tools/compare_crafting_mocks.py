"""Put each crafting screen capture beside its approved mock, and measure where they differ.

    python tools/compare_crafting_mocks.py --captures <dir of tab_1.png..tab_5.png> --mocks <dir of the mocks> --out <dir>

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

# HOW FAR A PIXEL MAY BE FROM A COLOUR, in any one 0-255 channel, and still be that colour. Anti-aliasing and the
# browser's colour handling move a line's pixels a few steps; ten keeps the panel's near-black from matching a rule.
TOLERANCE = 10


def rgb(hex_colour: str) -> tuple[int, int, int]:
    return tuple(int(hex_colour[i:i + 2], 16) for i in (0, 2, 4))


def near(pixel, colour, tolerance=TOLERANCE) -> bool:
    return all(abs(int(a) - int(b)) <= tolerance for a, b in zip(pixel[:3], colour, strict=True))


def first_along(image: Image.Image, colour, *, row=None, column=None, start: int, stop: int):
    """The first coordinate from `start` towards `stop` (either direction) on that row or column whose pixel is
    `colour`, or None."""
    step = 1 if stop >= start else -1
    pixels = image.load()
    for position in range(start, stop + step, step):
        pixel = pixels[position, row] if row is not None else pixels[column, position]
        if near(pixel, colour):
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


def compare(mock_path: pathlib.Path, capture_path: pathlib.Path, out: pathlib.Path, stem: str) -> list[str]:
    mock = Image.open(mock_path).convert("RGB")
    capture = Image.open(capture_path).convert("RGB")
    if capture.size != mock.size:
        # SAID, NOT HIDDEN: a capture at another size cannot be measured against the mock's pixels.
        return ["| size | {} | {} | the capture is not 1920 by 1080; nothing measured |".format(
            "x".join(map(str, mock.size)), "x".join(map(str, capture.size)))]

    side = Image.new("RGB", (mock.width * 2, mock.height))
    side.paste(mock, (0, 0))
    side.paste(capture, (mock.width, 0))
    side.save(out / f"{stem}_side_by_side.png")
    Image.blend(mock, capture, 0.5).save(out / f"{stem}_overlay.png")

    in_mock, in_capture = measure(mock), measure(capture)
    return ["| {} | {} | {} | {} |".format(what, show(in_mock[what]), show(in_capture[what]),
                                           difference(in_mock[what], in_capture[what])) for what in in_mock]


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--captures", required=True, type=pathlib.Path)
    parser.add_argument("--mocks", required=True, type=pathlib.Path)
    parser.add_argument("--out", required=True, type=pathlib.Path)
    args = parser.parse_args(argv)
    args.out.mkdir(parents=True, exist_ok=True)

    report: list[str] = []
    compared = 0
    for number, (tab, mock_name) in enumerate(zip(TABS, MOCKS, strict=True), start=1):
        mock_path = args.mocks / mock_name
        capture_path = args.captures / CAPTURE.format(number)
        report += ["", f"## {number}. {tab}", ""]
        missing = [str(p) for p in (mock_path, capture_path) if not p.is_file()]
        if missing:
            report.append("Not compared: missing " + ", ".join(missing))
            continue
        report += ["| What | Mock | Capture | Difference |", "| :-- | :-- | :-- | :-- |"]
        report += compare(mock_path, capture_path, args.out, f"{number}_{tab.lower()}")
        compared += 1

    report.insert(0, f"# Crafting screen captures against the mocks: {compared} of {len(TABS)} tabs compared")
    text = "\n".join(report) + "\n"
    (args.out / "differences.md").write_text(text, encoding="utf-8")
    print(text)
    # A TAB NOT COMPARED IS A FAILURE OF THE RUN, so a window cannot report five comparisons it did not make.
    return 0 if compared == len(TABS) else 1


if __name__ == "__main__":
    sys.exit(main())
