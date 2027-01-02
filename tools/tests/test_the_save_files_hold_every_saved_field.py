"""The saved files the engine's tests read hold every field the records write, and no other.

WHY THIS EXISTS. `Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites` asks the same question in the engine
and names the FIRST difference only. On 2027-01-01 War's siege had added three saved values, the run of the joined tree
named one, that one was added, and the next run failed again for the second. This names them all, without an engine.

WHAT IT READS: every `UPROPERTY` of the structs and classes in `CataclysmSaveRecords.h`, base classes included, against
`game/Tests/SaveFixtures`. `SchemaVersion` is written beside the record's own fields and belongs to the file.
"""

from __future__ import annotations

import json
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
RECORDS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Save" / "CataclysmSaveRecords.h"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"
OF_THE_FILE = {"schemaversion"}

TYPE = re.compile(r"^(?:struct|class)\s+CATACLYSM_API\s+(\w+)(?:\s*:\s*public\s+(\w+))?", re.MULTILINE)
FIELD = re.compile(r"UPROPERTY\(([^;{]*?)\)\s*\n\s*([\w:<>,\s*]+?)\s+(\w+)\s*(?:=[^;]*|\{[^;]*\})?;")


def saved_types() -> dict[str, dict[str, str]]:
    """Every saved type's fields and their types, with those of its bases."""
    text = RECORDS.read_text(encoding="utf-8")
    heads = list(TYPE.finditer(text))
    own: dict[str, dict[str, str]] = {}
    base: dict[str, str | None] = {}
    for head, after in zip(heads, [*heads[1:], None], strict=True):
        body = text[head.start():after.start() if after else len(text)]
        own[head.group(1)] = {field.group(3): " ".join(field.group(2).split())
                              for field in FIELD.finditer(body) if "Transient" not in field.group(1)}
        base[head.group(1)] = head.group(2)
    whole = {}
    for name in own:
        fields: dict[str, str] = {}
        at: str | None = name
        while at in own:
            fields = {**own[at], **fields}
            at = base[at]
        whole[name] = fields
    return whole


def differences(value: object, kind: str, where: str, types: dict[str, dict[str, str]]) -> list[str]:
    kind = kind.replace("struct ", "").strip()
    if held := re.match(r"TArray<(.*)>$", kind):
        return [found for at, each in enumerate(value if isinstance(value, list) else [])
                for found in differences(each, held.group(1), f"{where}[{at}]", types)]
    if held := re.match(r"TMap<\s*(.*?)\s*,\s*(.*)>$", kind):
        return [found for key, each in (value.items() if isinstance(value, dict) else [])
                for found in differences(each, held.group(2), f"{where}.{key}", types)]
    if kind not in types or not isinstance(value, dict):
        return []
    there = {key.lower(): key for key in value}
    found = []
    for field, of in types[kind].items():
        if field.lower() in there:
            found += differences(value[there[field.lower()]], of, f"{where}.{field}", types)
        else:
            found.append(f"{where} lacks {field}")
    known = {field.lower() for field in types[kind]} | OF_THE_FILE
    return found + [f"{where} holds {key}, which no record has" for low, key in there.items() if low not in known]


@pytest.mark.parametrize(("start", "record"), [("Run_v", "UCataclysmRunSave"), ("Character_v", "UCataclysmCharacterSave"),
                                               ("Account_v", "UCataclysmAccountSave")])
def test_a_saved_file_holds_every_field_its_record_writes(start: str, record: str) -> None:
    types = saved_types()
    assert len(types[record]) > 10, f"only {len(types.get(record, {}))} fields of {record} were read"
    files = sorted(FIXTURES.glob(f"{start}*.json"))
    assert files, f"no {start}*.json in {FIXTURES}"
    for path in files:
        found = differences(json.loads(path.read_text(encoding="utf-8-sig")), record, path.name, types)
        assert not found, "\n".join(found)


def test_a_field_taken_out_of_a_saved_file_is_named() -> None:
    """CONTROL: the two values of War's siege, taken out again, are both named."""
    path = sorted(FIXTURES.glob("Run_v*.json"))[-1]
    run = json.loads(path.read_text(encoding="utf-8-sig"))
    for gone in ("SiegeArmyAtTheStart", "SiegeWeaponsDestroyed"):
        del run["Floor"]["RuleState"][gone]
    assert differences(run, "UCataclysmRunSave", "run", saved_types()) == [
        "run.Floor.RuleState lacks SiegeArmyAtTheStart", "run.Floor.RuleState lacks SiegeWeaponsDestroyed"]
