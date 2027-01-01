"""Every colour the inventory screen draws is readable against its own panel.

WHY THIS EXISTS. Issue #734: a label in its item's rarity colour measured 3.95:1 against
the panel, below the 4.5:1 WCAG 2.1 asks for ordinary text, so all text is drawn in one ink.
And the project owner on 2026-12-31: the screen looked "a bit too... bright and
shiny/cartoony", so the frames and the grounds of the rarities are held to be dull.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so a check
written in the engine would never run on a pull request. This reads the colours
out of `game/Source/Cataclysm/Interface/CataclysmInventoryScreen.cpp` as text and
out of the two generated tables as data, which is the same arrangement
`tools/tests/test_the_carried_bag_is_twenty_by_twelve_cells.py` uses and its header
says why.

WHAT THE THRESHOLDS ARE. WCAG 2.1 success criterion 1.4.3 asks 4.5:1 for ordinary text.
Its 3:1 for the boundary of a control is NOT kept by the frames since 2026-12-31: that is the
price of the darker look, and `docs/Inventory_Screen_Design.md`, "Dark, worn and dull", says so
and gives the limits that are checked here instead.

WHAT THIS DOES NOT CHECK. Whether the screen looks good, which no test can see.
"""

from __future__ import annotations

import colorsys
import csv
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SCREEN_CPP = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
              / "CataclysmInventoryScreen.cpp")
GEAR_RARITY = REPO_ROOT / "game" / "Data" / "GearRarity.csv"
MATERIAL_TIERS = REPO_ROOT / "game" / "Data" / "MaterialTiers.csv"

#: WCAG 2.1 success criterion 1.4.3, ordinary text.
TEXT_CONTRAST = 4.5

#: The limits of `docs/Inventory_Screen_Design.md`, with half a step of rounding.
GROUND_BRIGHTEST = 30
GROUND_SATURATION = 0.35
FRAME_SATURATION = 0.555

#: `{TEXT("42823A"), TEXT("141E13")},`: a frame and its ground.
TABLE_ROW = re.compile(r'\{TEXT\("([0-9A-F]{6})"\), TEXT\("([0-9A-F]{6})"\)\}')

#: `const TCHAR* UCataclysmInventoryScreen::PanelHex = TEXT("0A0F12");`
NAMED_COLOUR = re.compile(
    r"const\s+TCHAR\*\s+UCataclysmInventoryScreen::(\w+)\s*=\s*"
    r"TEXT\(\s*\"([0-9A-Fa-f]{6})\"\s*\)\s*;")


def linear(component: float) -> float:
    """One sRGB channel as linear light. WCAG 2.1 relative luminance."""
    return (component / 12.92 if component <= 0.03928
            else ((component + 0.055) / 1.055) ** 2.4)


def luminance(hex_colour: str) -> float:
    r, g, b = (int(hex_colour[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return 0.2126 * linear(r) + 0.7152 * linear(g) + 0.0722 * linear(b)


def contrast(a: str, b: str) -> float:
    la, lb = luminance(a), luminance(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def srgb_hex(linear_value: float) -> str:
    """One linear channel back to a two-digit sRGB hex pair."""
    if linear_value <= 0.0031308:
        encoded = linear_value * 12.92
    else:
        encoded = 1.055 * (linear_value ** (1 / 2.4)) - 0.055
    return f"{max(0, min(255, round(encoded * 255))):02X}"


@pytest.fixture(scope="module")
def named() -> dict[str, str]:
    """The screen's own colours, by the name the C++ gives each one."""
    if not SCREEN_CPP.is_file():
        pytest.fail(
            "game/Source/Cataclysm/Interface/CataclysmInventoryScreen.cpp does "
            "not exist. The inventory screen is issue #731; if the file was "
            "renamed, rename it here too.")

    found = dict(NAMED_COLOUR.findall(SCREEN_CPP.read_text(encoding="utf-8")))
    assert found, (
        "No 'const TCHAR* UCataclysmInventoryScreen::Name = TEXT(\"RRGGBB\");' "
        "lines were found. If the colours changed shape, update NAMED_COLOUR "
        "in this test.")
    return {name: value.upper() for name, value in found.items()}


def colours_from(path: pathlib.Path, key_column: str) -> dict[str, str]:
    """A generated table's Colour column, converted from linear back to sRGB.

    The tables store what the engine uses, which is linear light, because
    `tools/generate_datatables.py` converts the sRGB written in the design
    workbook on the way in. Contrast is defined on sRGB, so it is converted back
    here rather than the workbook being read, which would need openpyxl and
    would not check what the engine actually loads.
    """
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")

    found: dict[str, str] = {}
    with open(path, encoding="utf-8-sig", newline="") as handle:
        for row in csv.DictReader(handle):
            parts = dict(
                piece.split("=", 1)
                for piece in row.get("Colour", "").strip('"()').split(",")
                if "=" in piece
            )
            if not {"R", "G", "B"} <= parts.keys():
                continue
            found[row[key_column]] = "".join(
                srgb_hex(float(parts[channel])) for channel in ("R", "G", "B"))
    assert found, f"{path.name} has no readable Colour column."
    return found


def test_the_ink_is_readable_on_the_panel(named) -> None:
    """The one colour every piece of text on this screen is drawn in.

    THE WHOLE REASON THE LABELS STOPPED CARRYING THE RARITY. Thirteen text
    colours meant thirteen contrast ratios to keep above the threshold and one
    of them was already under it. One ink is one ratio.
    """
    for name in ("InkHex", "PanelHex"):
        assert name in named, (
            f"UCataclysmInventoryScreen no longer defines {name}. Every piece "
            f"of text on the inventory screen is drawn in the ink, on the "
            f"panel; if either was renamed, rename it here too.")

    ratio = contrast(named["InkHex"], named["PanelHex"])
    assert ratio >= TEXT_CONTRAST, (
        f"The inventory screen's text colour #{named['InkHex']} measures "
        f"{ratio:.2f}:1 against its panel #{named['PanelHex']}. WCAG 2.1 asks "
        f"{TEXT_CONTRAST}:1 for ordinary text, and the design document commits "
        f"to accessibility. Issue #734.")


def test_all_text_is_readable_on_every_ground(named, table) -> None:
    """A piece without a picture shows its name on its own ground; the quiet ink is for the lines under the bag."""
    assert contrast(named["QuietInkHex"], named["PanelHex"]) >= TEXT_CONTRAST
    for whose, (_, ground) in table.items():
        assert contrast(named["InkHex"], ground) >= TEXT_CONTRAST, f"a name on the ground of {whose} cannot be read"


@pytest.fixture(scope="module")
def table() -> dict[str, tuple[str, str]]:
    """Frame and ground of every rarity and material tier, from the one table in the C++, which has the data's order."""
    found = TABLE_ROW.findall(SCREEN_CPP.read_text(encoding="utf-8"))
    return dict(zip(floor_colours(), found, strict=True))


def floor_colours() -> dict[str, str]:
    return {**colours_from(GEAR_RARITY, "Rarity"), **colours_from(MATERIAL_TIERS, "TierName")}


def hue_saturation_brightest(hexed: str) -> tuple[float, float, int]:
    red, green, blue = (int(hexed[i:i + 2], 16) for i in (0, 2, 4))
    hue, saturation, value = colorsys.rgb_to_hsv(red / 255, green / 255, blue / 255)
    return hue * 360, saturation, round(value * 255)


def test_every_rarity_is_dull_dark_and_in_its_own_hue(table) -> None:
    """The coordinating session's limits after the owner's remark, and the hue of the data's own colour."""
    for whose, colour in floor_colours().items():
        frame, ground = table[whose]
        hue, saturation, _ = hue_saturation_brightest(frame)
        ground_hue, ground_saturation, brightest = hue_saturation_brightest(ground)
        own_hue, own_saturation, _ = hue_saturation_brightest(colour)
        assert saturation <= FRAME_SATURATION, f"{whose}: the frame #{frame} is too bright a colour, {saturation:.2f}"
        assert ground_saturation <= GROUND_SATURATION and brightest <= GROUND_BRIGHTEST, (
            f"{whose}: the ground #{ground} has saturation {ground_saturation:.2f} and {brightest} of 255")
        assert contrast(frame, ground) >= 1.8, f"{whose}: the frame #{frame} is hardly seen round #{ground}"
        if own_saturation > 0.05:
            for what, seen, allowed in (("frame", hue, 6), ("ground", ground_hue, 14)):
                apart = abs((seen - own_hue + 180) % 360 - 180)
                assert apart <= allowed, f"{whose}: the {what}'s hue is {apart:.0f} degrees from the colour on the floor"
        else:
            assert saturation < 0.05, f"{whose} is grey on the floor and not here"
