"""Write the Void Dagger's five weapon skills into the design workbook, and regenerate the CSVs.

    python tools/reapply_void_dagger_skills_workbook.py              # write the cells, then regenerate the CSVs
    python tools/reapply_void_dagger_skills_workbook.py --check      # say what would change, write nothing
    python tools/reapply_void_dagger_skills_workbook.py --workbook COPY.xlsx --no-generate    # a copy, no CSVs

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so the branch records its edit as this
file, run on whichever workbook development holds when the branch lands. It writes and refuses what
`tools/reapply_void_skills_workbook.py`, the first ten skills' script, does, with that script's own functions.

WHAT IT WRITES: the four Dagger skills the owner accepted on 2026-12-21 and the Ultimate the owner chose the same
evening, Under Its Skin. Their rows were in the sheet with nothing but the weapon, the damage type and the slot. The
numbers are first guesses, not played.
- EVERY MANA COST, EVERY COOLDOWN AND THE HEAVY'S DAMAGE is what `tools/skill_costs.py` and `tools/skill_damage.py`
  answer.
- UNDER ITS SKIN'S FIGURES ARE THE OWNER'S OWN: 400% to 900% to the enemy it was inside, 300% to the others within 6
  meters, 150 mana, 50 Fervour and 20 seconds from coming out. The 300% stands in the Damage Percent cell and the other
  two in the Shape Params.
- ABSENT CUT'S USE TIME IS 1.2, as Emberpierce's and Gravepoint's, the two other stabs of a Dagger's Heavy.

A CELL LEFT EMPTY TAKES ITS SLOT'S FIGURE (`game/Data/SkillSlots.csv`): 100% damage for a Movement skill, 150% for a
Special, and 50 Fervour for an Ultimate.
Afterwards the editor step regenerates `DT_WeaponSkills`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reapply_void_last_skills_workbook as last  # noqa: E402

first, death = last.first, last.death
WORKBOOK, SKILLS_SHEET, SKILL_COLUMNS = last.WORKBOOK, last.SKILLS_SHEET, last.SKILL_COLUMNS
ApplyError, Write, VoidSkill, SPLINTERS = last.ApplyError, last.Write, last.VoidSkill, last.SPLINTERS

ROWS: tuple[VoidSkill, ...] = (
    VoidSkill("Dagger", "Support", "Hollow Edge",
              "For 8 seconds every hit you land lands on the same enemy again 1.5 seconds later, for 30% of its damage. "
              "The second hit does not repeat.",
              "Type.Buff, Stat.Offense.Global, Trigger.OnHit",
              "SelfBuff", "Duration=8; HitsAgainPercent=30; HitsAgainAfter=1.5",
              cooldown=8, mana=24),
    VoidSkill("Dagger", "Heavy", "Absent Cut",
              "Stab one enemy. The stab deals twice its damage from behind and splinters what it hits: " + SPLINTERS
              + ".",
              "Type.Strike, Type.Melee, Stat.Offense.Global, Keyword.DoT.VoidSplinter",
              "Strike", "Radius=2.5; Angle=60; MaxTargets=1; Ailment=VoidSplinter; MoreDamageFromBehind=100",
              cooldown=0, mana=8, damage=230, use_time=1.2),
    VoidSkill("Dagger", "Ultimate", "Under Its Skin",
              "Step inside the enemy nearest your aim, up to 10 meters away, a boss too. Nothing can touch you there. "
              "You can use nothing else while you are inside. "
              "Hold the key to stay inside, for up to 2 seconds; let go to cut your way out through its back. The enemy "
              "you were inside takes 400% weapon damage if you come out at once and up to 900% after 2 seconds, always "
              "as a blow from behind. Every other enemy within 6 meters of it takes 300%. The cooldown starts when you "
              "come out.",
              "Type.AOE.PointBlank, Type.Melee",
              "Movement", "Mode=Inside; Range=10; Radius=6; Duration=2; MinDamagePercent=400; MaxDamagePercent=900",
              cooldown=20, mana=150, damage=300),
    VoidSkill("Dagger", "Movement", "Slip Out",
              "Run up to 9 meters straight through enemies. You cannot be targeted while you run, and every enemy you "
              "pass is struck as though from behind.",
              "Type.Strike, Type.Melee, Keyword.Charge",
              "Movement",
              "Mode=Charge; Range=9; Duration=0.6; Radius=1.5; Untargetable=1; PassesThroughEnemies=1; RearHits=1",
              cooldown=3.8, mana=16),
    VoidSkill("Dagger", "Special", "Trade Places",
              "You and the enemy nearest your aim, up to 12 meters away, change places. It is struck and splintered: "
              + SPLINTERS + ". A boss cannot be moved, so you cannot trade places with one.",
              "Type.Melee, Keyword.DoT.VoidSplinter",
              "Movement", "Mode=Swap; Range=12; SwapsWithEnemy=1; Ailment=VoidSplinter",
              cooldown=4.4, mana=16),
)


def plan(book) -> list[Write]:
    """Every cell still to write. Empty for a workbook already holding the edit."""
    death.refuse_what_a_save_would_lose(book)
    return first.plan_skills(book[SKILLS_SHEET], ROWS)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)
    try:
        writes = plan(openpyxl.load_workbook(args.workbook)) if args.check else death.apply(args.workbook, plan)
    except ApplyError as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    for write in writes:
        print(f"{'to write' if args.check else 'wrote'}   {write.describe()}")
    print(f"{len(writes)} cells {'to write; nothing written' if args.check else 'written, and no other cell changed'}")
    if args.check or args.no_generate:
        return 0
    return subprocess.call([sys.executable, str(death.GENERATOR), "--workbook", str(args.workbook)],
                           cwd=death.REPO_ROOT)


if __name__ == "__main__":
    sys.exit(main())
