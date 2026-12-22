"""Write the Void weapon skills and the Singularity's class line into the design workbook, and regenerate the CSVs.

    python tools/reapply_void_skills_workbook.py              # write the cells, then run tools/generate_datatables.py
    python tools/reapply_void_skills_workbook.py --check      # say what would change, write nothing
    python tools/reapply_void_skills_workbook.py --workbook COPY.xlsx --no-generate    # a copy, nothing regenerated

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so the branch records its edit as this
file, run on whichever workbook development holds when the branch lands. It reuses the helpers of
`tools/reapply_death_skills_workbook.py`.

WHAT IT WRITES, the Void plan's step 1b.
- THE TEN STAFF AND WARHAMMER SKILLS, as the owner read them on 2026-12-21: "those skills look like they're gonna be a
  lot of fun". Their rows were in the sheet with nothing but the weapon, the damage type and the slot. The numbers are
  first guesses, not played. Every cooldown, every mana cost and the two Heavies' damage is what `tools/skill_costs.py`
  and `tools/skill_damage.py` answer; the rest are judgements beside the nearest written skill. The two Use Times are
  Compel's for Crush and Earthquake's for Fault.
- THE SINGULARITY'S SIX CLASS STATS, decided by the coordinating session on 2026-12-21 under the owner's delegation of
  unstated numbers. `docs/DECISIONS.md` has the reasons. A Void character with no point spent stands on this line.

A CELL LEFT EMPTY TAKES ITS SLOT'S FIGURE (`game/Data/SkillSlots.csv`): 100% damage for a Movement skill, 50 Fervour for
an Ultimate. Dent states its 100% because the Special slot's figure is 150%.

WHAT IT REFUSES: a workbook holding formulas, charts or images; a row missing or found twice; and a cell holding
neither nothing nor what this writes, which means somebody else changed it. It reads the file back and refuses if any
other cell changed. Run on a workbook already carrying the edit, it writes nothing.
Afterwards the editor step regenerates `DT_WeaponSkills` and `DT_ClassStats`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys
from typing import NamedTuple

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reapply_death_skills_workbook as death  # noqa: E402

WORKBOOK = death.WORKBOOK
SKILLS_SHEET = death.SKILLS_SHEET
ApplyError, Write = death.ApplyError, death.Write
DAMAGE_TYPE = "Void"
USE_TIME = "Use Time"
SKILL_COLUMNS = (death.WEAPON, death.DAMAGE, death.SLOT, death.NAME, death.DESCRIPTION, death.TAGS, death.SHAPE,
                 death.PARAMS, death.DAMAGE_PERCENT, death.COOLDOWN, death.MANA, USE_TIME)
CLASS_SHEET = "Class Stats"
CLASS_COLUMNS = ("Class", "Stat", "Base", "Per Level")


class VoidSkill(NamedTuple):
    weapon: str
    slot: str
    name: str
    description: str
    #: Without the weapon's and the element's tag, which every row carries, and the Slot tag, which the generator adds.
    tags: str
    shape: str
    params: str
    cooldown: float
    mana: float
    damage: float | None = None
    use_time: float | None = None

    @property
    def label(self) -> str:
        return f"{DAMAGE_TYPE} {self.weapon} {self.slot}"

    def cells(self) -> dict[str, object]:
        tags = f"Item.Weapon.{self.weapon}, Element.{DAMAGE_TYPE}, {self.tags}"
        return {death.NAME: self.name, death.DESCRIPTION: self.description, death.TAGS: tags, death.SHAPE: self.shape,
                death.PARAMS: self.params, death.DAMAGE_PERCENT: self.damage, death.COOLDOWN: self.cooldown,
                death.MANA: self.mana, USE_TIME: self.use_time}


ROWS: tuple[VoidSkill, ...] = (
    VoidSkill("Staff", "Support", "Gravity Well",
              "Open a well at a point up to 14 meters away. For 6 seconds it draws every enemy within 5 meters toward "
              "its center at a steady 1.2 meters a second, bosses too. Enemies in it are Crippled, moving and "
              "attacking 40% slower.",
              "Type.Spell, Type.Projectile, Type.Ranged, Type.AOE.PointBlank, Type.AOE.Persistent, Type.Debuff, "
              "Keyword.CC",
              "Projectile",
              "Range=14; Radius=5; Speed=0; GroundRadius=5; GroundDuration=6; GroundPercent=16.7; Effect=Cripple; "
              "EffectMagnitude=40; GroundPullSpeed=1.2",
              cooldown=6, mana=27),
    VoidSkill("Staff", "Heavy", "Crush",
              "Close a sphere of gravity on a point up to 14 meters away, striking every enemy within 2.5 meters of it "
              "and knocking each down for 1 second.",
              "Type.Spell, Type.Projectile, Type.Ranged, Type.AOE.PointBlank, Keyword.CC, Keyword.Stagger",
              "Projectile",
              "Range=14; Radius=2.5; Speed=0; Pierce=0; ForcedMovement=Knockdown; ForcedMovementDuration=1",
              cooldown=0, mana=12, damage=211, use_time=1.6),
    VoidSkill("Staff", "Ultimate", "No Way Out",
              "Choose a point up to 14 meters away. Every enemy within 10 meters of it is dragged to that point, struck "
              "for 350% weapon damage and knocked down for 2 seconds.",
              "Type.Spell, Type.Projectile, Type.Ranged, Type.AOE.PointBlank, Keyword.CC, Keyword.Stagger",
              "Projectile",
              "Range=14; Radius=10; Speed=0; Pierce=0; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
              "PullsToLandingPoint=1",
              cooldown=27.3, mana=205, damage=350),
    VoidSkill("Staff", "Movement", "Fold Space",
              "Blink up to 12 meters. Every enemy within 5 meters of where you left or where you arrive is struck and "
              "dragged 3 meters toward you.",
              "Type.Spell, Type.AOE.PointBlank, Keyword.CC",
              "Movement", "Mode=Blink; Range=12; Radius=5; ForcedMovement=Pull; ForcedMovementDistance=3",
              cooldown=4.4, mana=21),
    VoidSkill("Staff", "Special", "Shard Rain",
              "Loose eight shards over 2 seconds. Each flies at the nearest enemy within 12 meters for 25% weapon "
              "damage and splinters it: for 4 seconds it loses 1% of its current health every second. A higher attack "
              "speed looses more in that time.",
              "Type.Spell, Type.Projectile, Type.Ranged, Keyword.DoT.VoidSplinter",
              "Projectile",
              "Range=12; Radius=1; Speed=1800; Count=8; Duration=2; Interval=0.25; TargetMode=Nearest; "
              "Ailment=VoidSplinter",
              cooldown=1, mana=10, damage=25),
    VoidSkill("Warhammer", "Support", "Weight",
              "For 8 seconds every blow you land drags the enemies within 4 meters of the one you struck 2 meters "
              "closer to it. Each drag within 5 seconds of the last on the same enemy goes half as far.",
              "Type.Buff, Keyword.CC, Trigger.OnHit",
              "SelfBuff",
              "Duration=8; EveryBlow=1; ForcedMovement=Pull; ForcedMovementDistance=2; PullsNeighboursWithin=4",
              cooldown=8, mana=24),
    VoidSkill("Warhammer", "Heavy", "Fault",
              "Slam the ground, striking every enemy within 4 meters of you. One second later the same blow lands again "
              "in the same place, even if you have moved.",
              "Type.AOE.PointBlank, Type.Melee",
              "Strike", "Radius=4; Angle=360; StrikesAgainAfter=1",
              cooldown=0, mana=17, damage=135, use_time=2),
    VoidSkill("Warhammer", "Ultimate", "Fallen Moon",
              "Choose a point up to 8 meters away. Every enemy within 6 meters of it is dragged to it at once. 1.5 "
              "seconds later a moon lands there, striking every enemy within 6 meters for 450% weapon damage and "
              "knocking each down for 2 seconds. You can move while it falls.",
              "Type.AOE.PointBlank, Type.Projectile, Type.Ranged, Keyword.CC, Keyword.Stagger",
              "Projectile",
              "Range=8; Radius=6; Speed=0; CastDelay=1.5; ForcedMovement=Pull, Knockdown; ForcedMovementDuration=2; "
              "PullsToLandingPoint=1; PullsAtDelayStart=1",
              cooldown=28.1, mana=211, damage=450),
    VoidSkill("Warhammer", "Movement", "Gravity Drop",
              "Leap up to 9 meters. Every enemy within 5 meters of where you land is struck, dragged 2 meters toward "
              "you and knocked down for 1 second.",
              "Type.AOE.PointBlank, Keyword.CC, Keyword.Stagger, Type.Melee",
              "Movement",
              "Mode=Leap; Range=9; Radius=5; ForcedMovement=Pull, Knockdown; ForcedMovementDistance=2; "
              "ForcedMovementDuration=1",
              cooldown=3.8, mana=21),
    VoidSkill("Warhammer", "Special", "Dent",
              "Press a dent into the ground around you, striking every enemy within 4 meters. Each enemy struck takes "
              "10% increased damage from all sources for 5 seconds. The dent stays for 5 seconds: enemies in it take "
              "damage every second and are Crippled, moving and attacking 40% slower.",
              "Type.AOE.PointBlank, Type.AOE.Persistent, Type.Melee, Type.Debuff, Keyword.CC, Stat.Offense.Global",
              "Strike",
              "Radius=4; Angle=360; GroundRadius=4; GroundDuration=5; GroundPercent=20; Effect=Cripple; "
              "EffectMagnitude=40; DamageTakenIncreased=10; DamageTakenIncreasedDuration=5",
              cooldown=1.5, mana=15, damage=100),
)

#: (class, stat, level 1 base, gain per level). The Singularity stands beside the enemies it pulls together, so it has a
#: little more health than the default line and some armour, which two nodes of its tree increase; area is what it is
#: about; it walks slowly because enemies come to it. Every other stat is the `Default` line's.
CLASS_STATS: tuple[tuple[str, str, float, float], ...] = (
    ("Singularity", "max_health", 110, 16),
    ("Singularity", "max_mana", 60, 7),
    ("Singularity", "armor", 20, 2.5),
    ("Singularity", "crowd_control_resistance", 5, 0.1),
    ("Singularity", "area_of_effect", 110, 0),
    ("Singularity", "movement_speed", 3.8, 0),
)


def plan_skills(sheet, rows: tuple[VoidSkill, ...] = ROWS) -> list[Write]:
    """The Weapon Skills cells still to write for `rows`, each into a row the sheet already has. The last Void skills'
    script (`tools/reapply_void_last_skills_workbook.py`) passes its own."""
    at = death.header_of(sheet, SKILL_COLUMNS)
    writes = []
    for skill in rows:
        found = [row[0].row for row in sheet.iter_rows(min_row=2)
                 if (row[at[death.WEAPON] - 1].value, row[at[death.DAMAGE] - 1].value, row[at[death.SLOT] - 1].value)
                 == (skill.weapon, DAMAGE_TYPE, skill.slot)]
        if len(found) != 1:
            raise ApplyError(f"{SKILLS_SHEET!r} has {len(found)} {skill.label} rows, not one; refusing")
        for column, wanted in skill.cells().items():
            held = sheet.cell(found[0], at[column]).value
            if death.same(held, wanted):
                continue
            if not death.same(held, None):
                raise ApplyError(f"{skill.label}, {column} holds {held!r}, neither nothing nor {wanted!r}; somebody "
                                 "else changed it, so look at it by hand")
            writes.append(Write(SKILLS_SHEET, found[0], at[column], f"{skill.label}, {column}", held, wanted))
    return writes


def plan_class_stats(sheet) -> list[Write]:
    """The Class Stats rows still to add, below the sheet's last row. One already there must hold these figures."""
    at = death.header_of(sheet, CLASS_COLUMNS)
    next_row = death.last_row(sheet, at["Class"]) + 1
    writes = []
    for line in CLASS_STATS:
        held = [[sheet.cell(row[0].row, at[column]).value for column in CLASS_COLUMNS]
                for row in sheet.iter_rows(min_row=2)
                if (row[at["Class"] - 1].value, row[at["Stat"] - 1].value) == line[:2]]
        if len(held) > 1 or held and not all(map(death.same, held[0], line)):
            raise ApplyError(f"{CLASS_SHEET!r} holds {held} for {line}; somebody else changed it, so look at it by hand")
        if not held:
            writes += [Write(CLASS_SHEET, next_row, at[column], f"{line[0]} {line[1]}, {column}", None, value)
                       for column, value in zip(CLASS_COLUMNS, line, strict=True)]
            next_row += 1
    return writes


def plan(book) -> list[Write]:
    """Every cell still to write. Empty for a workbook already holding the edit."""
    death.refuse_what_a_save_would_lose(book)
    return plan_skills(book[SKILLS_SHEET]) + plan_class_stats(book[CLASS_SHEET])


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
