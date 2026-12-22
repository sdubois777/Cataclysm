"""Five of the Void's enemy modifiers say what they do in play, and Void Rift is no longer planned. 2026-12-22.

    python -P reapply_void_enemy_modifiers_workbook.py <workbook>            write the cells
    python -P reapply_void_enemy_modifiers_workbook.py <workbook> --check    say what would change, write nothing

Six cells: five on "Enemy Modifiers" and one on "DoTs". The owner approved the eight on 2026-12-22 ("Yes, as written")
and renamed the first the same day ("Void Twin"), because the Void has a creature called the Voidling.

It finds each cell by the name before its colon, so it works on a newer workbook. It stops when a cell holds neither the
old text nor the new. A second run changes nothing. It reads the saved file back and stops when any other cell changed.
Regenerate the CSVs afterwards: `python tools/generate_datatables.py`.
"""
import sys

import openpyxl

#: (sheet, the modifier's name, its old text, its new text), the text being what follows "<name>: " in the cell.
EDITS = (
    ("Enemy Modifiers", "Voidlings",
     "Split into two copies when taking more than 10% health in damage.",
     "The first time one hit takes more than 10% of its health, it splits in two. Each has half of the health that was "
     "left."),
    ("Enemy Modifiers", "Nullification Field",
     "Nearby players are unable to use non basic attack abilities",
     "Every 8 seconds a field stands around it for 4 seconds. Inside it you can only use your basic attack."),
    ("Enemy Modifiers", "Crawling Insanity",
     "Attacks inflict madness.",
     "Its attacks inflict madness for 3 seconds: your minions turn on you, or, if you have none, you can only use your "
     "basic attack."),
    ("Enemy Modifiers", "Echoes of the Void",
     "After 3 seconds, reflect 25% of damage taken back to the player.",
     "25% of the health you take from it is dealt back to you after 3 seconds. It cannot kill you, and it stops when the "
     "enemy dies."),
    ("Enemy Modifiers", "All Consuming",
     "Inflict the player with 2 stacks of void splinter when hit.",
     "Its attacks inflict 2 stacks of void splinter: 2% of your current health per second for 4 seconds."),
    ("DoTs", "Void Rift",
     "(planned) Enemies create small void zones that deal heavy damage over time to the player.",
     "Enemies create small void zones that deal heavy damage over time to the player."),
)

#: The name a modifier has in the new text, where it is another than the one it had.
RENAMED = {"Voidlings": "Void Twin"}


def plan(book):
    """(sheet, coordinate, old value, new value) for every cell still to write."""
    writes = []
    for sheet, name, old, new in EDITS:
        called = RENAMED.get(name, name)
        found = [cell for row in book[sheet].iter_rows() for cell in row
                 if isinstance(cell.value, str) and cell.value.startswith((f"{name}: ", f"{called}: "))]
        if len(found) != 1:
            sys.exit(f"refused: {sheet!r} has {len(found)} cells called {name!r}")
        held = found[0].value
        if held not in (f"{name}: {old}", f"{name}: {new}", f"{called}: {new}"):
            sys.exit(f"refused: {sheet} {found[0].coordinate} holds {held!r}, neither the old text nor the new")
        if held != f"{called}: {new}":
            writes.append((sheet, found[0].coordinate, held, f"{called}: {new}"))
    return writes


def cells(book):
    return {(sheet.title, cell.coordinate): cell.value for sheet in book for row in sheet.iter_rows() for cell in row
            if cell.value not in (None, "")}


def main(path, check=False):
    book = openpyxl.load_workbook(path)
    before = cells(book)
    if any(isinstance(value, str) and value.startswith("=") for value in before.values()) or any(
            sheet._charts or sheet._images for sheet in book):
        sys.exit("refused: the workbook holds a formula, a chart or an image, which a save here can lose")
    writes = plan(book)
    for sheet, coordinate, old, new in writes:
        print(f"{'to write' if check else 'wrote'} {sheet} {coordinate}: {old!r} -> {new!r}")
        book[sheet][coordinate].value = new
    if writes and not check:
        book.save(path)
        saved = openpyxl.load_workbook(path)
        after = cells(saved)
        changed = {key for key in before.keys() | after.keys() if before.get(key) != after.get(key)}
        meant = {(sheet, coordinate) for sheet, coordinate, _, _ in writes}
        if changed != meant or saved.sheetnames != book.sheetnames or plan(saved):
            sys.exit(f"THE SAVED FILE IS WRONG: changed {sorted(changed)}, meant {sorted(meant)}")
    print(f"{len(writes)} cells {'to write; nothing written' if check else 'written, and no other cell changed'}")


if __name__ == "__main__":
    main(sys.argv[1], check="--check" in sys.argv[2:])
