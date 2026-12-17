"""The Tab floor map draws nothing along the edge of its square.

THE OWNER'S RULINGS. 2026-12-16, after the first screenshots: "That's too much
on an overlay map. remove the dark tint background and the legend." The
coordinating session kept a thin white line along the square's edge, because
that ruling did not name it. 2026-12-17: "remove that square border for the
overlay map, that should have been removed with the background and legend".

WHY THIS READS SOURCE TEXT. `AHUD::DrawHUD` does not run under -nullrhi (issue
#650), so no automation test sees what `ACataclysmHUD::DrawFloorMap` draws; the
tests in `CataclysmFloorMapTests.cpp` hold the statics it draws from. A line
put back along the square would pass every one of them.

WHAT IS CHECKED. The square is still the map's layout: the seen floor is cut
off at it (`UCataclysmFloorMap::ClipToArea`) and a mark beyond it is held on it
(`MarkerAt`, `EdgePointToward`), and those are judged on `UCataclysmFloorMap`,
not in the HUD. So the HUD has no reason to know where the square's sides are,
and every way it could draw them reads one of these: the square as a rectangle
(`FCataclysmFloorMapLayout::Area`), its half side (`HalfSide`), or an outline
helper (`DrawBorder`). The border's own constants are checked gone as well, so
a border put back with them is named by what it is.

WHAT IS NOT CHECKED. A line built from some other figure, such as the screen's
size. That would be a deliberate rebuild of the border rather than the old one
restored, and it would need its own ruling.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
INTERFACE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
HUD = INTERFACE / "CataclysmHUD.cpp"
FLOOR_MAP_HEADER = INTERFACE / "CataclysmFloorMap.h"


def draw_floor_map_body() -> str:
    """`ACataclysmHUD::DrawFloorMap`'s body, with line comments removed.

    COMMENTS ARE REMOVED because the body's comments quote the owner's ruling,
    which names the border; a search that read them would match the ruling.
    """
    if not HUD.is_file():
        pytest.skip(f"{HUD.name} is not present")
    text = HUD.read_text(encoding="utf-8")
    opening = text.find("void ACataclysmHUD::DrawFloorMap()")
    assert opening != -1, (
        "CataclysmHUD.cpp no longer defines ACataclysmHUD::DrawFloorMap. If it "
        "was renamed, rename it here.")
    brace = text.find("{", opening)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return "\n".join(re.sub(r"//.*$", "", line)
                                 for line in text[brace:index].splitlines())
    pytest.fail("DrawFloorMap's body is never closed")


#: What drawing along the square needs, and what it would mean to find it.
WAYS_TO_THE_SQUARES_SIDES = {
    r"\.Area\(\)": "asks for the square as a rectangle",
    r"\bHalfSide\b": "reads the square's half side",
    r"\bDrawBorder\(": "draws an outline",
}


@pytest.mark.parametrize("pattern,meaning", sorted(WAYS_TO_THE_SQUARES_SIDES.items()),
                         ids=["Area", "DrawBorder", "HalfSide"])
def test_the_map_drawing_never_reaches_the_squares_sides(pattern: str, meaning: str) -> None:
    body = draw_floor_map_body()
    found = [line.strip() for line in body.splitlines() if re.search(pattern, line)]
    assert not found, (
        f"ACataclysmHUD::DrawFloorMap {meaning}, which it needs only to draw "
        "along the map's square. The owner ruled on 2026-12-17: \"remove that "
        "square border for the overlay map\". Lines found:\n" + "\n".join(found))


@pytest.mark.parametrize("constant", ["BorderPxAt1080", "BorderOpacity"])
def test_the_borders_constants_are_gone(constant: str) -> None:
    if not FLOOR_MAP_HEADER.is_file():
        pytest.skip(f"{FLOOR_MAP_HEADER.name} is not present")
    header = FLOOR_MAP_HEADER.read_text(encoding="utf-8")
    assert not re.search(rf"\b{constant}\b", header), (
        f"UCataclysmFloorMap declares {constant}, the width or opacity of the "
        "line along the map's square, which the owner removed on 2026-12-17.")
