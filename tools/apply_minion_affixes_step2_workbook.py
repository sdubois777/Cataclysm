"""Write the two minion affixes of step 2 into the design workbook: all resistances and life leech.

    python tools/apply_minion_affixes_step2_workbook.py
    python tools/apply_minion_affixes_step2_workbook.py --check
    python tools/apply_minion_affixes_step2_workbook.py --workbook <copy.xlsx> --no-generate

2026-12-19. The owner: minions "just get widdled down and die anyways"; they have no resistance and no recovery from
gear. Step 2 of three. The coordinating session ruled the rows and their numbers on 2026-12-19, as judgements:

  Affixes   two rows appended to `docs/All_Things_Cataclysm.xlsx`:
            - "Flat minion all resistances", a suffix on a new stat, `minion_all_resistances`: points added to each
              minion's resistance to every damage type, 5-7 up to 23-25, on the seven slots step 1's defence rows roll
              on. ONE row for all eight types, where the player has Single, Two and All rows. Above the player's own
              All row (3-4 up to 15-16) on purpose, because it is a minion's only gear source of resistance. The
              minion's own cap of 70 holds the sum, with what it inherits from its summoner.
            - "Flat minion life leech", a suffix on a new stat, `minion_life_leech`: per cent of the damage of a
              minion's own attacks it leeches as its own health, 1-2 up to 13-14, the player's own life leech band,
              on the five slots step 1's ailment chances roll on.
            Whole numbers of at least 1, as every affix rolls (issue #2883).

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it, and it is what a reviewer reads. The rows
are appended at the end of the Affixes sheet. A sheet already holding both exactly is left alone; one holding either
name with other cells is refused. It refuses a workbook holding formulas, charts or images, which an openpyxl save can
lose. After saving it reads the workbook back from disk: every other sheet as it was, and this one exactly as planned.
`--check` writes nothing and exits 1 when something would be written. Then it regenerates the CSVs, unless
`--no-generate`.

AFTERWARDS the DataTable assets need the editor step,
`python tools/run_editor_python.py tools/generate_datatable_assets.py`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_death_trees_workbook as base  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
GENERATOR = REPO_ROOT / "tools" / "generate_datatables.py"

ReapplyError = base.ReapplyError

AFFIX_SHEET = "Affixes"

#: Minion all resistances, points: 5-7 up to 23-25, three whole points a tier, the band of step 1's ailment chances.
#: Three top rolls (75) pass the minion's cap of 70 and two do not. A judgement, ruled 2026-12-19.
RESISTANCE_TIERS = ((5, 7), (8, 10), (11, 13), (14, 16), (17, 19), (20, 22), (23, 25))
#: Minion life leech, per cent of the damage dealt: 1-2 up to 13-14, the player's own life leech band
#: (`Stat_Flat_life_leech`), so the two read the same. The smallest whole band (issue #2883). Ruled 2026-12-19.
LEECH_TIERS = ((1, 2), (3, 4), (5, 6), (7, 8), (9, 10), (11, 12), (13, 14))

#: The five slots step 1's minion ailment chances roll on, and the seven its defence rows roll on.
ATTACK_SLOTS = "Gloves, Necklace, Relic, Ring, Weapon"
DEFENCE_SLOTS = "Belt, Boots, Chest, Head, Pants, Ring, Shoulders"

#: (Affix Name, Stat, Position, Value Kind, Top Value, Slots, Name Word, tiers). A suffix names the item it rolls on
#: ("<rarity> <base> of <word>"), so each needs a word no other affix uses. "The Warden" was considered and refused:
#: the Abyssal Warden is an enemy.
AFFIXES = (
    ("Flat minion all resistances", "minion_all_resistances", "suffix", "flat", 25, DEFENCE_SLOTS, "the Tortoise",
     RESISTANCE_TIERS),
    ("Flat minion life leech", "minion_life_leech", "suffix", "flat", 14, ATTACK_SLOTS, "the Lamprey", LEECH_TIERS),
)


def affix_cells(name: str, stat: str, position: str, kind: str, top: float, slots: str, word: str | None,
                tiers) -> dict[str, object]:
    """One Affixes row, in the sheet's own spelling: `Percent` is "yes"/"no", an unused column is empty."""
    cells: dict[str, object] = {
        "Affix Name": name, "Affix Kind": "Stat", "Position": position, "Stat": stat, "Value Kind": kind,
        "Top Value": top, "Allowed Slots": slots, "Name Word": word, "Percent": "yes",
    }
    for tier, (low, high) in enumerate(tiers, start=1):
        cells[f"T{tier} Min"] = low
        cells[f"T{tier} Max"] = high
    return cells


def _same(found: dict[str, object], wanted: dict[str, object], header: list[str]) -> bool:
    def norm(value):
        if isinstance(value, str):
            return value.strip() or None
        if isinstance(value, float) and value.is_integer():
            return int(value)
        return value
    return all(norm(found.get(column)) == norm(wanted.get(column)) for column in header)


def plan_affixes(sheet) -> base.SheetPlan:
    """The Affixes sheet's rows with the two appended. Raises ReapplyError on a name already there with other cells."""
    wanted = [affix_cells(*affix) for affix in AFFIXES]
    header, old = base._read(sheet, tuple(wanted[0]))
    by_name: dict[str, dict[str, object]] = {}
    for cells in old:
        name = base._text(cells.get("Affix Name"))
        if name in by_name:
            raise ReapplyError(f"{AFFIX_SHEET!r} names {name!r} twice")
        if name:
            by_name[name] = cells
    report: list[str] = []
    added: list[dict[str, object]] = []
    for cells in wanted:
        name = cells["Affix Name"]
        if name not in by_name:
            added.append(cells)
            report.append(f"{AFFIX_SHEET}: append {name!r} ({cells['Stat']}, word {cells['Name Word']!r})")
        elif _same(by_name[name], cells, header):
            report.append(f"{AFFIX_SHEET}: {name!r} already written")
        else:
            raise ReapplyError(f"{AFFIX_SHEET!r} already holds {name!r} with other cells: {by_name[name]}; "
                               "it was written by somebody else, so nothing is written")
    return base.SheetPlan(header, old, old + added, report, len(added))


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Append the affixes to the workbook at `path`; return the report."""
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    affixes = plan_affixes(book[AFFIX_SHEET])
    changed = affixes.changed
    report = affixes.report
    if not changed:
        return report + ["every row is already written; nothing written"]
    if check_only:
        return report + [f"{changed} change(s) to make; nothing written (--check)"]

    written = (AFFIX_SHEET,)
    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title not in written}
    base._write(book[AFFIX_SHEET], affixes)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and this one exactly as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and only {written} were written")
    base._read_back(after, affixes, AFFIX_SHEET)
    return report + [f"wrote {changed} change(s); {AFFIX_SHEET!r} now holds {len(affixes.new)} rows "
                     f"(was {len(affixes.old)}), and no other sheet changed"]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true",
                        help="report what would change and write nothing; exit 1 if anything would")
    parser.add_argument("--no-generate", action="store_true", help="write the rows without regenerating the CSVs")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except ReapplyError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    for line in report:
        print(line, flush=True)
    if args.check:
        return 1 if report[-1].endswith("(--check)") else 0
    if args.no_generate:
        return 0
    result = subprocess.run([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)
    if result.returncode != 0:
        return result.returncode
    print("Now rebuild the assets: python tools/run_editor_python.py tools/generate_datatable_assets.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
