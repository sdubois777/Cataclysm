"""Write the three minion ailment chance suffixes, and move Cold Hands and Grave Cold onto the minion's chance.

    python tools/reapply_minion_ailment_affixes_workbook.py
    python tools/reapply_minion_ailment_affixes_workbook.py --check
    python tools/reapply_minion_ailment_affixes_workbook.py --workbook <copy.xlsx> --no-generate

2026-12-06. Two changes to `docs/All_Things_Cataclysm.xlsx`, on the stats `minion_bleed_chance`, `minion_burn_chance`
and `minion_necrosis_chance` that issue #3184 built (a summoner's stat lines, rolled where a minion's blow lands):

  Affixes            three rows appended: "Flat minion chance to bleed", "... to burn" and "... to necrose". The owner:
                     "Yes to the minion affixes". The coordinating session ruled them suffixes, on the five slots
                     the minion attack speed suffix rolls on, flat, in percentage points, at 5 to 25 in seven tiers of
                     three whole points (T1 5-7 ... T7 23-25), and Top Value 25.
  Passive Effects    Cold Hands (`Necromancer_basic_spine_004`) and Grave Cold (`Necromancer_keystone_spine_002`) lay
                     Necrosis through `minion_necrosis_chance` rather than an `apply_status` row on `minion_hit`. The
                     owner: "oh, yeah those should be moved to minion chance". Cold Hands is 4 a point (40 at its 10
                     points), Grave Cold 100; Grave Cold's "15% more damage to enemies with Necrosis" is unchanged.

THE WORKBOOK CANNOT BE MERGED, so this script is how the change reaches it, and it is what a reviewer reads.

  - The affix rows are appended at the end of the Affixes sheet. A sheet already holding all three exactly is left
    alone; one holding any of the three names with other cells is refused.
  - The two nodes' rows are held by `tools/reapply_death_trees_workbook.py`, which writes every Death row, so that the
    two scripts cannot disagree about what the nodes hold. A node is rewritten only when it holds exactly the rows it
    held on `development` cf5ceb6f7 (each node's `before`); one already holding the new rows is left alone; anything
    else is refused.

It refuses a workbook holding formulas, charts or images, which an openpyxl save can lose. After saving it reads the
workbook back from disk: every other sheet as it was, and these two exactly as planned. `--check` writes nothing and
exits 1 when something would be written. Then it regenerates the CSVs, unless `--no-generate`.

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

#: The two nodes, as `tools/reapply_death_trees_workbook.py` holds them.
NODE_KEYS = ("Necromancer_basic_spine_004", "Necromancer_keystone_spine_002")
NODES: tuple[base.Node, ...] = tuple(node for node in base.NODES if node.key in NODE_KEYS and node.option == 0)

#: The coordinating session's ruling of 2026-12-06: three whole points a tier, 5 to 25.
TIERS = ((5, 7), (8, 10), (11, 13), (14, 16), (17, 19), (20, 22), (23, 25))

#: (Affix Name, Stat, Name Word). A suffix names the item it rolls on ("<rarity> <base> of <word>"), so each needs a word
#: no other affix uses.
AFFIXES = (
    ("Flat minion chance to bleed", "minion_bleed_chance", "the Hound"),
    ("Flat minion chance to burn", "minion_burn_chance", "the Imp"),
    ("Flat minion chance to necrose", "minion_necrosis_chance", "the Ghoul"),
)


def affix_cells(name: str, stat: str, word: str) -> dict[str, object]:
    """One Affixes row, in the sheet's own spelling: `Percent` is "yes"/"no", an unused column is empty."""
    cells: dict[str, object] = {
        "Affix Name": name, "Affix Kind": "Stat", "Position": "suffix", "Stat": stat, "Value Kind": "flat",
        "Top Value": 25, "Allowed Slots": "Gloves, Necklace, Relic, Ring, Weapon", "Name Word": word,
        "Percent": "yes",
    }
    for tier, (low, high) in enumerate(TIERS, start=1):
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
    """The Affixes sheet's rows with the three appended. Raises ReapplyError on a name already there with other cells."""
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
    """Append the affixes and rewrite the two nodes in the workbook at `path`; return the report."""
    if len(NODES) != len(NODE_KEYS):
        raise ReapplyError(f"{base.__name__} holds {len(NODES)} of the nodes {NODE_KEYS}")
    book = openpyxl.load_workbook(path)
    base.refuse_what_a_save_would_lose(book)
    affixes = plan_affixes(book[AFFIX_SHEET])
    effects = base.plan_effects(book[base.EFFECTS_SHEET], NODES)
    changed = affixes.changed + effects.changed
    report = affixes.report + effects.report
    if not changed:
        return report + ["every row is already written; nothing written"]
    if check_only:
        return report + [f"{changed} change(s) to make; nothing written (--check)"]

    written = (AFFIX_SHEET, base.EFFECTS_SHEET)
    others = {s.title: base._snapshot(s) for s in book.worksheets if s.title not in written}
    base._write(book[AFFIX_SHEET], affixes)
    base._write(book[base.EFFECTS_SHEET], effects)
    book.save(path)

    # READ BACK FROM DISK: every other sheet as it was, and these two exactly as planned.
    after = openpyxl.load_workbook(path)
    if [s.title for s in after.worksheets] != [s.title for s in book.worksheets]:
        raise ReapplyError("the sheets changed order or name on saving")
    for title, cells in others.items():
        if base._snapshot(after[title]) != cells:
            raise ReapplyError(f"the sheet {title!r} changed on saving, and only {written} were written")
    base._read_back(after, affixes, AFFIX_SHEET)
    base._read_back(after, effects, base.EFFECTS_SHEET)
    return report + [f"wrote {changed} change(s); {AFFIX_SHEET!r} now holds {len(affixes.new)} rows "
                     f"(was {len(affixes.old)}) and {base.EFFECTS_SHEET!r} {len(effects.new)} (was "
                     f"{len(effects.old)}), and no other sheet changed"]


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
