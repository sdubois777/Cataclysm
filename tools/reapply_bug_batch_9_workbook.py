"""Two corrections in the design workbook, bug batch 9, 2026-12-23. `docs/DECISIONS.md` has the entry.

    python tools/reapply_bug_batch_9_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_9_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so whichever workbook development holds when
the branch lands, this is run on it and redoes these cells and nothing else.

WHAT IT WRITES:

- WEAPON SKILLS, the auras whose description still said "Drains mana per second while active.": it becomes the sentence
  the other auras say. Four did; Undertow already said it when this was written.
  No aura has drained mana since 2026-11-27.
- THREE IMMUNITIES, "Enchantment Effects" and "Passive Effects": 100 `crowd_control_resistance` becomes 1
  `immune_to_crowd_control`, as the Ravager's, the Necromancer's and the Bulwark's rows are. The drawback "CC effects applied
  to you last 40%-70% longer" is -40 to -70 of the first stat, so it left them 30 to 60, which stops nothing.

Rows are found by name, never by position. It refuses a cell that holds neither the old nor the new, reads the file back
and refuses if any other cell changed. Run on a workbook that already holds the edit, it finds nothing to write.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from reapply_skill_damage_workbook import refuse_what_a_save_would_lose, snapshot  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

DRAINS = "Drains mana per second while active."
RESERVES = "Reserves part of your maximum mana while active."
AURAS = ("Exposing Light", "Miasma", "Undertow", "Unreason", "Gnawing Want")

RESISTS, IMMUNE = ("crowd_control_resistance", 100), ("immune_to_crowd_control", 1)

#: (sheet, the name column, the row's name, the value columns)
IMMUNITIES = (
    ("Enchantment Effects", "Enchantment", "Positive_While_below_30_HP_you_are_immune_to_crowd_contr",
     ("Value Low", "Value High")),
    ("Enchantment Effects", "Enchantment", "Positive_Demon_King_s_Regalia_6_Piece_Bonus_When_your",
     ("Value Low", "Value High")),
    ("Passive Effects", "Node", "SoulCollector_capstone_200", ("Value Per Point",)),
)


class ApplyError(RuntimeError):
    """The workbook does not hold what this expects."""


def plan(book) -> dict[tuple[str, int, int], object]:
    """Every cell to write, by sheet, row and column, with its new value."""
    refuse_what_a_save_would_lose(book)
    writes: dict[tuple[str, int, int], object] = {}

    def columns(sheet) -> dict[str, int]:
        return {cell.value: cell.column for cell in sheet[1] if cell.value is not None}

    skills = book["Weapon Skills"]
    at = columns(skills)
    for aura in AURAS:
        rows = [row for row in range(2, skills.max_row + 1) if skills.cell(row, at["Skill Name"]).value == aura]
        if len(rows) != 1:
            raise ApplyError(f"{aura} is on {len(rows)} rows of Weapon Skills")
        text = skills.cell(rows[0], at["Skill Description"]).value
        if text.count(DRAINS) == 1:
            writes["Weapon Skills", rows[0], at["Skill Description"]] = text.replace(DRAINS, RESERVES)
        elif RESERVES not in text:
            raise ApplyError(f"{aura} says neither sentence: {text}")

    for name, key, wanted, values in IMMUNITIES:
        sheet = book[name]
        at = columns(sheet)
        found = 0
        for row in range(2, sheet.max_row + 1):
            stat = sheet.cell(row, at["Stat"]).value
            if sheet.cell(row, at[key]).value != wanted or stat not in (RESISTS[0], IMMUNE[0]):
                continue
            found += 1
            if stat == IMMUNE[0]:
                continue
            writes[name, row, at["Stat"]] = IMMUNE[0]
            for column in values:
                held = sheet.cell(row, at[column]).value
                if held is None and column == "Value High":
                    continue
                if held != RESISTS[1]:
                    raise ApplyError(f"{wanted} holds {held} under {column}, not {RESISTS[1]}")
                writes[name, row, at[column]] = IMMUNE[1]
        if found != 1:
            raise ApplyError(f"{wanted} has {found} rows of either stat on {name}")
    return writes


def apply(path: pathlib.Path) -> dict[tuple[str, int, int], object]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    writes = plan(book)
    if not writes:
        return writes
    for (sheet, row, column), value in writes.items():
        book[sheet].cell(row, column).value = value
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {key for key in before.keys() | after.keys() if before.get(key) != after.get(key)}
    if changed != set(writes):
        raise ApplyError(f"the save changed {sorted(changed - set(writes))} and missed {sorted(set(writes) - changed)}")
    return writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true")
    args = parser.parse_args(argv)
    if args.check:
        writes = plan(openpyxl.load_workbook(args.workbook))
    else:
        writes = apply(args.workbook)
    for (sheet, row, column), value in writes.items():
        print(f"{sheet}, row {row}, column {column}: {str(value)[-60:]}")
    print(f"{len(writes)} cells {'would change' if args.check else 'written'}")
    if writes and not args.check and not args.no_generate:
        subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=True)
    return 1 if args.check and writes else 0


if __name__ == "__main__":
    raise SystemExit(main())
