"""Row 11 of the Death boss: an ordinary headstone activation's 1.5 s soul ember and marked grave, and the arrow.

WHY THIS EXISTS. `docs/Proposal_Death_Cataclysm_Boss.md`, row 11 of the attack table: "Becoming active: a soul ember
flies from the Gatekeeper to it over 1.5 s while its grave is marked", and under "Which headstone is chosen": "its grave
is marked for 1.5 seconds before it opens". The coordinating session accepted the plan and ruled on 2026-12-10: the
fight's first two headstones are active from the start and open at once (D1); a headstone is active and can be hit in its
1.5 s (D2); and the arrow shows from the activation (D3).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does.

WHAT IS NOT: that the grave is marked and opens, that the ember flies, and what the arrow points at, in a world. The
automation tests `Cataclysm.BossFloor.AnOrdinaryActivation...`, `Cataclysm.BossFloor.TheArrowPoints...` and
`Cataclysm.OffScreenArrow.` check that. Nothing checks how the arrow looks on screen.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
RULE_H = SOURCE / "Dungeon" / "CataclysmGraveyardHeadstones.h"
MODE_CPP = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Death_Cataclysm_Boss.md"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def becoming_active_seconds() -> float:
    grave = braced(code(RULE_H), "struct CATACLYSM_API FCataclysmOpenGrave")
    match = re.search(r"static constexpr float BecomingActiveSeconds = (-?[0-9.]+)f;", grave)
    assert match, "FCataclysmOpenGrave no longer states BecomingActiveSeconds"
    return float(match.group(1))


def proposal_seconds(pattern: str) -> float:
    text = PROPOSAL.read_text(encoding="utf-8")
    found = re.findall(pattern, text)
    assert len(found) == 1, f"the proposal says {pattern!r} {len(found)} times; the code was built from one"
    return float(found[0])


def test_the_ember_flies_for_the_seconds_row_11_gives():
    said = proposal_seconds(r"Becoming active: a soul ember flies from the Gatekeeper to it over ([0-9.]+) s while its "
                            r"grave is marked")
    assert becoming_active_seconds() == said


def test_the_grave_is_marked_for_the_seconds_the_headstone_limits_give():
    said = proposal_seconds(r"its grave is marked for ([0-9.]+) seconds\s+before it opens")
    assert becoming_active_seconds() == said


def test_the_waiting_graves_open_on_the_frame_not_on_the_beat():
    tick = braced(code(MODE_CPP), "void ACataclysmDungeonGameMode::Tick(")
    called = tick.find("OpenTheGravesWhoseMarkEnded();")
    gate = tick.find("SinceWaveCheckSeconds < SecondsBetweenWaveChecks")
    assert called != -1 and gate != -1 and called < gate, "it must run every frame, before the beat's gate"
