"""Bug batch 13 in the workbook, 2026-12-23: Unbroken's bonus falls while its holder moves (issue #1171), The Reaper
warns of each blow, and six movement skills do what their texts say. `docs/DECISIONS.md` has an entry for each.

    python tools/reapply_bug_batch_13_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_13_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so whichever workbook the joined branch holds,
this is run on it and redoes these cells and nothing else.

WHAT IT WRITES:

- WEAPON SKILLS, Unbroken's Skill Description and Shape Params: 12.5% more damage for each second its holder stands, to at
  most 50%, and 10% lost for each second they move. The words are the owner's.
- WEAPON SKILLS, Foul Wake's Shape Params: `Backward=1`, which Recoil Dash has, and `GroundAtStartOnly=1`: only the ground
  that was fled burns. Its words stay.
- WEAPON SKILLS, `MaxTargets=1` for Lunge and Emberhaul, whose words name the first enemy, and the mana cost that
  `tools/skill_costs.py` gives a move striking one enemy: 14 and 17, from 17 and 19.
- WEAPON SKILLS, `PassesThroughEnemies=1` for Nail Down and Cavalry Charge, which carry their enemy to the end of the run.
  Their words stay.
- WEAPON SKILLS, the words of Grapple, which name the strike on its way.
- DUNGEON MODIFIERS, the words of The Reaper: his scythe is raised over a marked half circle before each blow.
- WEAPON MESHES, how the crossbows, the shield and the spear lie in the hand, and the size of the Crossbow (issue #1131), chosen
  from the pictures of `tools/weapon_grip_pictures.py`. The Two-Handed Crossbow's size is
  `tools/reapply_bug_batch_14_workbook.py`'s.

Cells are found by what they hold, never by position. It refuses a cell that holds neither the old nor the new, reads the file
back and refuses if any other cell changed. Run on a workbook that already holds the edit, it finds nothing to write.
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

#: (the sheet, the column that names the row, the row, the column to write, the whole cell before, the whole cell after). A
#: cell this branch wrote twice names both cells it may hold before.
CELLS = (
    ("Weapon Skills", "Skill Name", "Unbroken", "Skill Description",
     "Plant yourself for 10 seconds. While you do not move you gain 5% more damage every second and cannot be staggered. "
     "The whole bonus is lost the instant you take a step.",
     "Plant yourself for 10 seconds. While you stand still you gain 12.5% more damage every second, up to 50%, and cannot be "
     "staggered. While you move, the bonus falls by 10% every second."),
    ("Weapon Skills", "Skill Name", "Unbroken", "Shape Params",
     "Duration=10; MoreDamagePer=5; ScalingSource=Second; Requires=Stationary; Immune=Displacement",
     "Duration=10; MoreDamagePer=12.5; ScalingSource=Second; MostMoreDamage=50; MovingLosesMoreDamage=10; "
     "Requires=Stationary; Immune=Displacement"),
    ("Weapon Skills", "Skill Name", "Foul Wake", "Shape Params",
     ("Mode=Blink; Range=8; Radius=3.5; Burn=1; GroundRadius=3.5; GroundDuration=6; GroundPercent=16.7; Effect=Shred",
      "Mode=Blink; Range=8; Radius=3.5; Burn=1; GroundRadius=3.5; GroundDuration=6; GroundPercent=16.7; Effect=Shred; "
      "Backward=1"),
     "Mode=Blink; Range=8; Radius=3.5; Burn=1; GroundRadius=3.5; GroundDuration=6; GroundPercent=16.7; "
     "GroundAtStartOnly=1; Effect=Shred; Backward=1"),
    ("Weapon Skills", "Skill Name", "Lunge", "Shape Params",
     "Mode=Charge; Range=8; Radius=1.5; Effect=Stun; StunSeconds=0.75",
     "Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; Effect=Stun; StunSeconds=0.75"),
    ("Weapon Skills", "Skill Name", "Lunge", "Mana Cost", 17, 14),
    ("Weapon Skills", "Skill Name", "Emberhaul", "Shape Params",
     "Mode=Charge; Range=12; Radius=1.5; Burn=1; GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0; Requires=Target; "
     "RefundsCooldown=Self",
     "Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Burn=1; GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0; "
     "Requires=Target; RefundsCooldown=Self"),
    ("Weapon Skills", "Skill Name", "Emberhaul", "Mana Cost", 19, 17),
    ("Weapon Skills", "Skill Name", "Nail Down", "Shape Params",
     "Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Burn=1; Requires=Target; ForcedMovement=Pin, Drag; "
     "ForcedMovementDuration=3",
     "Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; Burn=1; Requires=Target; "
     "ForcedMovement=Pin, Drag; ForcedMovementDuration=3"),
    ("Weapon Skills", "Skill Name", "Cavalry Charge", "Shape Params",
     "Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; ForcedMovement=Drag; SetsOffTrapsWithin=3",
     "Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag; "
     "SetsOffTrapsWithin=3"),
    ("Weapon Skills", "Skill Name", "Grapple", "Skill Description",
     "Fire a grappling bolt at a location within 14 meters and pull yourself there, leaving a trip mine at your departure "
     "point.",
     "Fire a grappling bolt at a location within 14 meters and pull yourself there, striking every enemy on your way and "
     "leaving a trip mine at your departure point."),
    ("Dungeon Modifiers", "Modifier Name", "The Reaper", "Description",
     "The embodiment of death slowly stalks the player. If they are hit by his scythe, they instantly die.",
     "The embodiment of death slowly stalks the player, raising his scythe over a marked half circle before each blow. If "
     "they are hit by his scythe, they instantly die."),
    *(("Weapon Meshes", "Base Name", base, column, before, after) for base, column, before, after in (
        ("Crossbow", "Scale", 1, 0.6), ("Crossbow", "Grip X", 0, 18),
        ("Crossbow", "Grip Pitch", 0, -90), ("Crossbow", "Grip Yaw", 0, -90),
        ("Two-Handed Crossbow", "Grip X", 0, 18),
        ("Two-Handed Crossbow", "Grip Pitch", 0, -90), ("Two-Handed Crossbow", "Grip Yaw", 0, -90),
        ("Shield", "Grip X", 0, -8), ("Shield", "Grip Y", 0, -4), ("Shield", "Grip Z", 0, -8),
        ("Shield", "Grip Pitch", 0, -45.8), ("Shield", "Grip Yaw", 0, -163.4), ("Shield", "Grip Roll", 0, 82.3),
        ("Spear", "Grip Z", 0, 90))),
)


class ApplyError(RuntimeError):
    """The workbook does not hold what this expects."""


def columns(sheet) -> dict[object, int]:
    return {cell.value: cell.column for cell in sheet[1] if cell.value is not None}


def plan(book, cells=CELLS) -> dict[tuple[str, int, int], object]:
    """Every cell of `cells` to write, by sheet, row and column, with its new value."""
    refuse_what_a_save_would_lose(book)
    writes: dict[tuple[str, int, int], object] = {}
    for name, named_by, wanted, column, old, new in cells:
        sheet = book[name]
        at = columns(sheet)
        found = [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, at[named_by]).value == wanted]
        if len(found) != 1:
            raise ApplyError(f"{name} has {len(found)} rows called {wanted!r}")
        cell = sheet.cell(found[0], at[column])
        if cell.value == new:
            continue
        if cell.value not in (old if isinstance(old, tuple) else (old,)):
            raise ApplyError(f"{wanted}'s {column} holds neither the old nor the new: {cell.value!r}")
        writes[name, cell.row, cell.column] = new
    return writes


def apply(path: pathlib.Path, cells=CELLS) -> dict[tuple[str, int, int], object]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    writes = plan(book, cells)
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


def main(argv: list[str] | None = None, cells=CELLS, about: str = __doc__) -> int:
    parser = argparse.ArgumentParser(description=about.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true")
    args = parser.parse_args(argv)
    if args.check:
        writes = plan(openpyxl.load_workbook(args.workbook), cells)
    else:
        writes = apply(args.workbook, cells)
    for (sheet, row, column), value in writes.items():
        print(f"{sheet}, row {row}, column {column}: ...{str(value)[-110:]}")
    print(f"{len(writes)} cells {'would change' if args.check else 'written'}")
    if writes and not args.check and not args.no_generate:
        subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=True)
    return 1 if args.check and writes else 0


if __name__ == "__main__":
    raise SystemExit(main())
