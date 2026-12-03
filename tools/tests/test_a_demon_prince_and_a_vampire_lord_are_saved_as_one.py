"""A Demon Prince and a Vampire Lord are saved with their marks and come back from a load marked, run record version 23.

WHY THIS EXISTS. Issue #3071: a saved creature carried no field for `ACataclysmEnemyCharacter::bIsADemonPrince` or
`bIsAVampireLord`, so after a load a prince had no "Demon Prince" under its bar and its death could bring another
prince, which the rule forbids (ruled 2026-12-02, issue #3027), and a lord had no "Vampire Lord" under its bar. The
coordinating session approved the fix on 2026-12-03: `FCataclysmSavedCreature::bIsADemonPrince` and `bIsAVampireLord`,
written by `CreatureRolesInto` and set again by `RestoreCreatureRoles`, as the Vengeful Wraith's mark is (issue #2725).

NOT THROUGH `RaisedByOf`, which the issue first proposed: a tag there puts the creature back raised by a rule
(`bRaisedByARule`), and the stairs' seal and the floor's clear do not count such a creature, while both a prince and a
lord are the floor's own creatures, which they count. The last check below keeps that boundary.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests
`Cataclysm.SaveLoad.ADemonPrinceComesBackNamedAndItsDeathStillBringsNone` and
`Cataclysm.SaveLoad.AVampireLordComesBackNamedAndItsDeathBringsAPrinceAsBeforeTheLoad` never run on a pull request.
Reading the source and the committed save file as text does.

WHAT IS NOT: what a restored prince or lord does in play. The automation tests check that.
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

MARKS = ("bIsADemonPrince", "bIsAVampireLord")


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function whose definition opens with `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def saved_creature() -> str:
    records = code(RECORDS)
    return body(records, "struct CATACLYSM_API FCataclysmSavedCreature")


def run_version() -> int:
    records = code(RECORDS)
    run = body(records, "class CATACLYSM_API UCataclysmRunSave")
    match = re.search(r"static constexpr int32 SchemaVersionNow = (\d+);", run)
    assert match, "the run record no longer states SchemaVersionNow"
    return int(match.group(1))


def test_the_saved_creature_carries_both_marks_at_run_record_version_23_or_later() -> None:
    creature = saved_creature()
    for mark in MARKS:
        assert re.search(r"UPROPERTY\([^)]*\bSaveGame\b[^)]*\)\s*bool " + mark + r" = false;", creature), (
            f"FCataclysmSavedCreature does not declare a saved `bool {mark} = false`")
    assert run_version() >= 23, "the run record is below version 23, the version that added the two marks"


def test_the_game_mode_writes_both_marks_and_sets_them_again_on_a_load() -> None:
    mode = code(GAME_MODE)
    gather = body(mode, "void ACataclysmDungeonGameMode::CreatureRolesInto(")
    restore = body(mode, "void ACataclysmDungeonGameMode::RestoreCreatureRoles(")
    for mark in MARKS:
        assert re.search(rf"Record\.{mark}\s*=\s*Creature\.{mark};", gather), (
            f"CreatureRolesInto does not write {mark} from the creature")
        branch = re.search(rf"if \(Saved\.{mark}\)\s*\{{\s*Creature\.{mark} = true;\s*\}}", restore)
        assert branch, f"RestoreCreatureRoles does not set {mark} again for a creature saved with it"


def test_no_raised_by_tag_stands_for_either_mark() -> None:
    """The boundary: a tag would put a prince or a lord back raised by a rule, which the stairs and the clear skip."""
    raised_by = body(code(GAME_MODE), "bool ACataclysmDungeonGameMode::RaisedByOf(")
    for mark in MARKS:
        assert mark not in raised_by, f"RaisedByOf now reads {mark}; a prince or a lord would load raised by a rule"


def test_the_committed_run_file_holds_each_mark_true_on_one_creature_and_false_on_another() -> None:
    version = run_version()
    path = FIXTURES / f"Run_v{version}.json"
    assert path.exists(), f"no committed run file at the run record's version {version}: {path.name}"
    record = json.loads(path.read_text(encoding="utf-8"))
    creatures = [creature for floor in _floors(record) for creature in floor]
    assert creatures, f"{path.name} holds no saved creature"
    for mark in MARKS:
        values = [creature.get(mark) for creature in creatures]
        assert None not in values, f"a creature in {path.name} has no {mark}"
        assert True in values and False in values, (
            f"{path.name} does not hold {mark} true on one creature and false on another, so a reader that ignored "
            f"the field would pass the fixture tests")


def _floors(node: object) -> list[list[dict]]:
    """Every list of saved creatures in the record, found by the key `Creatures`, wherever it sits."""
    found: list[list[dict]] = []
    if isinstance(node, dict):
        for key, value in node.items():
            if key == "Creatures" and isinstance(value, list):
                found.append([one for one in value if isinstance(one, dict)])
            else:
                found.extend(_floors(value))
    elif isinstance(node, list):
        for value in node:
            found.extend(_floors(value))
    return found


def test_the_two_round_trips_are_registered() -> None:
    tests = SAVE_LOAD_TESTS.read_text(encoding="utf-8")
    for name in ("Cataclysm.SaveLoad.ADemonPrinceComesBackNamedAndItsDeathStillBringsNone",
                 "Cataclysm.SaveLoad.AVampireLordComesBackNamedAndItsDeathBringsAPrinceAsBeforeTheLoad"):
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {SAVE_LOAD_TESTS.name}")
