"""Write Shield Bash's throw, the skill enchantment of 2026-12-09, into the design workbook.

    python tools/apply_shield_bash_throw_2026_12_09.py
    python tools/apply_shield_bash_throw_2026_12_09.py --check

WAR-SHD-H-1, issue #2882, from the design pool in `docs/Skill_Enchantments.md`, as the coordinating session ruled it on
2026-12-09 (`docs/DECISIONS.md`, "Shield Bash's skill enchantment throws the shield"). The sentence is the ruled one,
reworded on 2026-12-10 to state the stun's seconds, as `tools/tests/test_stun_durations_are_stated.py` requires of
every row that stuns: "Your Shield Bash throws your shield up to 8 meters: it stuns its target, then ricochets to 2-3
more enemies within 8 meters, stunning each for 1.5 seconds as the bash does". The pool's stunned each ricochet for
0.5 seconds; the ruling stuns each for the bash's own 1.5, under the owner's rule to prototype before adding
precision.

TWO EFFECT ROWS, the ruling's two stat lines:
- `strike_thrown_metres`, a flat 8: above nought, every swing of the strike is thrown instead, up to that many metres
  along the aim, and the same 8 metres is each ricochet's reach (`UCataclysmStrikeSkill::SwingOnce`, `ThrowTheBlow`);
- `projectile_bounces`, a flat 2-3: the stat "Projectiles ricochet 1-4 times" already uses, read by a thrown strike
  with the strike's own tags. It rolls in whole steps, because a range rolls at the precision it is written in
  (`UCataclysmItemValues::EnchantmentValue`).

SCOPED TO "Item.Weapon.Shield, Element.War, Slot.Heavy", Shield Bash's own tags, which name it alone. The thrown strike
keeps its tags and gains no `Type.Projectile`, so the generic ricochet row (scoped `Type.Projectile`) does not reach it.

A WEIGHT OF 1, the pool's "Wt" column for this row.

IDEMPOTENT AND REFUSING, as the earlier enchantment scripts are, whose planners this script uses: a cell already holding
the new value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved.
AFTER SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written. It changes no existing row.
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

SHIELD_BASH = "Item.Weapon.Shield, Element.War, Slot.Heavy"

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-SHD-H-1",
        "Your Shield Bash throws your shield up to 8 meters: it stuns its target, then ricochets to 2-3 more enemies "
        "within 8 meters, stunning each for 1.5 seconds as the bash does",
        1, SHIELD_BASH,
        ((("Stat", "strike_thrown_metres"), ("Value Kind", "flat"), ("Value Low", 8), ("Value High", 8)),
         (("Stat", "projectile_bounces"), ("Value Kind", "flat"), ("Value Low", 2), ("Value High", 3)))),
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
    """Put a workbook back as it stood before the one, for tests. A copy missing it is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take it out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take it out")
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
