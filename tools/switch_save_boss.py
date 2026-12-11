"""Turn a COPY of a run save whose Cataclysm boss dungeon is open into the same run facing another Cataclysm's boss.

Usage:
    python tools/switch_save_boss.py <copy of Run_*.sav> <new file> --to Death \
        --modifiers Death_Grave_Tide,Death_Soul_Chains

WHY IT EXISTS. The project owner asked, on 2026-12-11, to fight the Death Cataclysm's boss on the run saved for the
Psyker fight (backup `.claude/save-backups/2026-12-05-before-boss-fight`). The game has no console command for it.
The coordinating session ruled the shape the same day: a run facing only the new Cataclysm, not one facing both.

WHAT DECIDES THE BOSS. `ACataclysmDungeonGameMode::CataclysmTheBossBelongsTo` reads the boss dungeon's `Arenas`,
floor N being arena N, and `CataclysmBossClassFor` maps the Cataclysm to a class (Death: the Grave Gatekeeper).
A saved boss dungeon with no `Arenas` is given `ActiveCataclysms` when it loads (`FCataclysmSaveApply::RunInto`).

WHAT ELSE HAS TO MOVE WITH IT. A boss dungeon's clear stops only the arenas' Cataclysms that are still active, and the
run is won when none is left (`UCataclysmEmpireRun`, `CataclysmsTheClearStops`). So the arena alone would let the
player beat the new boss and win nothing. This rewrites, and nothing else:

- the boss dungeon's `Cataclysm` and `Arenas`, to the new Cataclysm;
- its `Modifiers`, to the rows given, and its `ModifierScore`, to their summed `Weight` in
  `game/Data/DungeonModifiers.csv`, as `UCataclysmDungeonModifierRules::DangerOf` sums them;
- `ActiveCataclysms`, to the new Cataclysm alone;
- `QuestObjectivesByCataclysm`, to the new Cataclysm holding the count the old one held, so it counts as complete
  and, the boss dungeon already naming it, no second boss dungeon opens (`HasHadItsBoss`).

Every other standing dungeon keeps its old Cataclysm and its modifiers. That is stated, not overlooked.

IT EDITS LINES, NOT A RE-WRITTEN DOCUMENT. The game writes floats such as `16.110799789428711`, which Python's `json`
would write back as `16.11079978942871`; parsing and dumping the file would change bytes nobody asked to change. So
the members above are replaced line by line, in the game's own layout (tabs, CRLF, no byte-order mark), and the
result is parsed and compared with the original parsed and edited in memory. Any difference refuses the write.

IT NEVER TOUCHES A LIVE SAVE. A path through a folder named `SaveGames` or `Packaged` is refused, either way round,
and so is an output that already exists. Putting the new file in the game's folder is a separate step, taken with the
game closed and the live folder backed up first.
"""

from __future__ import annotations

import argparse
import csv
import json
import sys
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MODIFIER_TABLE = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"

#: `UCataclysmRunSave::SchemaVersionNow` in game/Source/Cataclysm/Save/CataclysmSaveRecords.h. The game refuses a
#: run save of any other version whole, so a file of another version is refused here too. A test pins the two.
RUN_SCHEMA_VERSION = 23

#: The folder names a path may not pass through: the editor's and the packaged game's save folders.
FORBIDDEN_FOLDERS = ("savegames", "packaged")

CRLF = "\r\n"


class SwitchError(Exception):
    """Why the switch was refused. Nothing has been written when this is raised."""


@dataclass(frozen=True)
class Switch:
    """What one switch changed, for the report."""

    dungeon_id: int
    old_cataclysm: str
    new_cataclysm: str
    old_modifiers: tuple[str, ...]
    new_modifiers: tuple[str, ...]
    old_score: float
    new_score: float
    quests: int
    other_dungeons: int


def refuse_live_paths(*paths: Path) -> None:
    """Refuse any path that runs through a live save folder."""
    for path in paths:
        parts = [part.lower() for part in path.resolve().parts]
        for folder in FORBIDDEN_FOLDERS:
            if folder in parts:
                raise SwitchError(f"{path} runs through a folder named {folder!r}; this edits copies only")


def modifier_weights(table: Path = MODIFIER_TABLE) -> dict[str, tuple[str, float]]:
    """Every dungeon modifier row: its key, its Cataclysm and its weight."""
    with table.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: (row["CataclysmType"], float(row["Weight"])) for row in csv.DictReader(handle)}


def _render(key: str, value: object, indent: str) -> list[str]:
    """A member as the game lays it out, nested members one tab deeper.

    The game opens an array on the key's line (`"key": [`) and an object on the next line, at the key's indent
    (`"key":` then `{`). Counted in the Psyker run's save, 2026-12-11: 31 arrays opened on the key's line, 71 empty
    arrays written `[]`, and 9 objects, every one opened on the next line.
    """
    lines = json.dumps(value, indent="\t").split("\n")
    if isinstance(value, dict) and value:
        return [f'{indent}"{key}":'] + [indent + line for line in lines]
    lines[0] = f'{indent}"{key}": {lines[0]}'
    return [lines[0]] + [indent + line for line in lines[1:]]


def _number(value: float) -> int | float:
    return int(value) if float(value).is_integer() else value


def _member_span(lines: list[str], start: int, end: int, indent: str, key: str) -> tuple[int, int] | None:
    """The lines [first, last] holding the member `key` at exactly `indent`, between `start` and `end`."""
    head = f'{indent}"{key}": '
    alone = f'{indent}"{key}":'
    found = [i for i in range(start, end) if lines[i].startswith(head) or lines[i] == alone]
    if not found:
        return None
    if len(found) > 1:
        raise SwitchError(f"{key!r} appears {len(found)} times at one level")
    first = found[0]
    opening, opened = lines[first][len(head):].rstrip(","), first
    if lines[first] == alone:
        # AN OBJECT, opened on the next line at the key's indent.
        if first + 1 >= end or lines[first + 1] not in (indent + "{", indent + "["):
            raise SwitchError(f"{key!r} has nothing the game would write after it")
        opening, opened = lines[first + 1][len(indent):], first + 1
    if opening in ("[", "{"):
        closing = indent + ("]" if opening == "[" else "}")
        for last in range(opened + 1, end):
            if lines[last].rstrip(",") == closing:
                return first, last
        raise SwitchError(f"{key!r} opens and never closes")
    return first, first


def _replace(lines: list[str], start: int, end: int, indent: str, key: str, value: object,
             after: str | None = None) -> int:
    """Replace the member, or insert it after `after` when it is absent. Returns the change in line count."""
    span = _member_span(lines, start, end, indent, key)
    if span is None:
        if after is None:
            raise SwitchError(f"{key!r} is not in the file")
        anchor = _member_span(lines, start, end, indent, after)
        if anchor is None:
            raise SwitchError(f"neither {key!r} nor {after!r} is in the file")
        new = _render(key, value, indent)
        new[-1] += ","
        lines[anchor[1] + 1:anchor[1] + 1] = new
        return len(new)
    first, last = span
    comma = "," if lines[last].endswith(",") else ""
    new = _render(key, value, indent)
    new[-1] += comma
    lines[first:last + 1] = new
    return len(new) - (last - first + 1)


def _boss_dungeon_span(lines: list[str], dungeon_id: int) -> tuple[int, int]:
    """The lines of the boss dungeon's object inside the top-level `Dungeons` array."""
    span = _member_span(lines, 0, len(lines), "\t", "Dungeons")
    if span is None:
        raise SwitchError("the file has no Dungeons")
    marker = f'\t\t\t"DungeonId": {dungeon_id},'
    hits = [i for i in range(span[0], span[1]) if lines[i] == marker]
    if len(hits) != 1:
        raise SwitchError(f"dungeon {dungeon_id} is named {len(hits)} times in Dungeons")
    first = max(i for i in range(span[0], hits[0]) if lines[i] == "\t\t{")
    last = min(i for i in range(hits[0], span[1] + 1) if lines[i].rstrip(",") == "\t\t}")
    return first, last


def switch_text(text: str, to: str, modifiers: list[str],
                weights: dict[str, tuple[str, float]] | None = None) -> tuple[str, Switch]:
    """The run save `text` facing `to`'s boss with `modifiers`, and what changed. Raises SwitchError on refusal."""
    if text.startswith("﻿"):
        raise SwitchError("the file starts with a byte-order mark, which the game does not write")
    if "\n" in text.replace(CRLF, ""):
        raise SwitchError("the file has a line ending that is not CRLF")
    data = json.loads(text)
    if data.get("SchemaVersion") != RUN_SCHEMA_VERSION:
        raise SwitchError(f"schema version {data.get('SchemaVersion')}, not {RUN_SCHEMA_VERSION}")

    active = data.get("ActiveCataclysms") or []
    if len(active) != 1:
        raise SwitchError(f"the run faces {active}; this switches a run facing exactly one Cataclysm")
    old = active[0]
    if old == to:
        raise SwitchError(f"the run already faces {to}")
    bosses = [d for d in data.get("Dungeons", []) if d.get("Type") == "Cataclysm"]
    if len(bosses) != 1:
        raise SwitchError(f"the run holds {len(bosses)} Cataclysm boss dungeons; this needs exactly one, open")
    boss = bosses[0]
    if boss.get("Arenas") not in (None, [], [old]):
        raise SwitchError(f"the boss dungeon's arenas are {boss['Arenas']}, not {old}'s alone")

    weights = modifier_weights() if weights is None else weights
    if not modifiers:
        raise SwitchError("name the modifier rows the boss dungeon carries")
    for row in modifiers:
        if row not in weights:
            raise SwitchError(f"{row} is not a row of DungeonModifiers.csv")
        if weights[row][0] != to:
            raise SwitchError(f"{row} is a {weights[row][0]} row, not a {to} one")
    score = _number(sum(weights[row][1] for row in modifiers))
    quests = (data.get("QuestObjectivesByCataclysm") or {}).get(old, 0)

    lines = text.split(CRLF)
    first, last = _boss_dungeon_span(lines, boss["DungeonId"])
    inner = "\t\t\t"
    last += _replace(lines, first, last, inner, "Cataclysm", to)
    last += _replace(lines, first, last, inner, "Arenas", [to], after="Cataclysm")
    last += _replace(lines, first, last, inner, "Modifiers", list(modifiers))
    last += _replace(lines, first, last, inner, "ModifierScore", score)
    _replace(lines, 0, len(lines), "\t", "ActiveCataclysms", [to])
    _replace(lines, 0, len(lines), "\t", "QuestObjectivesByCataclysm", {to: quests})
    out = CRLF.join(lines)

    expected = json.loads(text)
    edited = next(d for d in expected["Dungeons"] if d.get("Type") == "Cataclysm")
    edited.update(Cataclysm=to, Arenas=[to], Modifiers=list(modifiers), ModifierScore=score)
    expected["ActiveCataclysms"] = [to]
    expected["QuestObjectivesByCataclysm"] = {to: quests}
    if json.loads(out) != expected:
        raise SwitchError("the edited file does not parse to the expected run; nothing written")

    return out, Switch(
        dungeon_id=boss["DungeonId"], old_cataclysm=old, new_cataclysm=to,
        old_modifiers=tuple(boss.get("Modifiers") or ()), new_modifiers=tuple(modifiers),
        old_score=boss.get("ModifierScore", 0), new_score=score, quests=quests,
        other_dungeons=len(data.get("Dungeons", [])) - 1)


def switch_file(source: Path, target: Path, to: str, modifiers: list[str]) -> Switch:
    """Write `target`, the copy `source` switched. Refuses live folders and an existing target."""
    refuse_live_paths(source, target)
    if target.exists():
        raise SwitchError(f"{target} already exists; this never writes over a file")
    raw = source.read_bytes()
    out, switch = switch_text(raw.decode("utf-8"), to, modifiers)
    target.write_bytes(out.encode("utf-8"))
    if json.loads(target.read_bytes().decode("utf-8")) != json.loads(out):
        raise SwitchError(f"{target} did not read back as written")
    if source.read_bytes() != raw:
        raise SwitchError(f"{source} changed while it was read")
    return switch


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("source", type=Path, help="a COPY of a Run_*.sav, never the live one")
    parser.add_argument("target", type=Path, help="the new file to write; must not exist")
    parser.add_argument("--to", required=True, help="the Cataclysm whose boss the run will face, e.g. Death")
    parser.add_argument("--modifiers", required=True, help="the boss dungeon's modifier rows, comma separated")
    args = parser.parse_args(argv)
    try:
        s = switch_file(args.source, args.target, args.to, [m for m in args.modifiers.split(",") if m])
    except SwitchError as error:
        print(f"REFUSED: {error}", file=sys.stderr)
        return 1
    print(f"wrote {args.target}")
    print(f"  boss dungeon {s.dungeon_id}: {s.old_cataclysm} -> {s.new_cataclysm}, arenas [{s.new_cataclysm}]")
    print(f"  modifiers {list(s.old_modifiers)} (score {s.old_score}) -> {list(s.new_modifiers)} (score {s.new_score})")
    print(f"  ActiveCataclysms [{s.new_cataclysm}]; QuestObjectivesByCataclysm {{{s.new_cataclysm}: {s.quests}}}")
    print(f"  the {s.other_dungeons} other dungeons are unchanged, still {s.old_cataclysm}'s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
