"""No day figure is printed with a fraction.

THE OWNER, 2026-12-21: "for some reason i'm getting dungeon walk times of decimals. We've been over this, you can't
have .x of a day. It's either a day or it isn't. ... it needs to round to the nearest whole number." The walk is
rounded where it is worked out (`UCataclysmEmpireRun::EffectiveWalkDaysFor`, through `UCataclysmDayClock::WholeDays`),
and so is a dungeon's timer (`UCataclysmSurgeScheduler::MakeDungeon`). This check is the other half: no format string
in the game's own code prints a figure with decimal places and calls it days, so a figure that did carry a fraction
could not reach the screen as one. `Cataclysm.WholeDayWalk.NoWalkFigureReachesTheScreenWithAFraction` checks the
figures themselves, in Unreal.

WHAT IT READS: every `.cpp` under `game/Source` outside a `Tests` directory, for a `%.Nf` with N of 1 or more followed
directly by the word "day" or "days". The walk printed "walk %.1f days" until 2026-12-21, and the run's description
of its dungeons "%.1f days until it resolves"; the control below holds the pattern to both. A figure that is not days,
with "days" later in the sentence ("%.2f upgrade stones ... no days"), is not matched.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"

#: A FIGURE WITH DECIMAL PLACES, THEN "day" OR "days" STRAIGHT AFTER IT.
FRACTIONAL_DAYS = re.compile(r"%\.[1-9]f[ -]days?\b")


def game_sources() -> list[pathlib.Path]:
    return sorted(path for path in SOURCE.rglob("*.cpp") if "Tests" not in path.parts)


def test_the_pattern_finds_the_line_this_replaced() -> None:
    """CONTROL: the walk's words until 2026-12-21, and a figure printed whole, which it must not match."""
    assert FRACTIONAL_DAYS.search('return FString::Printf(TEXT("walk %.1f days"), Tenths / 10.0);')
    assert FRACTIONAL_DAYS.search('FString::Printf(TEXT("%.1f days until it resolves"),')
    assert FRACTIONAL_DAYS.search('TEXT("so %.2f day left")')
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
