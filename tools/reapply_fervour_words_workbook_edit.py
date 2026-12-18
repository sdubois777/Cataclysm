"""Re-apply the workbook edit of Fervour slice A (2026-12-18) to a fresh copy, then regenerate.

WHY THIS EXISTS. `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge. If another branch's workbook edit
lands first, this branch takes that workbook whole and re-applies its own cells with this script, so the edit is
recorded as data rather than as a binary.

WHAT IT CHANGES. The owner asked (relayed by the coordinating session, 2026-12-17): "let's add an affix for increased
fervour and a negative enchantment for reduced fervour". The coordinating session ruled that every player-visible
"class resource" says Fervour, without losing what saves hold. So:

- Enchantments sheet: the 19 sentences that say "class resource" say "Fervour". The one-replacement rule, accepted on
  2026-12-18: nothing else in the sentence changes. Keyed on the OLD SENTENCE, never on a row number.
- Enchantment Effects sheet: the 20 rows of those 19 enchantments. Each carries the enchantment's row name and its
  sentence, which the generator requires to match the Enchantments sheet, so both cells change. Keyed on the old
  row name.
- Affixes sheet: one new row, "Increased maximum Fervour", appended after the last row so that no existing row moves.
  A copy of "Increased maximum mana" on the flat Fervour affix's slots (Necklace, Relic), accepted 2026-12-17.

Each renamed row has an alias line in `FCataclysmEnchantmentRenames::Aliases()` and its new name in
`tools/tests/enchantment_row_names.txt`; this script edits neither, and the tests that compare them fail until both
match the regenerated tables.

IT REFUSES TO WRITE unless each cell holds the value before the edit or the value after it, and it verifies afterwards
that those are the only cells in the workbook that changed.

    python tools/reapply_fervour_words_workbook_edit.py            # apply, then regenerate
    python tools/reapply_fervour_words_workbook_edit.py --check    # report, write nothing

Run against the workbook already carrying the edit, it reports every cell already set and writes nothing.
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

sys.path.insert(0, str(REPO_ROOT / "tools"))
from generate_datatables import row_name  # noqa: E402  the generator's own row name, so the keys cannot drift

ENCHANTMENTS = "Enchantments"
EFFECTS = "Enchantment Effects"
AFFIXES = "Affixes"

#: Enchantments sheet: each table's sentence column, from 0. The benefits table is columns A to E, the drawbacks F to J.
POSITIVE_TEXT, NEGATIVE_TEXT = 0, 5

#: Enchantment Effects sheet: the enchantment's row name and its sentence, from 0.
EFFECT_KEY, EFFECT_TEXT = 0, 1

OLD_WORDS, NEW_WORDS = "class resource", "Fervour"

#: The 19 sentences, as they read before the edit, and which table each is in. Each becomes `reworded(old)`.
SENTENCES = (
    ("Positive", "When your class resource is full, your next skill deals 30%-60% increased damage"),
    ("Positive", "When your class resource is full, critical strike chance is increased by 15%-30%"),
    ("Positive", "When your class resource hits zero, gain 20%-40% increased damage for 5 seconds"),
    ("Positive", "When your class resource hits zero, instantly restore 20%-40% of your maximum HP"),
    ("Positive", "When your class resource hits zero, all skill cooldowns are reduced by 2-4 seconds"),
    ("Positive", "Your class resource generates 20%-40% faster"),
    ("Positive", "Your maximum class resource is increased by 20%-40%"),
    ("Positive", "Your class resource does not decay out of combat"),
    ("Positive", "Blocking an attack generates 5%-10% of your class resource"),
    ("Positive", "Each skill use generates 1%-3% of your maximum class resource"),
    ("Positive", "When your class resource is full, gain 10%-20% damage reduction for 3 seconds"),
    ("Positive", "When your class resource is full, your movement speed is increased by 15%-30%"),
    ("Positive", "When your class resource is above 75%, all skills cost 20%-40% less mana"),
    ("Positive", "Strike skills generate 5%-10% of your class resource on hit"),
    ("Negative", "Your class resource generates 30%-50% slower"),
    ("Negative", "Your maximum class resource is reduced by 20%-40%"),
    ("Negative", "Your class resource decays twice as fast"),
    ("Negative", "Blocking attacks reduces your class resource by 5%-10%"),
    ("Negative", "Dodging an attack drains 5%-10% of your class resource"),
)

#: How many Enchantment Effects rows each enchantment owns: one, except the damage row that grants attack and spell
#: damage. Asserted so a row added or removed on that sheet is noticed rather than half-edited.
EFFECT_ROWS = 20

#: The new affix, column by column as the Affixes sheet holds them (29 columns).
NEW_AFFIX = (
    "Increased maximum Fervour", "Stat", "prefix", "class_resource", "increased", 12,
    None, None, None, None, None,
    "Necklace, Relic", None, "no", None,
    8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
)


def reworded(sentence: str) -> str:
    if sentence.count(OLD_WORDS) != 1:
        sys.exit(f"{sentence!r} does not say {OLD_WORDS!r} exactly once; refusing")
    return sentence.replace(OLD_WORDS, NEW_WORDS)


def key_for(sign: str, sentence: str) -> str:
    """The row name the generator gives a sentence: its sign and its first 48 characters."""
    return row_name(sign, sentence[:48])


def renames() -> list[tuple[str, str, str, str, str]]:
    """(sign, old sentence, new sentence, old key, new key) for each of the 19."""
    return [(sign, old, reworded(old), key_for(sign, old), key_for(sign, reworded(old))) for sign, old in SENTENCES]


def snapshot(book) -> dict:
    return {(ws.title, cell.coordinate): cell.value
            for ws in book.worksheets for row in ws.iter_rows() for cell in row
            if cell.value is not None}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true",
                        help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)

    book = openpyxl.load_workbook(args.workbook)
    before = snapshot(book)
    to_write: list[tuple[object, object]] = []
    already = 0

    def want(cell, old, new, where: str) -> None:
        nonlocal already
        if cell.value == new:
            already += 1
        elif cell.value == old:
            to_write.append((cell, new))
        else:
            sys.exit(f"{where} holds {cell.value!r}, neither {old!r} nor {new!r}; refusing")

    # THE 19 SENTENCES, each found by its old or its new words, exactly once.
    sheet = book[ENCHANTMENTS]
    for sign, old, new, _, _ in renames():
        column = POSITIVE_TEXT if sign == "Positive" else NEGATIVE_TEXT
        cells = [row[column] for row in sheet.iter_rows(min_row=2)
                 if len(row) > column and row[column].value in (old, new)]
        if len(cells) != 1:
            sys.exit(f"{ENCHANTMENTS}: expected one {sign} row reading {old!r} or {new!r}, found {len(cells)}; refusing")
        want(cells[0], old, new, f"{ENCHANTMENTS}!{cells[0].coordinate}")

    # THEIR EFFECT ROWS: the row name and the sentence, found by the old or the new name.
    sheet = book[EFFECTS]
    effect_rows = 0
    for _, old, new, old_key, new_key in renames():
        rows = [row for row in sheet.iter_rows(min_row=2) if row[EFFECT_KEY].value in (old_key, new_key)]
        if not rows:
            sys.exit(f"{EFFECTS}: no row names {old_key} or {new_key}; refusing")
        for row in rows:
            effect_rows += 1
            want(row[EFFECT_KEY], old_key, new_key, f"{EFFECTS}!{row[EFFECT_KEY].coordinate}")
            want(row[EFFECT_TEXT], old, new, f"{EFFECTS}!{row[EFFECT_TEXT].coordinate}")
    if effect_rows != EFFECT_ROWS:
        sys.exit(f"{EFFECTS}: the 19 enchantments own {effect_rows} rows, not {EFFECT_ROWS}; refusing")

    # THE NEW AFFIX, appended once.
    sheet = book[AFFIXES]
    named = [row for row in sheet.iter_rows(min_row=2) if row[0].value == NEW_AFFIX[0]]
    new_row = None
    if len(named) > 1:
        sys.exit(f"{AFFIXES}: {NEW_AFFIX[0]!r} is on {len(named)} rows; refusing")
    if named:
        held = tuple(cell.value for cell in named[0][:len(NEW_AFFIX)])
        if held != NEW_AFFIX:
            sys.exit(f"{AFFIXES}: {NEW_AFFIX[0]!r} holds {held}, not {NEW_AFFIX}; refusing")
        already += 1
    else:
        new_row = sheet.max_row + 1

    changes = len(to_write) + (1 if new_row else 0)
    print(f"{ENCHANTMENTS} and {EFFECTS}: {len(to_write)} cells to change, {already} already set; "
          f"{AFFIXES}: {'one row to append at ' + str(new_row) if new_row else 'the new affix already present'}")
    if args.check or not changes:
        print("nothing written")
    else:
        for cell, value in to_write:
            cell.value = value
        intended = {(c.parent.title, c.coordinate) for c, _ in to_write}
        if new_row:
            for column, value in enumerate(NEW_AFFIX, start=1):
                cell = sheet.cell(row=new_row, column=column, value=value)
                if value is not None:
                    intended.add((AFFIXES, cell.coordinate))
        book.save(args.workbook)
        after = snapshot(openpyxl.load_workbook(args.workbook))
        changed = {k for k in set(before) | set(after) if before.get(k) != after.get(k)}
        if changed != intended:
            sys.exit(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                     "inspect the workbook")
        print(f"wrote {len(changed)} cells, and no other cell changed")

    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
