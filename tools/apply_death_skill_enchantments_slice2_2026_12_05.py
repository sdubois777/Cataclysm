"""Write Death's three pull-toward-the-cast-point skill enchantments of 2026-12-05 into the design workbook.

    python tools/apply_death_skill_enchantments_slice2_2026_12_05.py
    python tools/apply_death_skill_enchantments_slice2_2026_12_05.py --check

DEATH'S SLICE 2, issue #2882, from the design pool in `docs/Skill_Enchantments.md`: the three rows that the stat
`pull_toward_aim_metres` (#3170) builds from data alone, approved by the coordinating session on 2026-12-05. Each is one
new benefit on the Enchantments sheet and one row on the Enchantment Effects sheet, scoped to its skill's three tags,
written as `tools/apply_death_skill_enchantments_slice1_2026_12_05.py` writes slice 1's, with the same helpers:

  DTH-WND-P-3  Soul Snare     drags every snared enemy 3 meters toward where you aimed
  DTH-GAX-P-4  Death Rattle   drags every enemy it rattles 2 meters toward the point you cast it on
  DTH-STF-P-2  Grasping Dead  drags every enemy it seizes to the centre before holding it (5 meters, its radius)

THE SENTENCES ARE THE POOL'S, UNCHANGED. The point the row drags toward is the skill's cast point: the aim clamped to
the range the skill states, and for Grasping Dead the point it seized around (`PullTowardAimPoint`). Ruled by the
coordinating session 2026-12-05; `docs/DECISIONS.md` records it.

A WEIGHT IS THE POOL'S "Wt" COLUMN, 3 for each.

IDEMPOTENT AND REFUSING, as slice 1's script is: a cell already holding the new value is left alone, an empty one is
written, and one holding anything else is refused and nothing is saved. `--check` writes nothing and exits 1 when
anything would be written. It changes no existing row. Regenerate the CSVs afterwards with
`python tools/generate_datatables.py`.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_death_skill_enchantments_slice1_2026_12_05 import (  # noqa: E402
    SkillEnchantment,
    _effects,
    _enchantments,
)
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    KIND,
    POSITIVE_SET,
    POSITIVES,
    ROLLS_DOWN,
    TAGS,
    WEIGHT,
    RulingError,
    _headers,
    _Plan,
    _rows_where,
)

WAND_SUPPORT = "Item.Weapon.Wand, Element.Death, Slot.Support"
GREATAXE_SUPPORT = "Item.Weapon.Greataxe, Element.Death, Slot.Support"
STAFF_SUPPORT = "Item.Weapon.Staff, Element.Death, Slot.Support"


def _pull(metres: int) -> tuple[tuple[tuple[str, object], ...], ...]:
    return ((("Stat", "pull_toward_aim_metres"), ("Value Kind", "flat"), ("Value Low", metres),
             ("Value High", metres)),)


SKILL_ENCHANTMENTS = (
    SkillEnchantment("DTH-WND-P-3", "Your Soul Snare drags every snared enemy 3 meters toward where you aimed", 3,
                     WAND_SUPPORT, _pull(3)),
    SkillEnchantment("DTH-GAX-P-4", "Death Rattle drags every enemy it rattles 2 meters toward the point you cast it "
                     "on", 3, GREATAXE_SUPPORT, _pull(2)),
    # 5 METRES, GRASPING DEAD'S RADIUS: from anywhere in its seize to the centre. The pull never carries a target past
    # its point (`ApplyPullFrom`), so the figure is a reach and not a fixed distance.
    SkillEnchantment("DTH-STF-P-2", "Your Grasping Dead drags every enemy it seizes to the centre before holding it",
                     3, STAFF_SUPPORT, _pull(5)),
)


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the three; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before the three, for tests. A copy missing any of them is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take the three out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take the three out")
        gone.extend(found)
    for row in sorted(gone, reverse=True):
        effects.delete_rows(row)
    book.save(path)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    return 1 if report[-1].endswith("(--check)") else 0


if __name__ == "__main__":
    sys.exit(main())
