"""Write Flaying Lash's second crack of 2026-12-10 into the design workbook: the row that strikes each crack again.

    python tools/apply_flaying_lash_echo_2026_12_10.py
    python tools/apply_flaying_lash_echo_2026_12_10.py --check

WAR-WHP-H-4, from the design pool in `docs/Skill_Enchantments.md`: "Your Flaying Lash cracks a second time 0.4 seconds
later for 50%-70% of its damage". The action it uses, `echo_hit_later`, and the judgements J1 to J4 are the 2026-12-10
entry of `docs/DECISIONS.md` that begins "Flaying Lash cracks a second time 0.4 seconds later for 50%-70% of what its
first crack sent" (#3291). This script writes only the row.

ONE BENEFIT ON THE ENCHANTMENTS SHEET AND ONE ACTION ROW: `echo_hit_later` on `hit_dealt`, 50 to 70, Event Value 0.4
seconds, scoped to "Item.Weapon.Whip, Element.War, Slot.Heavy", which names Flaying Lash alone. The value is a per cent
of what the hit sent before defences, so the row states the sentence's own 50 to 70.

NO TRIGGER COOLDOWN IS WRITTEN. `echo_hit_later` is in `ACTIONS_WITH_NO_DEFAULT_TRIGGER_COOLDOWN`
(`tools/generate_datatables.py`), so the empty cell gives one second crack for each crack.

A WEIGHT OF 3, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as Earthquake's star script is, whose planners this script uses: a cell already holding the
new value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written. It changes no existing row and no existing cell.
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
    RulingError,
    _Plan,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _action  # noqa: E402

#: Written out here rather than imported from War's batch 1, so that this row's scope is this script's own.
FLAYING_LASH = "Item.Weapon.Whip, Element.War, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-WHP-H-4", "Your Flaying Lash cracks a second time 0.4 seconds later for 50%-70% of its damage", 3,
        FLAYING_LASH,
        (_action("echo_hit_later", "hit_dealt", 50, 70, event_value=0.4),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the one; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again.writes:
            raise RulingError(f"read back after saving, {len(again.writes)} cell(s) still differ from what was "
                              "written")
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written, and read back")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests: the one. A copy missing it is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "it")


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
