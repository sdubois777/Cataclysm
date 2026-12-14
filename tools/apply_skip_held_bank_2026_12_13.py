"""Write three skill enchantments that change how a skill is delivered into the design workbook, so an item can roll them.

    python tools/apply_skip_held_bank_2026_12_13.py
    python tools/apply_skip_held_bank_2026_12_13.py --check

Proposed by the building session and accepted by the coordinating session on 2026-12-13 (batch 9), with its rulings
(the 2026-12-13 entry of `docs/DECISIONS.md`, "Thrown Axe skips along the ground, Butcher's Bill is held, Soul Snare
banks its wisps"):

| Pool ID | Skill | The rows | Where the figures come from |
|---|---|---|---|
| WAR-AXE-S-4 | Thrown Axe | `projectile_skips` 3, `projectile_skip_metres` 4, `projectile_skip_radius_metres` 2 | The pool sentence: "it skips along your aim 3 times, 4 metres apart, and each landing strikes every enemy within 2 metres" |
| DEM-AXE-U-5 | Butcher's Bill | `rack_held_mana_per_throw` 3 | The pool sentence: "costing 3 mana for each axe thrown" |
| DTH-WND-P-7 | Soul Snare | `snare_banked_wisps_most` 6 | The coordinating session's acceptance of Q3: the bank holds 6, one full snare's worth (Soul Snare's `MaxTargets=6`) |

TWO SENTENCES ARE REWORDED TO WHAT THE ROWS DO, as earlier batches reworded theirs:

- **Thrown Axe.** The pool's "can be thrown at the ground" reads as a choice. It was ruled that every throw skips and none
  ricochets (Q2), so the sentence says that.
- **Soul Snare.** The sentence says the bank holds "up to 6", the ruled most (Q3).

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN: 2, 2 and 2.

THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon, element and slot.

NO TAG ROWS. The skipping axe is still a thrown projectile, the held Butcher's Bill still throws its axes, and Soul Snare
still snares, so none of the three stops being what its tags say. The held Butcher's Bill is NOT given `Type.Channel`:
an enchantment does not change a skill's tags, and the coordinating session ruled it follows the rack it replaces.

IDEMPOTENT AND REFUSING, as the code-built rows' script is, whose planners this script uses: a cell already holding the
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
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

#: Written out here rather than imported, so that each row's scope is this script's own.
THROWN_AXE = "Item.Weapon.Axe, Element.War, Slot.Special"
BUTCHERS_BILL = "Item.Weapon.Axe, Element.Demonic, Slot.Ultimate"
SOUL_SNARE = "Item.Weapon.Wand, Element.Death, Slot.Support"


SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-AXE-S-4",
        "Your Thrown Axe skips along the ground down your aim instead of ricocheting: it lands 3 times, 4 metres "
        "apart, and each landing strikes every enemy within 2 metres with its 40% bleed chance", 2,
        THROWN_AXE,
        (_flat("projectile_skips", 3), _flat("projectile_skip_metres", 4),
         _flat("projectile_skip_radius_metres", 2))),
    SkillEnchantment(
        "DEM-AXE-U-5",
        "Butcher's Bill has no rack: it throws an axe every interval for as long as you hold the key, costing 3 mana "
        "for each axe thrown", 2,
        BUTCHERS_BILL,
        (_flat("rack_held_mana_per_throw", 3),)),
    SkillEnchantment(
        "DTH-WND-P-7",
        "Your Soul Snare holds up to 6 of the wisps it frees instead of letting them loose; using Soul Snare again "
        "releases every held wisp at once where you aim", 2,
        SOUL_SNARE,
        (_flat("snare_banked_wisps_most", 6),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the three; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: the three. A copy missing them is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "them")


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
