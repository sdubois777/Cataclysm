"""Make COPIES of one character's saves face several Cataclysm bosses at once, with every carried item one level up.

Usage:
    python tools/prepare_save_two_bosses.py <copied SaveGames folder> <new folder> \
        --character F7D0814C42A334CC5D49559C352A83C1 --tier 2 --bosses War,Death \
        --modifiers War=War_Royal_Guard,War_War_Banner --modifiers Death=Death_Grave_Tide,Death_Soul_Chains

WHY IT EXISTS. The project owner asked, on 2026-12-12: "make it t2 with both of those bosses unlocked, and just make
all of my gear one more level than they are now" -- the War boss and the Death boss, on the character "turret" as the
2026-12-11 backup holds it. The game has no console command for any of the three. The coordinating session ruled the
shape the same day: two separate boss dungeons, one arena each, and not one dungeon with two arenas.

WHAT IT CHANGES IN THE CHARACTER SAVE, and nothing else: every item's `GearLevel`, +1, for the items worn
(`WornGear`), carried (`CarriedSlots`) and stashed (`PrivateStash`). An empty slot (`base` "None") is left. A level
past `FCataclysmItem::MaxGearLevel` (10) is refused. Raising the level alone leaves a whole item, because an affix
stores its tier and roll and the game works its value out from the level (`CataclysmItem.h`, `FCataclysmAffixRoll`).
The character's tier is CHECKED, not changed.

WHAT IT CHANGES IN THE RUN SAVE THE CHARACTER NAMES, and nothing else:

- `ActiveCataclysms`, to the bosses named, in that order;
- `QuestObjectivesByCataclysm`, to each one's count at that many faced -- ceil(full / sqrt(faced)), as
  `UCataclysmRoster::QuestObjectivesNeededFor` -- so each counts as complete, and `QuestObjectives` to their sum;
- one boss dungeon per Cataclysm appended to `Dungeons`, each as `UCataclysmEmpireRun::OpenCataclysmDungeonIfEarned`
  makes one: on no city, one arena of its own, scored as 125 floors, walked in one day, a timer that never runs out;
  with the modifier rows named and their summed weight. It takes no sub-type (`None`), as a Fallen City takes none;
- one matching entry per new dungeon in `DungeonTimers`, and `NextDungeonId` past them;
- `bCataclysmDungeonOpened`, `CataclysmDungeonOpenedDay` (today) and `CataclysmDungeonBaseFloors` (125).

The game opens a boss dungeon only when a Quest dungeon is cleared, never when a save loads, so the dungeons have to
be in the save. Every dungeon already standing keeps its Cataclysm and its modifiers; that is stated, not overlooked.

IT EDITS LINES, NOT A RE-WRITTEN DOCUMENT, as `tools/switch_save_boss.py` does and for its reason: the game writes
floats with more digits than Python would. The result is parsed and compared with the original parsed and edited in
memory, and any difference refuses the write.

IT NEVER TOUCHES A LIVE SAVE. A path through a folder named `SaveGames` or `Packaged` is refused, either way round.
A backup under `.claude/save-backups` keeps its files in a folder named `SaveGames` too, so copy them into a folder of
another name first and read from that. Every other file in the source folder is copied byte for byte into the new
folder, so the new folder is the whole set to install.
"""

from __future__ import annotations

import argparse
import json
import math
import re
import shutil
import sys
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from switch_save_boss import (  # noqa: E402
    CRLF,
    RUN_SCHEMA_VERSION,
    SwitchError,
    _member_span,
    _replace,
    modifier_weights,
    refuse_live_paths,
)

#: `UCataclysmCharacterSave::SchemaVersionNow` in game/Source/Cataclysm/Save/CataclysmSaveRecords.h. A test pins it.
CHARACTER_SCHEMA_VERSION = 19

#: `FCataclysmItem::MaxGearLevel` in game/Source/Cataclysm/Items/CataclysmItem.h. A test pins it.
MAX_GEAR_LEVEL = 10

#: `UCataclysmRoster::QuestObjectivesFor`, the full count for each Cataclysm faced alone. A test pins them.
FULL_QUEST_COUNTS = {
    "Demonic": 10, "Death": 5, "War": 10, "Pestilence": 5,
    "Famine": 5, "Celestial": 10, "Chaos": 8, "Void": 5,
}

#: `UCataclysmSurgeScheduler::NeverResolveDays` and `FCataclysmDungeon::ArenaScoredAsFloors`. A test pins both.
NEVER_RESOLVE_DAYS = 1000000000
ARENA_SCORED_AS_FLOORS = 125

#: The members of a saved dungeon and a saved timer, in the game's order. A save holding any other set is refused.
DUNGEON_KEYS = (
    "DungeonId", "Type", "SubType", "Cataclysm", "Arenas", "CityId", "CityTier", "Floors", "UpgradeFloors",
    "HollowFrom", "HollowFloorsFinished", "HollowLastFloorThatCostAStack", "ResolveDays", "WalkDays",
    "Bosses", "DefenceDamage", "PopulationDamage", "SpawnedDay", "ArrivedDay", "CitiesFallenBefore", "Modifiers", "ModifierScore", "bBonus",
)
TIMER_KEYS = ("DungeonId", "Floors", "DaysUntilResolve", "ResolveDays", "TimesResolved")

ITEM_LISTS = ("WornGear", "CarriedSlots", "PrivateStash")
GEAR_LINE = re.compile(r'^(\t+)"GearLevel": (-?\d+)(,?)$')


@dataclass
class Prepared:
    """What one preparation changed, for the report."""

    gear: list[tuple[str, int, str, int, int]] = field(default_factory=list)  # list, index, base, old, new
    empty_slots: int = 0
    run_id: str = ""
    day: int = 0
    old_active: list[str] = field(default_factory=list)
    new_active: list[str] = field(default_factory=list)
    old_quests: dict = field(default_factory=dict)
    new_quests: dict = field(default_factory=dict)
    old_quest_total: int = 0
    new_quest_total: int = 0
    old_next_id: int = 0
    new_next_id: int = 0
    bosses: list[dict] = field(default_factory=list)
    standing: dict = field(default_factory=dict)
    copied: list[str] = field(default_factory=list)


def _check_layout(text: str, what: str) -> None:
    if text.startswith("﻿"):
        raise SwitchError(f"the {what} starts with a byte-order mark, which the game does not write")
    if "\n" in text.replace(CRLF, ""):
        raise SwitchError(f"the {what} has a line ending that is not CRLF")


def _items(data: dict) -> list[tuple[str, int, dict]]:
    """Every item record in the character's three lists, with where it is. An empty slot is included."""
    found = []
    for name in ITEM_LISTS:
        entries = data.get(name)
        if not isinstance(entries, list):
            raise SwitchError(f"the character save has no {name} list")
        for index, entry in enumerate(entries):
            item = entry.get("Item") if isinstance(entry, dict) and "Item" in entry else entry
            if not isinstance(item, dict) or "GearLevel" not in item or "base" not in item:
                raise SwitchError(f"{name}[{index}] is not an item record this tool knows")
            found.append((name, index, item))
    return found


def _gear_levels_in_order(node: object, out: list[dict]) -> None:
    """Every object holding a `GearLevel` member, in the order its line appears in the file."""
    if isinstance(node, dict):
        if "GearLevel" in node:
            out.append(node)
        for value in node.values():
            _gear_levels_in_order(value, out)
    elif isinstance(node, list):
        for value in node:
            _gear_levels_in_order(value, out)


def raise_gear_text(text: str, tier: int, report: Prepared | None = None) -> str:
    """The character save `text` with every item one level up. Raises SwitchError on refusal."""
    report = Prepared() if report is None else report
    _check_layout(text, "character save")
    data = json.loads(text)
    if data.get("SchemaVersion") != CHARACTER_SCHEMA_VERSION:
        raise SwitchError(f"character schema version {data.get('SchemaVersion')}, not {CHARACTER_SCHEMA_VERSION}")
    if data.get("DifficultyTier") != tier:
        raise SwitchError(f"the character is tier {data.get('DifficultyTier')}, not {tier}")

    targets = {}
    for name, index, item in _items(data):
        if item["base"] == "None":
            report.empty_slots += 1
            continue
        old = item["GearLevel"]
        if old + 1 > MAX_GEAR_LEVEL:
            raise SwitchError(f"{name}[{index}] {item['base']} is +{old}; +{old + 1} is past the most, {MAX_GEAR_LEVEL}")
        targets[id(item)] = (name, index, item["base"], old)
    if not targets:
        raise SwitchError("the character holds no item to raise")

    holders: list[dict] = []
    _gear_levels_in_order(data, holders)
    lines = text.split(CRLF)
    gear_lines = [i for i, line in enumerate(lines) if GEAR_LINE.match(line)]
    if len(gear_lines) != len(holders):
        raise SwitchError(f"{len(gear_lines)} GearLevel lines but {len(holders)} GearLevel members; nothing written")
    for line_index, holder in zip(gear_lines, holders, strict=True):
        if id(holder) not in targets:
            continue
        indent, value, comma = GEAR_LINE.match(lines[line_index]).groups()
        name, index, base, old = targets[id(holder)]
        if int(value) != old:
            raise SwitchError(f"line {line_index + 1} says {value}, the record says {old}; nothing written")
        lines[line_index] = f'{indent}"GearLevel": {old + 1}{comma}'
        report.gear.append((name, index, base, old, old + 1))
    out = CRLF.join(lines)

    expected = json.loads(text)
    for _name, _index, item in _items(expected):
        if item["base"] != "None":
            item["GearLevel"] += 1
    if json.loads(out) != expected:
        raise SwitchError("the edited character save does not parse to the expected one; nothing written")
    return out


def _append(lines: list[str], key: str, records: list[dict]) -> None:
    """Append `records` to the top-level array `key`, each laid out as the game lays an array's object."""
    span = _member_span(lines, 0, len(lines), "\t", key)
    if span is None:
        raise SwitchError(f"the run save has no {key}")
    first, last = span
    if last == first or lines[last - 1] != "\t\t}":
        raise SwitchError(f"{key} is empty or does not end in an object; this tool appends to a list that has one")
    new = []
    for record in records:
        new += ["\t\t" + line for line in json.dumps(record, indent="\t").split("\n")]
        new[-1] += ","
    new[-1] = new[-1][:-1]
    lines[last - 1] += ","
    lines[last:last] = new


def quest_count(cataclysm: str, faced: int) -> int:
    """`UCataclysmRoster::QuestObjectivesNeededFor`: the full count over the square root of how many are faced."""
    return math.ceil(FULL_QUEST_COUNTS[cataclysm] / math.sqrt(max(1, min(faced, len(FULL_QUEST_COUNTS)))))


def open_bosses_text(text: str, tier: int, bosses: list[str], modifiers: dict[str, list[str]],
                     weights: dict[str, tuple[str, float]] | None = None, report: Prepared | None = None) -> str:
    """The run save `text` facing `bosses`, each with its boss dungeon open. Raises SwitchError on refusal."""
    report = Prepared() if report is None else report
    _check_layout(text, "run save")
    data = json.loads(text)
    if data.get("SchemaVersion") != RUN_SCHEMA_VERSION:
        raise SwitchError(f"run schema version {data.get('SchemaVersion')}, not {RUN_SCHEMA_VERSION}")
    if data.get("DifficultyTier") != tier:
        raise SwitchError(f"the run is tier {data.get('DifficultyTier')}, not {tier}")
    if len(bosses) != tier:
        raise SwitchError(f"a tier {tier} run faces {tier} Cataclysms; {len(bosses)} were named")
    if len(set(bosses)) != len(bosses) or any(b not in FULL_QUEST_COUNTS for b in bosses):
        raise SwitchError(f"{bosses} is not a list of different Cataclysms")
    if set(modifiers) != set(bosses):
        raise SwitchError(f"modifiers were named for {sorted(modifiers)}, the bosses are {sorted(bosses)}")
    if set(data.get("StoppedCataclysms") or []) & set(bosses):
        raise SwitchError(f"the run has already stopped {data['StoppedCataclysms']}")
    if data.get("bCataclysmDungeonOpened") or any(d.get("Type") == "Cataclysm" for d in data.get("Dungeons", [])):
        raise SwitchError("the run already holds a boss dungeon; this opens them on a run that has none")
    if data.get("CurrentDungeonId", -1) != -1:
        raise SwitchError(f"the run was saved inside dungeon {data['CurrentDungeonId']}; save it outside one")
    for record in data.get("Dungeons", []):
        if tuple(record) != DUNGEON_KEYS:
            raise SwitchError(f"dungeon {record.get('DungeonId')} holds members {list(record)}, not the known set")
    for record in data.get("DungeonTimers", []):
        if tuple(record) != TIMER_KEYS:
            raise SwitchError(f"timer {record.get('DungeonId')} holds members {list(record)}, not the known set")

    weights = modifier_weights() if weights is None else weights
    for boss in bosses:
        rows = modifiers[boss]
        if len(rows) != tier:
            raise SwitchError(f"a tier {tier} dungeon carries {tier} modifiers; {boss} was given {len(rows)}")
        for row in rows:
            if row not in weights:
                raise SwitchError(f"{row} is not a row of DungeonModifiers.csv")
            if weights[row][0] != boss:
                raise SwitchError(f"{row} is a {weights[row][0]} row, not a {boss} one")

    day = data["Day"]
    next_id = data["NextDungeonId"]
    quests = {boss: quest_count(boss, len(bosses)) for boss in bosses}
    dungeons, timers = [], []
    for offset, boss in enumerate(bosses):
        score = sum(weights[row][1] for row in modifiers[boss])
        dungeons.append({
            "DungeonId": next_id + offset, "Type": "Cataclysm", "SubType": "None", "Cataclysm": boss,
            "Arenas": [boss], "CityId": -1, "CityTier": "Pillar", "Floors": ARENA_SCORED_AS_FLOORS,
            "UpgradeFloors": 0, "HollowFrom": 0, "HollowFloorsFinished": 0,
            "HollowLastFloorThatCostAStack": 0, "ResolveDays": NEVER_RESOLVE_DAYS, "WalkDays": 1, "Bosses": 1,
            "DefenceDamage": 0, "PopulationDamage": 0, "SpawnedDay": day, "ArrivedDay": -1,
            "CitiesFallenBefore": 0, "Modifiers": list(modifiers[boss]),
            "ModifierScore": int(score) if float(score).is_integer() else score, "bBonus": False,
        })
        timers.append({"DungeonId": next_id + offset, "Floors": ARENA_SCORED_AS_FLOORS,
                       "DaysUntilResolve": NEVER_RESOLVE_DAYS, "ResolveDays": NEVER_RESOLVE_DAYS, "TimesResolved": 0})
    top = {
        "ActiveCataclysms": list(bosses),
        "QuestObjectivesByCataclysm": quests,
        "QuestObjectives": sum(quests.values()),
        "NextDungeonId": next_id + len(bosses),
        "bCataclysmDungeonOpened": True,
        "CataclysmDungeonOpenedDay": day,
        "CataclysmDungeonBaseFloors": ARENA_SCORED_AS_FLOORS,
    }

    lines = text.split(CRLF)
    _append(lines, "Dungeons", dungeons)
    _append(lines, "DungeonTimers", timers)
    for key, value in top.items():
        _replace(lines, 0, len(lines), "\t", key, value)
    out = CRLF.join(lines)

    expected = json.loads(text)
    expected["Dungeons"] += dungeons
    expected["DungeonTimers"] += timers
    expected.update(top)
    if json.loads(out) != expected:
        raise SwitchError("the edited run save does not parse to the expected run; nothing written")

    report.run_id, report.day = data["RunId"], day
    report.old_active, report.new_active = list(data["ActiveCataclysms"]), list(bosses)
    report.old_quests, report.new_quests = dict(data.get("QuestObjectivesByCataclysm") or {}), quests
    report.old_quest_total, report.new_quest_total = data.get("QuestObjectives", 0), top["QuestObjectives"]
    report.old_next_id, report.new_next_id = next_id, top["NextDungeonId"]
    report.bosses = dungeons
    standing: dict[str, int] = {}
    for record in data["Dungeons"]:
        label = f"{record['Type']} {record['Cataclysm']}"
        standing[label] = standing.get(label, 0) + 1
    report.standing = standing
    return out


def prepare_folder(source: Path, target: Path, character: str, tier: int, bosses: list[str],
                   modifiers: dict[str, list[str]]) -> Prepared:
    """Write `target`: every file of `source`, the character's two saves prepared. Refuses live folders."""
    refuse_live_paths(source, target)
    if target.exists():
        raise SwitchError(f"{target} already exists; this never writes over a folder")
    character_path = source / f"Character_{character}.sav"
    if not character_path.is_file():
        raise SwitchError(f"{character_path} is not a file")
    character_raw = character_path.read_bytes()
    run_id = json.loads(character_raw.decode("utf-8")).get("CurrentRunId")
    run_path = source / f"Run_{run_id}.sav"
    if not run_id or not run_path.is_file():
        raise SwitchError(f"the character names run {run_id!r} and {run_path} is not a file")
    run_raw = run_path.read_bytes()
    if json.loads(run_raw.decode("utf-8")).get("RunId") != run_id:
        raise SwitchError(f"{run_path} names another RunId")

    report = Prepared()
    character_out = raise_gear_text(character_raw.decode("utf-8"), tier, report)
    run_out = open_bosses_text(run_raw.decode("utf-8"), tier, bosses, modifiers, report=report)

    others = sorted(p for p in source.iterdir() if p.is_file() and p not in (character_path, run_path))
    target.mkdir(parents=True)
    (target / character_path.name).write_bytes(character_out.encode("utf-8"))
    (target / run_path.name).write_bytes(run_out.encode("utf-8"))
    for path in others:
        shutil.copyfile(path, target / path.name)
        if (target / path.name).read_bytes() != path.read_bytes():
            raise SwitchError(f"{path.name} did not copy byte for byte")
        report.copied.append(path.name)
    for path, text in ((character_path, character_out), (run_path, run_out)):
        if (target / path.name).read_bytes() != text.encode("utf-8"):
            raise SwitchError(f"{target / path.name} did not read back as written")
    if character_path.read_bytes() != character_raw or run_path.read_bytes() != run_raw:
        raise SwitchError("a source file changed while it was read")
    return report


def _modifier_argument(values: list[str]) -> dict[str, list[str]]:
    out: dict[str, list[str]] = {}
    for value in values:
        boss, _, rows = value.partition("=")
        if not rows or boss in out:
            raise SwitchError(f"--modifiers {value!r}: give each Cataclysm once, as War=Row_A,Row_B")
        out[boss] = [r for r in rows.split(",") if r]
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("source", type=Path, help="a folder of COPIED saves, never the live one")
    parser.add_argument("target", type=Path, help="the new folder to write; must not exist")
    parser.add_argument("--character", required=True, help="the character's id, as in Character_<id>.sav")
    parser.add_argument("--tier", type=int, required=True, help="the tier the character and run must already be")
    parser.add_argument("--bosses", required=True, help="the Cataclysms to face, in order, e.g. War,Death")
    parser.add_argument("--modifiers", action="append", default=[], help="Cataclysm=Row_A,Row_B, once per boss")
    args = parser.parse_args(argv)
    try:
        r = prepare_folder(args.source, args.target, args.character, args.tier,
                           [b for b in args.bosses.split(",") if b], _modifier_argument(args.modifiers))
    except SwitchError as error:
        print(f"REFUSED: {error}", file=sys.stderr)
        return 1
    print(f"wrote {args.target}")
    print(f"  character {args.character}: {len(r.gear)} items one level up, {r.empty_slots} empty slots left")
    for name, index, base, old, new in r.gear:
        print(f"    {name}[{index}] {base}: +{old} -> +{new}")
    print(f"  run {r.run_id} (day {r.day}): ActiveCataclysms {r.old_active} -> {r.new_active}")
    print(f"    QuestObjectivesByCataclysm {r.old_quests} -> {r.new_quests}; "
          f"QuestObjectives {r.old_quest_total} -> {r.new_quest_total}")
    print(f"    NextDungeonId {r.old_next_id} -> {r.new_next_id}")
    for d in r.bosses:
        print(f"    boss dungeon {d['DungeonId']}: {d['Cataclysm']}, arenas {d['Arenas']}, "
              f"modifiers {d['Modifiers']} (score {d['ModifierScore']})")
    print(f"    dungeons left as they were: {r.standing}")
    print(f"  copied unchanged: {', '.join(r.copied)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
