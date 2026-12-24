"""The skill texts of bug batch 11, 2026-12-23. `docs/DECISIONS.md` has the entry.

    python tools/reapply_bug_batch_11_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_11_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so whichever workbook the joined branch holds,
this is run on it and redoes these cells and nothing else.

WHAT IT WRITES, all on WEAPON SKILLS, SKILL DESCRIPTION:

- Last Toll's ring is "12 meters around you" and no longer "12 meters wide": its Radius is 12.
- Six skills say how much Fervour each minion of theirs reserves. The figures are those of the Shape Params, and Death
  Rattle's husk and Soul Snare's wisp are those of Shallow Graves and Grave Mouth.
- Subjugate says a thrall reserves 30 Fervour, more for a rarer creature: 45, 60 or 90 by its rarity (2026-11-24).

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
SHEET = "Weapon Skills"

#: (the skill, the words before, the words after)
TEXTS = (
    ("Last Toll", "in a ring 12 meters wide.", "in a ring 12 meters around you."),
    ("Wailing Host", "Each lasts 6 seconds and reserves Fervour while it is out.",
     "Each lasts 6 seconds and reserves 3 Fervour while it is out."),
    ("Shallow Graves", "Each lasts 8 seconds and reserves Fervour while it stands.",
     "Each lasts 8 seconds and reserves 3 Fervour while it stands."),
    ("Death Rattle", "Each husk lasts 8 seconds and reserves Fervour while it stands.",
     "Each husk lasts 8 seconds and reserves 3 Fervour while it stands."),
    ("Summon Imp", "Each imp reserves Fervour while it is out.", "Each imp reserves 10 Fervour while it is out."),
    ("Grave Mouth", "Each wisp lasts until the grave closes and reserves Fervour while it is out.",
     "Each wisp lasts until the grave closes and reserves 2 Fervour while it is out."),
    ("Subjugate", "Holding a thrall reserves Fervour, so your army is only as large as your pool.",
     "Holding a thrall reserves 30 Fervour, more for a rarer creature, so your army is only as large as your pool."),
    ("Soul Snare", "hurls itself at the nearest enemy and fights for you for 4 seconds.",
     "hurls itself at the nearest enemy and fights for you for 4 seconds. Each wisp reserves 2 Fervour while it is out."),
)


class ApplyError(RuntimeError):
    """The workbook does not hold what this expects."""


def plan(book) -> dict[tuple[str, int, int], object]:
    """Every cell to write, by sheet, row and column, with its new value."""
    refuse_what_a_save_would_lose(book)
    skills = book[SHEET]
    at = {cell.value: cell.column for cell in skills[1] if cell.value is not None}
    writes: dict[tuple[str, int, int], object] = {}
    for name, old, new in TEXTS:
        rows = [row for row in range(2, skills.max_row + 1) if skills.cell(row, at["Skill Name"]).value == name]
        if len(rows) != 1:
            raise ApplyError(f"{name} is on {len(rows)} rows of {SHEET}")
        text = skills.cell(rows[0], at["Skill Description"]).value
        # THE NEW WORDS FIRST: Soul Snare's hold the old ones.
        if text.count(new) == 1:
            continue
        if text.count(old) != 1:
            raise ApplyError(f"{name} holds neither text: {text}")
        writes[SHEET, rows[0], at["Skill Description"]] = text.replace(old, new)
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
        print(f"{sheet}, row {row}, column {column}: ...{str(value)[-110:]}")
    print(f"{len(writes)} cells {'would change' if args.check else 'written'}")
    if writes and not args.check and not args.no_generate:
        subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=True)
    return 1 if args.check and writes else 0


if __name__ == "__main__":
    raise SystemExit(main())
