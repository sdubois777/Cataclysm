"""A load keeps the Reaper's, the Corrupted Stalker's and the corrupted double's waits, on every floor. Issue #3242.

WHY THIS EXISTS. A load builds the saved floor again, and the floor's rebuild starts each hunter's wait at nought
(`ApplyFloorRulesToPlayer`). Nothing saved the seconds each had counted, so a load put every hunter not yet come back
to the start of its wait: The Reaper's ten seconds, and the Corrupted Stalker's and the corrupted double's sixty (thirty
after the first floor each hunts). #3234 (issue #3227) made those waits run across a whole Horde arena, so a load there
lost more. Saving and loading pushed a hunter back, a reward gained by loading.

RULED by the coordinating session on 2026-12-09 (docs/DECISIONS.md): the three waits are saved ON EVERY FLOOR. This
reverses, for these three hunters only, the restart the 2026-10-31 rulings applied to a wait not yet over. D1 still
covers the short clocks it named: a wave's 10 s clock, and a creature's mana and cooldowns.

WHAT IS SAVED: in the floor's rule state, `TheReaperSecondsOnFloor`, `CorruptedStalkerSecondsOnFloor` and
`ConsumptionDoubleSecondsOnFloor`, written by `FloorRuleStateNow` and put back by `RestoreFloorRuleState`, after the
rebuild set them to nought.

NO VERSION BUMP: nought is the wait every load started from before these fields, so a file written before them loads as
it did.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests that load a hunter's wait
never run on a pull request. Reading the source and the committed save file as text does.

WHAT IS NOT: whether a loaded hunter comes on time in play. The automation tests named at the end check that.
"""

from __future__ import annotations

import json
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"
RECORDS = SOURCE / "Save" / "CataclysmSaveRecords.h"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
SAVE_LOAD_TESTS = SOURCE / "Tests" / "CataclysmSaveLoadTests.cpp"
DOUBLE_TESTS = SOURCE / "Tests" / "CataclysmConsumptionDoubleTests.cpp"

# The rule state field, and the game mode member it is written from and put back into.
WAITS = {
    "TheReaperSecondsOnFloor": "TheReaperSecondsOnFloor",
    "CorruptedStalkerSecondsOnFloor": "CorruptedStalkerSecondsOnFloor",
    "ConsumptionDoubleSecondsOnFloor": "DoubleHunt.SecondsOnFloor",
}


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


def run_version() -> int:
    run = body(code(RECORDS), "class CATACLYSM_API UCataclysmRunSave")
    match = re.search(r"static constexpr int32 SchemaVersionNow = (\d+);", run)
    assert match, "the run record no longer states SchemaVersionNow"
    return int(match.group(1))


def test_the_rule_state_declares_each_wait_saved_with_a_default_of_nought() -> None:
    rule_state = body(code(RECORDS), "struct CATACLYSM_API FCataclysmSavedFloorRuleState")
    for field in WAITS:
        assert re.search(r"UPROPERTY\([^)]*\bSaveGame\b[^)]*\)\s*float " + field + r" = 0\.0f;", rule_state), (
            f"FCataclysmSavedFloorRuleState does not declare a saved `float {field} = 0.0f`")


def test_each_wait_is_written_on_every_floor_and_put_back_on_a_load() -> None:
    mode = code(GAME_MODE)
    now = body(mode, "FCataclysmSavedFloorRuleState ACataclysmDungeonGameMode::FloorRuleStateNow(")
    restore = body(mode, "void ACataclysmDungeonGameMode::RestoreFloorRuleState(")
    for field, member in WAITS.items():
        written = re.search(rf"\n\tOut\.{field}\s*=\s*{re.escape(member)};", now)
        assert written, (
            f"FloorRuleStateNow does not write {field} from {member} at the function's top level, so not on every "
            "floor, as ruled")
        assert re.search(rf"\n\t{re.escape(member)}\s*=\s*FMath::Max\(0\.0f,\s*State\.{field}\);", restore), (
            f"RestoreFloorRuleState does not put {field} back into {member} at the function's top level")


def test_the_waits_are_put_back_after_the_hunters_standing_at_the_save_are_raised() -> None:
    """After the double's saved flag and the raises of a hunter standing at the save, so each is the floor's last word."""
    restore = body(code(GAME_MODE), "void ACataclysmDungeonGameMode::RestoreFloorRuleState(")
    double_raised = restore.find("RaiseTheConsumptionDouble(&State.ConsumptionDoubleLocation)")
    stalker_raised = restore.find("RaiseTheCorruptedStalker(&State.CorruptedStalkerLocation)")
    assert double_raised != -1 and stalker_raised != -1, "RestoreFloorRuleState no longer raises a standing hunter"
    for field in WAITS:
        put_back = restore.find(f"State.{field}")
        assert put_back > max(double_raised, stalker_raised), (
            f"RestoreFloorRuleState reads {field} before it raises a hunter standing at the save")


def test_the_run_record_version_is_not_raised_for_these_fields() -> None:
    """No version bump, as ruled: 23 is the version the committed fixture and the converters are at."""
    assert run_version() == 23, (
        f"the run record is at version {run_version()}, not 23; issue #3242 added its fields without a version bump, "
        "so a raise must come from another change, with its own fixture")


def test_the_committed_run_file_holds_each_wait_with_a_value_other_than_its_default() -> None:
    path = FIXTURES / f"Run_v{run_version()}.json"
    assert path.exists(), f"no committed run file at the run record's version: {path.name}"
    record = json.loads(path.read_text(encoding="utf-8"))
    rule_states = [state for state in _all(record, "RuleState") if isinstance(state, dict)]
    assert rule_states, f"{path.name} holds no floor rule state"
    for field in WAITS:
        held = [state.get(field) for state in rule_states]
        assert all(isinstance(value, (int, float)) and value > 0 for value in held), (
            f"{path.name} does not hold {field} as a number above its default nought in every rule state: {held}")
    each = [tuple(state.get(field) for field in WAITS) for state in rule_states]
    assert all(len(set(values)) == len(values) for values in each), (
        f"{path.name} holds two of the waits at the same value, so a reader that swapped them would pass: {each}")


def _all(node: object, wanted: str) -> list:
    """Every value under the key `wanted` in the record, wherever it sits."""
    found: list = []
    if isinstance(node, dict):
        for key, value in node.items():
            if key == wanted:
                found.append(value)
            else:
                found.extend(_all(value, wanted))
    elif isinstance(node, list):
        for value in node:
            found.extend(_all(value, wanted))
    return found


def test_the_four_loads_are_registered() -> None:
    for path, name in ((SAVE_LOAD_TESTS, "Cataclysm.SaveLoad.AReapersWaitSavedPartWayThroughAHordeArenaIsKeptByALoad"),
                       (SAVE_LOAD_TESTS,
                        "Cataclysm.SaveLoad.ACorruptedStalkersWaitSavedPartWayThroughAHordeArenaIsKeptByALoad"),
                       (SAVE_LOAD_TESTS, "Cataclysm.SaveLoad.AHuntersWaitSavedOnAnOrdinaryFloorIsKeptByALoad"),
                       (DOUBLE_TESTS,
                        "Cataclysm.ConsumptionDouble.ACorruptedDoublesWaitSavedPartWayThroughAHordeArenaIsKeptByALoad")):
        tests = path.read_text(encoding="utf-8")
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {path.name}")
