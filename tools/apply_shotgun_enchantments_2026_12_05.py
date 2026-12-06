"""Write the three shotgun enchantments of 2026-12-05 into the design workbook.

    python tools/apply_shotgun_enchantments_2026_12_05.py
    python tools/apply_shotgun_enchantments_2026_12_05.py --check

THE SHOTGUN STAT. The owner, 2026-12-05: "There's a word for that in the arpg community. It's called "shotgunning" and
it's incredibly powerful and sought after. I think we can default them to not shotgun, and then add some generic t1
enchantments that are things like, "all of your projectile attacks can now shotgun"". A group of instances one use
makes at the same moment strikes each enemy once (`FCataclysmStruckOnce` in the game); the flag `can_shotgun`, asked
with the skill's tags wherever a group's record is made, lifts that. Ruled by the coordinating session the same day:

  SHOTGUN-PROJECTILE  every projectile skill, attack or spell (`Type.Projectile`)
  SHOTGUN-TRAP        every trap skill (`Type.Trap`)
  SHOTGUN-MINION      every skill that raises minions (`Keyword.Summon`), which every skill that detonates or bursts
                      minions carries: Gravebell, Barrow Leap, Open Grave, Grave Return, Marrow Lance and Grave Mouth

WEIGHT 1, the rarest the scale has: the coordinating session read the owner's "t1" so, with "sought after". GENERIC,
as every row not written for one skill is. ONE FLAG ROW EACH, stating 1.

THE SENTENCES SAY WHAT THE FLAG DOES, a judgement of the writing session: the flag is asked by every group a skill
makes, so a sentence naming only one kind of group would be narrower than the row. "Everything one use sends out at
once" is the group: the projectiles of a fanned use or a throw, a ring of traps going off together, the blasts of one
landing's detonations.

IDEMPOTENT AND REFUSING, as Death's slice scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. `--check`
writes nothing and exits 1 when anything would be written. It changes no existing row.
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

#: The flag's one effect row: above nought, the skill's groups may strike the same enemy with each instance.
_FLAG = ((("Stat", "can_shotgun"), ("Value Kind", "flat"), ("Value Low", 1), ("Value High", 1)),)

#: The rarest weight the scale has. The coordinating session's reading of the owner's "t1", 2026-12-05.
TIER_ONE_WEIGHT = 1

SKILL_ENCHANTMENTS = (
    SkillEnchantment("SHOTGUN-PROJECTILE", "Your projectile skills can shotgun: everything one use sends out at once "
                     "can strike the same enemy", TIER_ONE_WEIGHT, "Type.Projectile", _FLAG),
    SkillEnchantment("SHOTGUN-TRAP", "Your trap skills can shotgun: everything one use sends out at once can strike "
                     "the same enemy", TIER_ONE_WEIGHT, "Type.Trap", _FLAG),
    SkillEnchantment("SHOTGUN-MINION", "Your skills that raise minions can shotgun: everything one use sends out or "
                     "detonates at once can strike the same enemy", TIER_ONE_WEIGHT, "Keyword.Summon", _FLAG),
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
