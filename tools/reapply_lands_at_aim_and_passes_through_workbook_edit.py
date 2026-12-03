"""Re-apply the 2026-12-02 rulings on where a shot ends and what a charge passes, to the rows no other script owns.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge,
so a branch records its edit to it as a script run on whichever workbook
development holds when the branch lands. This one is
`fix/flat-projectiles-fly-full-range`'s, for the five rows no other script
writes. The branch's other four rows are written by the scripts that own them,
each with its cell before the ruling kept as that script's own earlier value:
Sundering Throw and Grapple by `tools/reapply_war_skills_workbook.py`, Nightshade
and Severing Rush by `tools/reapply_death_skills_workbook.py`.

THE RULINGS, 2026-12-02:

- THE OWNER, on "Armor piercing bolt seems to have an incredibly short range":
  "Every straight-flying player projectile flies its full range in the aimed
  direction, piercing ones included ... Lobbed shots, traps and placed areas
  still land at the cursor." The coordinating session ruled the rows whose
  sentences send them to a point placed areas, through a row key,
  `LandsAtAim=1`. Here: Dark Star ("at a point up to 12 meters away"), Bile Flask
  ("at a point up to 12 meters away") and Blood Pyre ("at a target location").
- THE COORDINATING SESSION, on the owner's "Grapple doesn't let you move past
  enemies, you just get stuck on the first one you hit": a charge whose sentence
  goes through every enemy, or arrives at its point, passes through enemy bodies
  (`PassesThroughEnemies=1`). Here: Retch Rush ("barrelling through every enemy
  in your path") and Reel ("Throw the whip to a point up to 12 meters away and
  haul yourself to it. Every enemy the line crosses is dragged along with you").

EACH CELL IS KEYED ON ITS ROW'S SKILL NAME, NEVER ON A ROW NUMBER, so rows
another branch added or moved do not matter. Two other branches write the
Weapon Skills sheet at the time of writing (the Saboteur work and the per-skill
costs); whichever lands later re-runs its script on the merged workbook.

IT REFUSES TO WRITE unless each cell holds either the value it had before the
edit or the value the edit gives it, and it verifies afterwards that no other
cell in the workbook changed.

    python tools/reapply_lands_at_aim_and_passes_through_workbook_edit.py            # apply, then regenerate
    python tools/reapply_lands_at_aim_and_passes_through_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports every cell
already set and writes nothing, which is its positive control.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

SHEET = "Weapon Skills"
KEY = "Skill Name"
PARAMS = "Shape Params"

#: (skill name, Shape Params before, Shape Params after)
EDITS = (
    ("Dark Star",
     "Range=12; Radius=4; Speed=1200; ForcedMovement=Pull; ForcedMovementDistance=3; Ailment=VoidSplinter",
     "Range=12; Radius=4; Speed=1200; LandsAtAim=1; ForcedMovement=Pull; ForcedMovementDistance=3; "
     "Ailment=VoidSplinter"),
    ("Bile Flask",
     "Range=12; Radius=3; Speed=1400; Ailment=Poison; GroundRadius=3; GroundDuration=6; GroundPercent=16.7",
     "Range=12; Radius=3; Speed=1400; LandsAtAim=1; Ailment=Poison; GroundRadius=3; GroundDuration=6; "
     "GroundPercent=16.7"),
    ("Blood Pyre",
     "Range=12; Radius=3; Speed=1400; Burn=1; GroundRadius=3; GroundDuration=8; GroundPercent=12.5; "
     "HealthCostPercent=8; OwnGroundRegenPercent=200",
     "Range=12; Radius=3; Speed=1400; LandsAtAim=1; Burn=1; GroundRadius=3; GroundDuration=8; GroundPercent=12.5; "
     "HealthCostPercent=8; OwnGroundRegenPercent=200"),
    ("Retch Rush",
     "Mode=Charge; Range=12; Radius=2; Knockback=2; Ailment=Poison; GroundRadius=2; GroundDuration=5; "
     "GroundPercent=20.0",
     "Mode=Charge; Range=12; Radius=2; Knockback=2; Ailment=Poison; GroundRadius=2; GroundDuration=5; "
     "GroundPercent=20.0; PassesThroughEnemies=1"),
    ("Reel",
     "Mode=Charge; Range=12; Radius=1.5; Burn=1; ForcedMovement=Drag",
     "Mode=Charge; Range=12; Radius=1.5; Burn=1; ForcedMovement=Drag; PassesThroughEnemies=1"),
)


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book, key: str):
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (KEY, PARAMS):
        if name not in header:
            sys.exit(f"{SHEET} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2) if row[header[KEY]].value == key]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one row with {KEY} {key!r}, found {len(rows)}; refusing")
    return rows[0][header[PARAMS]]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    to_write = []
    for key, old, new in EDITS:
        cell = find_cell(book, key)
        where = f"{SHEET}!{cell.coordinate} ({key}, {PARAMS})"
        if cell.value == new:
            print(f"already set   {where}")
        elif cell.value == old:
            print(f"to change     {where}: {old!r} -> {new!r}")
            to_write.append((cell, new))
        else:
            sys.exit(f"{where} holds {cell.value!r}, neither the value before this edit ({old!r}) nor after it "
                     f"({new!r}); refusing")

    if args.check or not to_write:
        print(f"{len(to_write)} of {len(EDITS)} cells to change; nothing written")
    else:
        for cell, new in to_write:
            cell.value = new
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        intended = {(c.parent.title, c.coordinate) for c, _ in to_write}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                     f"inspect the workbook")
        print(f"wrote {len(to_write)} cells, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
