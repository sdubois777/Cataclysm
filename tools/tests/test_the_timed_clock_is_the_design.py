"""A Timed dungeon's clock gives the seconds the design document says it gives.

`docs/Cataclysm_GDD_v2.md`, "Timed Dungeons", holds the seconds a floor gives at each difficulty tier, how many
times that tier 1's first floor gives, the last floor's extra seconds, what a kill gives, the seconds at which the clock turns red, and the shares of the time left at which the last boss
drops more items.
`game/Source/Cataclysm/Dungeon/CataclysmTimedClock.h` holds the same figures for the game. They are tuned against the owner's
play, so one of the two will be changed by somebody who does not know of the other.

WHAT THIS CANNOT CHECK is what the clock does with the figures: `Cataclysm.TimedDungeon.` does that in Unreal.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DESIGN = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
CLOCK = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmTimedClock.h"
HEADING = "## **Timed Dungeons**"


def the_section() -> str:
    text = DESIGN.read_text(encoding="utf-8")
    assert text.count(HEADING) == 1, f"docs/Cataclysm_GDD_v2.md has {text.count(HEADING)} headings {HEADING!r}, not one"
    return text.split(HEADING, 1)[1].split("\n## ", 1)[0]


def the_only(pattern: str, text: str, what: str) -> str:
    found = re.findall(pattern, text)
    assert len(found) == 1, f"{what}: found {len(found)} times, not once"
    return found[0]


def the_games(name: str) -> float:
    return float(the_only(rf"static constexpr float {name} = ([0-9.]+)f;", CLOCK.read_text(encoding="utf-8"), name))


def test_each_tiers_seconds_a_floor_are_the_designs() -> None:
    row = the_only(r"\| Seconds each floor gives \|([^\n]+)\|", the_section(), "the design's row of seconds")
    designed = [float(cell) for cell in row.split("|")]
    listed = the_only(r"FloorSecondsByTier\[\] = \{([^}]+)\};", CLOCK.read_text(encoding="utf-8"), "FloorSecondsByTier")
    built = [float(figure.strip().rstrip("f")) for figure in listed.split(",")]
    assert len(designed) == 8, "one figure for each of the eight difficulty tiers"
    assert built == designed


def test_the_other_seconds_are_the_designs() -> None:
    section = the_section()
    the_only(r"At tier 1 the first floor gives twice its seconds", section, "tier 1's first floor")
    assert the_games("TimesOnTheFirstFloorOfTierOne") == 2.0
    more = float(the_only(r"The last floor gives (\d+) seconds more", section, "the last floor's extra"))
    assert the_games("SecondsMoreOnTheLastFloor") == more
    assert the_games("SecondsAKill") == float(the_only(r"gives ([\d.]+) seconds at every tier", section, "a kill's"))
    assert the_games("SecondsThatWarn") == float(the_only(r"red with (\d+) seconds or fewer", section, "the red clock's"))


def test_the_last_bosss_items_for_the_time_left_are_the_designs() -> None:
    section = the_section()
    half_again = float(the_only(r"With (\d+)% or more of all the time given still left as it dies, it is sure to drop half "
                                r"as many again, rounded up\.", section, "the lower step"))
    twice = float(the_only(r"With (\d+)% or more, it is sure to drop twice as many\.", section, "the upper step"))
    listed = the_only(r"LootSteps\[\] = \{(\{.+\})\};", CLOCK.read_text(encoding="utf-8"), "LootSteps")
    built = [(float(share) * 100.0, float(times)) for share, times in re.findall(r"\{([0-9.]+)f, ([0-9.]+)f\}", listed)]
    assert built == [(twice, 2.0), (half_again, 1.5)], "the most time left first, as `ItemsWithLeft` reads them"
