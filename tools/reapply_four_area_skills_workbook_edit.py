"""Re-apply the owner's 2026-12-10 ruling that four player skills' first blows are area attacks, to the workbook.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so a branch records its edit to it as
a script run on whichever workbook development holds when the branch lands. This one is
`fix/four-area-skills-not-evadable`'s.

THE RULING, 2026-12-10. The owner, on evasion: "They should follow the evade rules. Of they're direct attacks them yes,
if they're aoes then no". `UCataclysmSkillEffects::IsAreaDamage` counts a blow as area damage, and so not evaded, only
when its tags carry `Type.AOE.PointBlank` or `Type.AOE.Aura`. Five player skills whose first blow hits every enemy in a
radius carried only `Type.AOE.Persistent`, the tag for the ground they leave, so that blow could be evaded. Asked about
them, the owner answered "Yes, all four" for Blood Pyre, Bile Flask, Ashwalk and Vesselstep, and that Suppressing Fire
stays evadable, "as its text says" ("forcing enemies within 5 meters to dodge or be hit").

WHAT IT WRITES: `Type.AOE.PointBlank` into the Tags cell of those four rows of the Weapon Skills sheet, just before
`Type.AOE.Persistent`, which stays. Every other tag is kept. Each cell is keyed on its row's Skill Name, never on a row
number. The generator appends the row's `Slot.*` tag to the CSV; the cell holds the authored tags only.

IT REFUSES TO WRITE unless each cell holds either the value it had before the edit or the value the edit gives it, and
it verifies afterwards that no other cell in the workbook changed. Run against the workbook already carrying the edit,
it reports every cell already set and writes nothing, which is its positive control.

    python tools/reapply_four_area_skills_workbook_edit.py            # apply, then regenerate the CSVs
    python tools/reapply_four_area_skills_workbook_edit.py --check    # report, write nothing

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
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
TAGS = "Tags"
AREA = "Type.AOE.PointBlank"
GROUND = "Type.AOE.Persistent"

#: (skill name, Tags before). The Tags after are the same with `Type.AOE.PointBlank, ` inserted before
#: `Type.AOE.Persistent`; see `after`.
BEFORE = (
    ("Blood Pyre", "Item.Weapon.Fist, Element.Demonic, Type.Projectile, Type.AOE.Persistent, Keyword.DoT.Burn, "
                   "Stat.Resource.HP, Stat.Recovery.Regen, Type.Ranged"),
    ("Bile Flask", "Item.Weapon.Fist, Element.Pestilence, Type.Projectile, Type.AOE.Persistent, Keyword.DoT.Poison, "
                   "Type.Ranged"),
    ("Ashwalk", "Item.Weapon.Dagger, Element.Demonic, Type.AOE.Persistent, Keyword.DoT.Burn, Type.Melee"),
    ("Vesselstep", "Item.Weapon.Staff, Element.Demonic, Type.Spell, Keyword.Summon, Keyword.DoT.Burn, "
                   "Type.AOE.Persistent"),
)


def after(tags: str) -> str:
    """The Tags cell with the area tag placed just before the ground tag, every other tag kept in its place."""
    names = [name.strip() for name in tags.split(",")]
    if names.count(GROUND) != 1 or AREA in names:
        raise ValueError(f"expected one {GROUND} and no {AREA} in {tags!r}")
    names.insert(names.index(GROUND), AREA)
    return ", ".join(names)


#: (skill name, Tags before, Tags after)
EDITS = tuple((name, old, after(old)) for name, old in BEFORE)


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def find_cell(book, key: str):
    ws = book[SHEET]
    header = {str(c.value).strip(): i for i, c in enumerate(ws[1]) if c.value is not None}
    for name in (KEY, TAGS):
        if name not in header:
            sys.exit(f"{SHEET} has no column {name!r}; refusing")
    rows = [row for row in ws.iter_rows(min_row=2) if row[header[KEY]].value == key]
    if len(rows) != 1:
        sys.exit(f"{SHEET}: expected one row with {KEY} {key!r}, found {len(rows)}; refusing")
    return rows[0][header[TAGS]]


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
        where = f"{SHEET}!{cell.coordinate} ({key}, {TAGS})"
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
        after_save = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after_save) if before.get(k) != after_save.get(k)}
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
