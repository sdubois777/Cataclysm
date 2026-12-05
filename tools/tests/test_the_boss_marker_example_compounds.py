"""The design document's example of the boss marker gives the figure the fight applies, compounded. Issue #3037, slice S7.

`docs/Cataclysm_GDD_v2.md`, under "What the player's clearing gives the bosses", says the empire map's marker lists each
arena's boss and what it has taken, and gives an example. Until slice S7 the example read "health +14% from 7 Elite
dungeons", which is 7 x 2% added. The fight compounds (`FCataclysmArenaBossStrength::For` in
`game/Source/Cataclysm/Dungeon/CataclysmArenaBossStrength.h` raises `Growth` to the count), and the marker shows the
fight's figure rounded to a whole percent, so 7 Elite are 1.02 ** 7 = 1.149, +15%. The coordinating session asked on
2026-12-05 for a check that keeps the document from drifting back to the added figure.
"""

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
GDD = REPO / "docs" / "Cataclysm_GDD_v2.md"
HEADER = REPO / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmArenaBossStrength.h"
LEAD = "**The empire map's marker for the Cataclysm dungeon lists each arena's boss and what it has taken**"
EXAMPLE = re.compile(r'"health \+(\d+)% from (\d+) Elite dungeons"')


def _growth() -> float:
    match = re.search(r"static\s+constexpr\s+float\s+Growth\s*=\s*([0-9.]+)f\s*;", HEADER.read_text(encoding="utf-8"))
    assert match is not None, f"{HEADER} no longer declares `static constexpr float Growth = <number>f;`."
    return float(match.group(1))


def _bullet() -> str:
    """The marker's bullet, from its lead sentence to the next line that is not its continuation."""
    lines = GDD.read_text(encoding="utf-8").splitlines()
    starts = [index for index, line in enumerate(lines) if line.startswith(f"- {LEAD}")]
    assert len(starts) == 1, f"{GDD} holds the marker's bullet {len(starts)} times; expected once, opening with {LEAD}"
    bullet = [lines[starts[0]]]
    for line in lines[starts[0] + 1:]:
        if not line.startswith("  "):
            break
        bullet.append(line.strip())
    return " ".join(bullet)


def _example(text: str) -> tuple[int, int]:
    match = EXAMPLE.search(text)
    assert match is not None, (
        f"The marker's bullet gives no example of the form \"health +N% from K Elite dungeons\": {text}")
    return int(match.group(1)), int(match.group(2))


def _compounded_percent(count: int) -> int:
    """The marker's rounding of the fight's figure: `FMath::RoundToInt((Multiplier - 1) * 100)`, half away from zero."""
    return int((_growth() ** count - 1.0) * 100.0 + 0.5)


def test_the_example_is_the_compounded_growth_rounded():
    percent, count = _example(_bullet())
    assert percent == _compounded_percent(count), (
        f"The design document's marker example says +{percent}% from {count} Elite dungeons; the fight compounds "
        f"{_growth()} to the {count}th power, which the marker shows as +{_compounded_percent(count)}%.")


def test_the_example_says_the_growth_compounds():
    assert "compounds" in _bullet(), "The marker's bullet no longer says the growth compounds."


def test_the_example_is_seven_elite_at_fifteen_and_the_added_figure_would_fail():
    """CONTROL: the example the coordinating session named, and the added figure is told apart from it, so the pass
    above is a comparison that a reversion to "+14%" fails."""
    assert _example(_bullet()) == (15, 7)
    assert _compounded_percent(7) == 15
    assert 7 * 2 != _compounded_percent(7)
    assert _example('for example "health +14% from 7 Elite dungeons"') == (14, 7)
