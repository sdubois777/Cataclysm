"""No day figure is printed with a fraction.

THE OWNER, 2026-12-21: "for some reason i'm getting dungeon walk times of decimals. We've been over this, you can't
have .x of a day. It's either a day or it isn't. ... it needs to round to the nearest whole number." AND 2027-01-01, to a
map that was to read "Day 12.5": "What do you mean the map now says day 12.5? We've already discussed this, days are whole
numbers". The walk is made whole where it is worked out (`UCataclysmEmpireRun::EffectiveWalkDaysFor`), and so is a dungeon's
timer (`UCataclysmSurgeScheduler::MakeDungeon`, through `UCataclysmDayClock::WholeDays`). This check is the other half:
the screens' one function for days rounds too, and no format string in the game's own code prints a figure with decimal
places and calls it days, or puts a point between two whole numbers, which is how the map was to say "12.5".
`Cataclysm.WholeDayWalk.NoWalkFigureReachesTheScreenWithAFraction` checks the figures themselves, in Unreal.

WHAT IT READS: every `.cpp` under `game/Source` outside a `Tests` directory, for a `%.Nf` with N of 1 or more followed
directly by the word "day" or "days", and for `%d.%d`. The walk printed "walk %.1f days" until 2026-12-21, and the run's
description of its dungeons "%.1f days until it resolves"; the control below holds the pattern to both. A figure that is
not days, with "days" later in the sentence ("%.2f upgrade stones ... no days"), is not matched.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"

#: A FIGURE WITH DECIMAL PLACES, THEN "day" OR "days" STRAIGHT AFTER IT.
#: OR A POINT BETWEEN TWO WHOLE NUMBERS, which no text of the game has for anything else.
FRACTIONAL_DAYS = re.compile(r"%\.[1-9]f[ -]days?\b|%d\.%d")


def game_sources() -> list[pathlib.Path]:
    return sorted(path for path in SOURCE.rglob("*.cpp") if "Tests" not in path.parts)


def test_the_pattern_finds_the_line_this_replaced() -> None:
    """CONTROL: the walk's words until 2026-12-21, and a figure printed whole, which it must not match."""
    assert FRACTIONAL_DAYS.search('return FString::Printf(TEXT("walk %.1f days"), Tenths / 10.0);')
    assert FRACTIONAL_DAYS.search('FString::Printf(TEXT("%.1f days until it resolves"),')
    assert FRACTIONAL_DAYS.search('TEXT("so %.2f day left")')
    assert FRACTIONAL_DAYS.search('FString::Printf(TEXT("%d.%d"), Day, Tenths);')
    assert not FRACTIONAL_DAYS.search('TEXT("%s of %d floors, %s, %.0f days left")')
    assert not FRACTIONAL_DAYS.search('TEXT("Dust and %.2f upgrade stones drawn at random. No gold, no days.")')
    assert not FRACTIONAL_DAYS.search('TEXT("walk %lld day%s")')


def test_no_day_figure_in_the_game_is_printed_with_a_fraction() -> None:
    sources = game_sources()
    assert len(sources) > 100, f"only {len(sources)} game source files found under {SOURCE}"
    found = []
    for path in sources:
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            if FRACTIONAL_DAYS.search(line):
                found.append(f"{path.relative_to(REPO_ROOT).as_posix()}:{number}: {line.strip()}")
    assert not found, "a day figure is printed with a fraction:\n" + "\n".join(found)


def test_the_screens_one_function_for_days_rounds_to_a_whole_number() -> None:
    """`DaysShown` words every walk and every countdown, and the map's first line prints the clock's whole day."""
    layout = (SOURCE / "Cataclysm" / "Interface" / "CataclysmEmpireMapLayout.cpp").read_text(encoding="utf-8")
    shown = layout[layout.index("FString UCataclysmEmpireMapLayout::DaysShown(float Days)"):]
    shown = shown[:shown.index("\n}")]
    assert "UCataclysmDayClock::WholeDays(Days)" in shown and 'TEXT("%lld day%s")' in shown, shown
    widget = (SOURCE / "Cataclysm" / "Interface" / "CataclysmEmpireMapWidget.cpp").read_text(encoding="utf-8")
    assert 'TEXT("Day %d%s ' in widget, "the map's first line no longer prints a whole day"
