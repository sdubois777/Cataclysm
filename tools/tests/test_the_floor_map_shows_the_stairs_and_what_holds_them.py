"""The floor map shows the stairs after five minutes on a floor, and what still holds them. The owner, 2026-12-16.

The owner's request, verbatim: "I think after 5 minutes on a floor we should show where the stairs are. And for other
mandatory things like killing altars in rift dungeons or seal bearers etc we should show where they are or the general
direction on the map. I'll leave the implementation to you, just make sure it looks good and works."

WHAT IS CHECKED HERE, FROM THE SOURCE AS TEXT, because continuous integration compiles no C++:

- the five minutes are counted by the floor's own clock, `FloorSecondsSincePlaced`, which is added to in one place,
  `NoteTheFloorsClearTime`, called from the game mode's `Tick`; and nothing in the game module makes an actor tick
  while the game is paused, so the clock stops while it is paused;
- the clock is saved in the floor's rule state and put back by a load, beside the three hunters' waits (issue #3242),
  and the committed run file holds it at a value other than its default;
- the figures are the owner's five minutes and the plan's five creatures.

WHAT IS NOT: whether the map draws what it should, which the `Cataclysm.FloorMap.` automation tests and the screenshot
window check.
"""

from __future__ import annotations

import json
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
RECORDS = SOURCE / "Save" / "CataclysmSaveRecords.h"
FLOOR_MAP = SOURCE / "Interface" / "CataclysmFloorMap.h"
RUN_FILE = REPO_ROOT / "game" / "Tests" / "SaveFixtures" / "Run_v23.json"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function or struct whose definition opens with `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def test_the_floor_clock_is_added_to_in_one_place_called_from_the_game_modes_tick() -> None:
    mode = code(GAME_MODE)
    additions = re.findall(r"FloorSecondsSincePlaced\s*\+=", mode)
    assert len(additions) == 1, f"the floor's clock is added to in {len(additions)} places, not one"
    assert re.search(r"FloorSecondsSincePlaced\s*\+=", body(mode, "void ACataclysmDungeonGameMode::NoteTheFloorsClearTime(")), (
        "the floor's clock is no longer added to in NoteTheFloorsClearTime")
    assert re.search(r"\bNoteTheFloorsClearTime\(\);", body(mode, "void ACataclysmDungeonGameMode::Tick(")), (
        "NoteTheFloorsClearTime is no longer called from the game mode's Tick")


def test_nothing_in_the_game_module_ticks_while_the_game_is_paused() -> None:
    """An actor ticks while paused only when told to, and only the inventory's figure is: it stands in the picture of an
    open screen, which pauses the game, and counts nothing. So the clock stops on a pause."""
    told = []
    for path in sorted(SOURCE.rglob("*")):
        if path.suffix not in {".h", ".cpp"} or path.name == "CataclysmFigureStage.cpp":
            continue
        for match in re.finditer(r"bTickEvenWhenPaused\s*=\s*true|SetTickableWhenPaused\s*\(\s*true", code(path)):
            told.append(f"{path.relative_to(REPO_ROOT)}: {match.group(0)}")
    assert not told, f"something now ticks while the game is paused, so the floor's clock may not stop: {told}"


def test_the_floor_clock_is_saved_and_put_back_by_a_load() -> None:
    rule_state = body(code(RECORDS), "struct CATACLYSM_API FCataclysmSavedFloorRuleState")
    assert re.search(r"UPROPERTY\([^)]*\bSaveGame\b[^)]*\)\s*float FloorSecondsOnThisFloor = 0\.0f;", rule_state), (
        "FCataclysmSavedFloorRuleState does not declare a saved `float FloorSecondsOnThisFloor = 0.0f`")
    mode = code(GAME_MODE)
    now = body(mode, "FCataclysmSavedFloorRuleState ACataclysmDungeonGameMode::FloorRuleStateNow(")
    restore = body(mode, "void ACataclysmDungeonGameMode::RestoreFloorRuleState(")
    assert re.search(r"\n\tOut\.FloorSecondsOnThisFloor\s*=\s*FloorSecondsSincePlaced;", now), (
        "FloorRuleStateNow does not write the floor's clock at the function's top level, so not on every floor")
    assert re.search(
        r"\n\tFloorSecondsSincePlaced\s*=\s*FMath::Max\(0\.0f,\s*State\.FloorSecondsOnThisFloor\);", restore), (
        "RestoreFloorRuleState does not put the floor's clock back at the function's top level")


def test_the_committed_run_file_holds_the_floor_clock_at_a_value_other_than_its_default() -> None:
    record = json.loads(RUN_FILE.read_text(encoding="utf-8"))
    held = []

    def find(node: object) -> None:
        if isinstance(node, dict):
            for key, value in node.items():
                if key == "RuleState" and isinstance(value, dict):
                    held.append(value.get("FloorSecondsOnThisFloor"))
                find(value)
        elif isinstance(node, list):
            for value in node:
                find(value)

    find(record)
    assert held, f"{RUN_FILE.name} holds no floor rule state"
    assert all(isinstance(value, (int, float)) and value > 0 for value in held), (
        f"{RUN_FILE.name} does not hold FloorSecondsOnThisFloor above its default nought in every rule state: {held}")


def test_the_figures_are_five_minutes_and_five_creatures() -> None:
    header = code(FLOOR_MAP)
    assert re.search(r"static constexpr float StairsRevealSeconds = 300\.0f;", header), (
        "the stairs are no longer shown after the owner's five minutes, 300 seconds")
    assert re.search(r"static constexpr int32 ArrowAtOrBelow = 5;", header), (
        "the direction arrow no longer shows at five or fewer creatures")
