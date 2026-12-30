"""Write six Demonic skill enchantments that need data rows only into the design workbook, so an item can roll them.

    python tools/apply_demonic_data_only_enchantments_2026_12_14.py
    python tools/apply_demonic_data_only_enchantments_2026_12_14.py --check

THE DEMONIC DATA-ONLY BATCH OF 2026-12-14. No Demonic line of `docs/Skill_Enchantments.md` marked EXISTS was still
open, so the candidates came from lines marked PARTIAL whose missing piece has been built since: most of them by the
shape-parameter rows of issue #3098 (`CataclysmShapeParamRows.cpp`), which change a skill's own figures and words from a
row read with the skill's tags. The coordinating session approved six of eight on 2026-12-14 and struck two as copies
(the 2026-12-14 entry of `docs/DECISIONS.md`).

| Pool ID | Skill | The rows |
|---|---|---|
| DEM-SPR-M-3 | Nail Down | `shape_mode_leap` 1; `shape_max_targets` 3 |
| DEM-WND-U-3 | Anathema | `shape_forced_movement_pull` 1 |
| DEM-GS-M-3 | Inexorable | `skill_range` increased 100 |
| DEM-STF-S-1 | Summon Imp | `shape_count` 1; `shape_duration` more -40 |
| DEM-AXE-U-2 | Butcher's Bill | `shape_interval` more -50 |
| DEM-HAM-M-2 | Crater | `skill_range` increased 100; `attack_damage` and `spell_damage` more 60; `added_health_cost_of_current` 10 |

FOUR SENTENCES ARE REWORDED TO WHAT THE ROWS DO, approved by the coordinating session:
- **Nail Down.** A leap with `Requires=Target` goes to the nearest enemy, and it strikes its landing circle, the skill's
  own 1.5 metre Radius, capped at MaxTargets: 1 stated, 4 with the row.
- **Anathema.** A pull with no distance stated goes the whole way to the user, as The Gathering's does.
- **Inexorable.** The walked charge's speed is its range over its 1.5 second Duration, so doubling the range doubles the
  speed. Nothing reads "until it hits a wall".
- **Butcher's Bill.** No row throws two axes at different enemies; the row halves the gap between throws.

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN. THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon,
element and slot.

IDEMPOTENT AND REFUSING, as the earlier scripts are: a cell already holding the new value is left alone, an empty one
is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and
plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would be
written. It changes no existing row and no existing cell.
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
NAIL_DOWN = "Item.Weapon.Spear, Element.Demonic, Slot.Movement"
ANATHEMA = "Item.Weapon.Wand, Element.Demonic, Slot.Ultimate"
INEXORABLE = "Item.Weapon.Greatsword, Element.Demonic, Slot.Movement"
SUMMON_IMP = "Item.Weapon.Staff, Element.Demonic, Slot.Special"
BUTCHERS_BILL = "Item.Weapon.Axe, Element.Demonic, Slot.Ultimate"
CRATER = "Item.Weapon.Warhammer, Element.Demonic, Slot.Movement"


def _kind(stat: str, kind: str, figure: float) -> tuple[tuple[str, object], ...]:
    """An `increased` or `more` row at one figure: a negative figure is reduced or less."""
    return (("Stat", stat), ("Value Kind", kind), ("Value Low", figure), ("Value High", figure))


SKILL_ENCHANTMENTS = (
    # MODE=CHARGE BECOMES MODE=LEAP; `Requires=Target` still sends it to the enemy nearest
    # the cursor (its words since 2026-12-30). The landing strikes the
    # skill's 1.5 metre Radius, up to MaxTargets, and pins each struck enemy for the skill's own 3 seconds.
    SkillEnchantment(
        "DEM-SPR-M-3",
        "Nail Down becomes a vault: you leap onto the nearest enemy to your cursor within 12 meters, passing over "
        "everything between, and come down spear first, pinning it and up to 3 more enemies within 1.5 meters of it for 3 seconds", 2,
        NAIL_DOWN, (_flat("shape_mode_leap", 1), _flat("shape_max_targets", 3))),
    # A PULL WITH NO DISTANCE GOES THE WHOLE WAY (`ApplyPullFrom`), laid on each landed blow before its effects.
    SkillEnchantment(
        "DEM-WND-U-3", "Anathema hauls every enemy it damns into a heap at your feet, so the mad attack one another", 2,
        ANATHEMA, (_flat("shape_forced_movement_pull", 1),)),
    # 14 METRES BECOME 28 IN THE SAME 1.5 SECONDS: the walk's speed is `ScaledRangeCm() / Params.Duration`.
    SkillEnchantment(
        "DEM-GS-M-3",
        "Inexorable charges 28 meters instead of 14 in the same 1.5 seconds, still gaining 3% more damage for every "
        "meter it runs", 1, INEXORABLE, (_kind("skill_range", "increased", 100),)),
    # COUNT 1 BECOMES 2; DURATION 20 BECOMES 12. Ritualist's risen imps take Summon Imp's duration rows by design
    # (`CataclysmRisenImps.cpp`), so they last 12 seconds too.
    SkillEnchantment(
        "DEM-STF-S-1", "Summon Imp tears out 2 imps at once, each lasting 12 seconds", 3,
        SUMMON_IMP, (_flat("shape_count", 1), _kind("shape_duration", "more", -40))),
    # INTERVAL 0.2664 BECOMES 0.1332, before attack speed divides it (`SecondsBetweenThrows`).
    SkillEnchantment(
        "DEM-AXE-U-2", "Your Butcher's Bill throws its axes twice as fast, emptying its rack in half the time", 3,
        BUTCHERS_BILL, (_kind("shape_interval", "more", -50),)),
    # 9 METRES BECOME 18. The two "more" rows are Quench's full-circle pair, one on each damage stat.
    SkillEnchantment(
        "DEM-HAM-M-2", "Crater leaps up to 18 meters and lands for 60% more damage, but costs 10% of your current health",
        2, CRATER, (_kind("skill_range", "increased", 100), _kind("attack_damage", "more", 60),
                    _kind("spell_damage", "more", 60), _flat("added_health_cost_of_current", 10))),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused."""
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
