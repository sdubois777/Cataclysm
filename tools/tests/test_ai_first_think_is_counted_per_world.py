"""A creature's first AI think is staggered by a count kept per world, not one kept for the whole process.

WHY THIS EXISTS. Issue #2827. `ACataclysmEnemyController` staggers each creature's first thinking pass by a count of
the possessions made before it (`FirstThinkDelaySeconds`, issue #1543). The count was one for the whole editor process,
so a creature's first think depended on how many enemies earlier tests had possessed, and a test that moved the clock
with an enemy alive could give one result alone and another in the whole suite: #2811's two tests did, in window D.
The count is now
kept per world. In play nothing changes inside a world, and creatures of two worlds never share a timer manager.
`FCataclysmTimerSpread` keeps it since 2026-12-21, for the thinking and for every character's quarter-second step.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so
`Cataclysm.AI.ACreaturesFirstThinkDependsOnlyOnItsOwnWorld` never runs on a pull request.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def test_the_count_is_kept_for_each_world_and_forgotten_with_it() -> None:
    assert re.search(r"TMap<\s*TObjectKey<\s*UWorld\s*>\s*,\s*FStarted\s*>\s+StartedByWorld", code(CHARACTER / "CataclysmTimerSpread.h")), (
        "the count of the timers started is not kept per world")
    text = code(CHARACTER / "CataclysmTimerSpread.cpp")
    take = text[text.index("FCataclysmTimerSpread::StartedIn("):]
    assert "FindOrAdd(TObjectKey<UWorld>(World))" in take, "the count taken is not the world's own"
    assert "ResolveObjectPtr() == nullptr" in take and "RemoveCurrent()" in take, (
        "the counts of worlds that are gone are never removed, so the map grows with every test world")


def test_the_first_think_is_staggered_by_the_worlds_own_count() -> None:
    text = code(CHARACTER / "CataclysmEnemyController.cpp")
    assert not re.search(r"\buint32\s+GCataclysmEnemyControllerPossessions\s*=", text), (
        "a process-wide possession count came back, so a first think depends on what earlier tests possessed")
    assert re.search(r"NextFirstDelaySeconds\(\s*World\s*,\s*ThinkIntervalSeconds\s*\)", text), (
        "OnPossess does not stagger the first think by its world's own count")


def test_the_first_quarter_second_step_is_staggered_too() -> None:
    text = code(CHARACTER / "CataclysmCharacterBase.cpp")
    assert re.search(r"NextFirstDelaySeconds\(\s*World\s*,\s*UCataclysmRegeneration::StepSeconds\s*\)", text), (
        "every character waits the same first delay again, so creatures made in one frame take every step in one frame")
