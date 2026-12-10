"""A Horde wave saved part way in loads part way in, with no save version raised. Issue #3213.

WHY THIS EXISTS. A load builds the saved floor again, and on a Horde floor that queued the floor's whole wave again,
while the wave's creatures that had arrived came back from the save as well, outside the wave. #3211's control test
measured it on the last wave: 12 creatures standing outside the wave and 45 more walking in. The coordinating session
ruled it fixed on 2026-12-07: save how far the wave had got and trim the rebuilt queue on load.

WHAT IS SAVED:
- per creature, `FCataclysmSavedCreature::bInCurrentWave`, written by `CreatureRolesInto` and read by
  `RestoreCreatureRoles`, which puts the creature back in `CurrentWave`;
- in the floor's rule state, `WavePlacementsTaken`, `WaveSpawned`, `WaveGroupsReleased` and `WaveReleasedNotPlaced`,
  written by `FloorRuleStateNow` and read by `RestoreFloorRuleState`, which queues the wave's placements from
  `WavePlacementsTaken` on.

NO VERSION BUMP, as `bHordeArenaCleared` (#3211): every default is what a file written before the fields means. A wave in
play has always tried its first placements in the call that begins it, so `WavePlacementsTaken` of nought is only ever an
older file, which loads as it did.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests that load a wave part
way in never run on a pull request. Reading the source and the committed save file as text does.

WHAT IS NOT: what a loaded wave does in play. The automation tests named at the end check that.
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

CREATURE_FIELD = "bInCurrentWave"
RULE_STATE_FIELDS = ("WavePlacementsTaken", "WaveSpawned", "WaveGroupsReleased", "WaveReleasedNotPlaced")
# The rule state field and the game mode member it is written from.
WRITTEN_FROM = {
    "WavePlacementsTaken": "WavePlacementsTried",
    "WaveSpawned": "WaveSpawned",
    "WaveGroupsReleased": "WaveGroupsReleasedCount",
    "WaveReleasedNotPlaced": "WaveReleasedNotPlaced",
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


def test_the_records_declare_the_fields_saved_with_their_defaults() -> None:
    records = code(RECORDS)
    creature = body(records, "struct CATACLYSM_API FCataclysmSavedCreature")
    assert re.search(r"UPROPERTY\([^)]*\bSaveGame\b[^)]*\)\s*bool " + CREATURE_FIELD + r" = false;", creature), (
        f"FCataclysmSavedCreature does not declare a saved `bool {CREATURE_FIELD} = false`")
    rule_state = body(records, "struct CATACLYSM_API FCataclysmSavedFloorRuleState")
    for field in RULE_STATE_FIELDS:
        assert re.search(r"UPROPERTY\([^)]*\bSaveGame\b[^)]*\)\s*int32 " + field + r" = 0;", rule_state), (
            f"FCataclysmSavedFloorRuleState does not declare a saved `int32 {field} = 0`")


def test_the_game_mode_writes_each_field_and_reads_it_on_a_load() -> None:
    mode = code(GAME_MODE)
    gather = body(mode, "void ACataclysmDungeonGameMode::CreatureRolesInto(")
    roles = body(mode, "void ACataclysmDungeonGameMode::RestoreCreatureRoles(")
    assert re.search(rf"Record\.{CREATURE_FIELD}\s*=\s*CurrentWave\.Contains\(", gather), (
        f"CreatureRolesInto does not write {CREATURE_FIELD} from CurrentWave")
    assert re.search(rf"if \(Saved\.{CREATURE_FIELD}\b[^)]*\)\s*\{{\s*CurrentWave\.AddUnique\(&Creature\);", roles), (
        f"RestoreCreatureRoles does not put a creature saved with {CREATURE_FIELD} back in CurrentWave")

    now = body(mode, "FCataclysmSavedFloorRuleState ACataclysmDungeonGameMode::FloorRuleStateNow(")
    restore = body(mode, "void ACataclysmDungeonGameMode::RestoreFloorRuleState(")
    for field, member in WRITTEN_FROM.items():
        assert re.search(rf"Out\.{field}\s*=\s*{member};", now), (
            f"FloorRuleStateNow does not write {field} from {member}")
        assert f"State.{field}" in restore, f"RestoreFloorRuleState does not read {field}"


def test_the_trim_queues_the_wave_from_the_placements_taken() -> None:
    """The load's queue is the wave as decided, from the saved count of placements tried on, not the rebuild's queue."""
    restore = body(code(GAME_MODE), "void ACataclysmDungeonGameMode::RestoreFloorRuleState(")
    assert re.search(r"FMath::Clamp\(State\.WavePlacementsTaken,\s*0,\s*WaveAsPopulated\.Num\(\)\)", restore), (
        "RestoreFloorRuleState no longer clamps the saved WavePlacementsTaken to the wave as decided")
    assert re.search(r"for \(int32 Index = Taken; Index < WaveAsPopulated\.Num\(\); \+\+Index\)", restore), (
        "RestoreFloorRuleState no longer queues the wave from the placements taken on")


def test_the_run_record_version_is_not_raised_for_these_fields() -> None:
    """No version bump, as ruled: 23 is the version the committed fixture and the converters are at."""
    assert run_version() == 23, (
        f"the run record is at version {run_version()}, not 23; issue #3213 added its fields without a version bump, "
        "so a raise must come from another change, with its own fixture")


def test_the_committed_run_file_holds_every_field_with_a_value_other_than_its_default() -> None:
    path = FIXTURES / f"Run_v{run_version()}.json"
    assert path.exists(), f"no committed run file at the run record's version: {path.name}"
    record = json.loads(path.read_text(encoding="utf-8"))
    creatures = [creature for floor in _all(record, "Creatures") for creature in floor if isinstance(creature, dict)]
    assert creatures, f"{path.name} holds no saved creature"
    values = [creature.get(CREATURE_FIELD) for creature in creatures]
    assert None not in values, f"a creature in {path.name} has no {CREATURE_FIELD}"
    assert True in values and False in values, (
        f"{path.name} does not hold {CREATURE_FIELD} true on one creature and false on another, so a reader that "
        "ignored the field would pass the fixture tests")
    rule_states = [state for state in _all(record, "RuleState") if isinstance(state, dict)]
    assert rule_states, f"{path.name} holds no floor rule state"
    for field in RULE_STATE_FIELDS:
        held = [state.get(field) for state in rule_states]
        assert all(isinstance(value, int) and value != 0 for value in held), (
            f"{path.name} does not hold {field} as a number other than its default nought in every rule state: {held}")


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
    tests = SAVE_LOAD_TESTS.read_text(encoding="utf-8")
    for name in ("Cataclysm.SaveLoad.AHordeWaveSavedPartWayInLoadsPartWayIn",
                 "Cataclysm.SaveLoad.AHordeLastWaveSavedPartWayInLoadsPartWayIn",
                 "Cataclysm.SaveLoad.AHordeWaveSavedWithAllOfItArrivedLoadsWithNoneToCome",
                 "Cataclysm.SaveLoad.AfterAHordeWaveLoadsItsRestoredCreaturesHoldBackTheNextWave"):
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {SAVE_LOAD_TESTS.name}")
