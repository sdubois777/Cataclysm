"""Write the last Void weapon skills into the design workbook, and regenerate the CSVs: Fist, Spear, Wand and Whip.

    python tools/reapply_void_last_skills_workbook.py              # write the cells, then run tools/generate_datatables.py
    python tools/reapply_void_last_skills_workbook.py --check      # say what would change, write nothing
    python tools/reapply_void_last_skills_workbook.py --workbook COPY.xlsx --no-generate    # a copy, nothing regenerated

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so the branch records its edit as this
file, run on whichever workbook development holds when the branch lands. It writes and refuses what
`tools/reapply_void_skills_workbook.py`, the first ten skills' script, does, with that script's own functions.

WHAT IT WRITES: the ten Fist and Spear skills and the ten Wand and Whip skills the owner accepted on 2026-12-21. Their
rows were in the sheet with nothing but the weapon, the damage type and the slot. The numbers are first guesses, not
played.
- EVERY MANA COST, EVERY COOLDOWN AND EVERY HEAVY'S DAMAGE is what `tools/skill_costs.py` and `tools/skill_damage.py`
  answer, except Rip Away's 1.5 seconds and 15 mana: the method prices a 150% hit on one enemy at 0.8 seconds and 8 mana
  and does not count the health it gives back.
- THE FOUR USE TIMES are the ones the accepted mana costs come from: 1.4 for Beckon, as Septic Hook's; 1.5 for Lance of
  Nothing, as Impale's; 1.2 for Null Bolt, as Malefice's; and 1.3 for Crack Together, as Soul Lash's.
- MANY ARMS' 200% A LASH IS THE OWNER'S RULING of 2026-12-21: an Ultimate that strikes many times and keeps its user
  from attacking deals 450% for every second it lasts, here nine lashes in 4 seconds. Its cost is one hit's of 400% that
  reaches as many enemies, which the cost method answers for it (`skill_costs.PRICED_AS_ONE_HIT`).
- DREAD WHISPER STATES ITS 150%, the Special slot's figure, because a curse with an empty cell deals nothing.
- RIP AWAY CARRIES NO `Stat.Recovery` TAG: a skill tagged under it is a healing skill, and the owner's healing skills are
  Living Pyre and Blood Pyre alone (2026-10-09). What Rip Away gives back is leech.
- The rest are judgements beside the nearest written skill.

A CELL LEFT EMPTY TAKES ITS SLOT'S FIGURE (`game/Data/SkillSlots.csv`): 100% damage for a Movement skill, 150% for a
Special, 400% for an Ultimate, and 50 Fervour for an Ultimate.
Afterwards the editor step regenerates `DT_WeaponSkills`.
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reapply_void_skills_workbook as first  # noqa: E402

death = first.death
WORKBOOK, SKILLS_SHEET, SKILL_COLUMNS = first.WORKBOOK, first.SKILLS_SHEET, first.SKILL_COLUMNS
ApplyError, Write, VoidSkill = first.ApplyError, first.Write, first.VoidSkill
DAMAGE_TYPE = first.DAMAGE_TYPE

SPLINTERS = "for 4 seconds it loses 1% of its current health every second"

FIST_AND_SPEAR: tuple[VoidSkill, ...] = (
    VoidSkill("Fist", "Support", "Appetite",
              "For 8 seconds an enemy that your hit leaves below 10% of its health dies at once. A boss cannot die this "
              "way; your hits deal 10% more damage to a boss instead.",
              "Type.Buff, Stat.Offense.Global, Trigger.OnHit",
              "SelfBuff",
              "Duration=8; EveryBlow=1; KillsBelowPercent=10; Grants=damage:more:10:when=target_is_boss",
              cooldown=8, mana=24),
    VoidSkill("Fist", "Heavy", "Beckon",
              "Strike one enemy up to 5 meters away and drag it 3 meters toward you. The blow splinters it: " + SPLINTERS
              + ".",
              "Type.Strike, Type.Melee, Keyword.DoT.VoidSplinter, Keyword.CC",
              "Strike",
              "Radius=5; Angle=45; MaxTargets=1; Ailment=VoidSplinter; ForcedMovement=Pull; ForcedMovementDistance=3",
              cooldown=0, mana=10, damage=268, use_time=1.4),
    VoidSkill("Fist", "Ultimate", "Swallow",
              "One blow on one enemy for 400% weapon damage. If the blow leaves it below 25% of its health, it dies; a "
              "boss cannot die this way. If it dies, Swallow is ready again at once.",
              "Type.Strike, Type.Melee, Trigger.OnKill",
              "Strike", "Radius=2.5; Angle=60; MaxTargets=1; KillsBelowPercent=25; RefundsCooldown=Self",
              cooldown=12, mana=75, damage=400),
    VoidSkill("Fist", "Movement", "Pounce",
              "Leap up to 8 meters. Every enemy within 2.5 meters of where you land is struck and held in place for 2 "
              "seconds. A held enemy cannot move but can still attack.",
              "Type.AOE.PointBlank, Keyword.CC, Type.Melee",
              "Movement", "Mode=Leap; Range=8; Radius=2.5; ForcedMovement=Pin; ForcedMovementDuration=2",
              cooldown=3.6, mana=17),
    VoidSkill("Fist", "Special", "Rip Away",
              "Tear a piece out of one enemy. 20% of the damage it takes from the blow comes back to you as health over "
              "3 seconds.",
              "Type.Strike, Type.Melee",
              "Strike", "Radius=2.5; Angle=60; MaxTargets=1; LifeLeech=20",
              cooldown=1.5, mana=15),
    VoidSkill("Spear", "Support", "Long Dark",
              "For 8 seconds enemies more than 5 meters away from you take 25% more damage from your hits, and you take "
              "25% less damage from them.",
              "Type.Buff, Stat.Offense.Global, Stat.Defense.Global",
              "SelfBuff",
              "Duration=8; Grants=damage:more:25:when=target_beyond_metres/5,"
              "damage_taken:more:-25:when=attacker_beyond_metres/5",
              cooldown=8, mana=24),
    VoidSkill("Spear", "Heavy", "Lance of Nothing",
              "Thrust, and a dark line goes on through every enemy up to 14 meters ahead. Each enemy takes 20% more "
              "damage for every enemy the line struck before it, up to 100% more.",
              "Type.Projectile, Type.Ranged",
              "Projectile", "Range=14; Radius=1; Pierce=99; Speed=2600; MoreDamagePer=20; ScalingSource=Pierced",
              cooldown=0, mana=11, damage=137, use_time=1.5),
    VoidSkill("Spear", "Ultimate", "Axis",
              "Throw your spear into the ground up to 12 meters away, striking every enemy within 8 meters of it for "
              "300% weapon damage. For 6 seconds it draws every enemy within 8 meters toward it at a steady 3 meters a "
              "second, bosses too. Enemies there take damage every second and are Crippled, moving and attacking 40% "
              "slower.",
              "Type.Projectile, Type.Ranged, Type.AOE.PointBlank, Type.AOE.Persistent, Type.Debuff, Keyword.CC",
              "Projectile",
              "Range=12; Radius=8; Speed=0; Pierce=0; GroundRadius=8; GroundDuration=6; GroundPercent=16.7; "
              "Effect=Cripple; EffectMagnitude=40; GroundPullSpeed=3",
              cooldown=28.1, mana=211, damage=300),
    VoidSkill("Spear", "Movement", "Vanishing Point",
              "Blink up to 10 meters. Every enemy within 5 meters of where you left or where you arrive is struck and "
              "dragged to the place you left.",
              "Type.AOE.PointBlank, Keyword.CC, Type.Melee",
              "Movement", "Mode=Blink; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=1",
              cooldown=4, mana=21),
    VoidSkill("Spear", "Special", "Anchor",
              "Throw a spear up to 14 meters. The first enemy it reaches is struck and held in place for 2 seconds, and "
              "every other enemy within 4 meters of that enemy is dragged to it. A held enemy cannot move but can still "
              "attack.",
              "Type.Projectile, Type.Ranged, Keyword.CC",
              "Projectile",
              "Range=14; Radius=0.5; Speed=2400; ForcedMovement=Pull, Pin; ForcedMovementDuration=2; "
              "PullsNeighboursWithin=4",
              cooldown=0.9, mana=9),
)

#: Unmaking's and Dread Whisper's `Type.AOE.PointBlank` is of 2026-12-23, `tools/reapply_bug_batch_10_workbook.py`.
WAND_AND_WHIP: tuple[VoidSkill, ...] = (
    VoidSkill("Wand", "Support", "Unmaking",
              "Curse an enemy up to 14 meters away and up to 5 more within 4 meters of it. For 8 seconds each takes "
              "15% increased damage from all sources and deals 20% less damage.",
              "Type.AOE.PointBlank, Type.Spell, Type.Debuff, Stat.Offense.Global, Type.Ranged",
              "Debuff",
              "Range=14; Radius=4; MaxTargets=6; EffectDuration=8; Effect=Weaken; EffectMagnitude=20; "
              "DamageTakenIncreased=15; DamageTakenIncreasedDuration=8",
              cooldown=8, mana=36),
    VoidSkill("Wand", "Heavy", "Null Bolt",
              "Loose a bolt that flies through every enemy up to 14 meters ahead. Each one is struck and splintered: "
              + SPLINTERS + ".",
              "Type.Spell, Type.Projectile, Type.Ranged, Keyword.DoT.VoidSplinter",
              "Projectile", "Range=14; Radius=1; Pierce=99; Speed=2600; Ailment=VoidSplinter",
              cooldown=0, mana=9, damage=151, use_time=1.2),
    VoidSkill("Wand", "Ultimate", "Silence",
              "Strike every enemy within 12 meters for 350% weapon damage and silence each for 4 seconds, bosses too. "
              "A silenced enemy can use no ability but its basic attack.",
              "Type.Spell, Type.AOE.PointBlank, Keyword.CC",
              "Strike", "Radius=12; Angle=360; SilenceSeconds=4",
              cooldown=21.9, mana=164, damage=350),
    VoidSkill("Wand", "Movement", "Step Between",
              "Blink up to 10 meters. Every enemy within 3 meters of where you left or where you arrive is struck and "
              "silenced for 1.5 seconds, bosses too. A silenced enemy can use no ability but its basic attack.",
              "Type.Spell, Type.AOE.PointBlank, Keyword.CC",
              "Movement", "Mode=Blink; Range=10; Radius=3; SilenceSeconds=1.5",
              cooldown=4, mana=16),
    VoidSkill("Wand", "Special", "Dread Whisper",
              "Whisper to an enemy up to 14 meters away and up to 3 more within 4 meters of it. Each is struck for "
              "150% weapon damage and runs from you for 3 seconds. A boss is struck but does not run.",
              "Type.AOE.PointBlank, Type.Spell, Type.Debuff, Type.Ranged, Keyword.CC",
              "Debuff", "Range=14; Radius=4; MaxTargets=4; FearSeconds=3",
              cooldown=3, mana=14, damage=150),
    VoidSkill("Whip", "Support", "Grasping Dark",
              "Arms reach out of the floor around you for 8 seconds. Every second each enemy within 5 meters is "
              "Crippled, moving and attacking 40% slower, and splintered: " + SPLINTERS + ".",
              "Type.AOE.Aura, Type.Debuff, Keyword.DoT.VoidSplinter, Keyword.CC",
              "Aura", "Radius=5; Duration=8; Interval=1; Ailment=VoidSplinter; Effect=Cripple; EffectMagnitude=40",
              cooldown=8, mana=24),
    VoidSkill("Whip", "Heavy", "Crack Together",
              "Lash a narrow cone 5 meters ahead. Every enemy struck is dragged to the farthest enemy struck and "
              "splintered: " + SPLINTERS + ".",
              "Type.Strike, Type.Melee, Keyword.DoT.VoidSplinter, Keyword.CC",
              "Strike", "Radius=5; Angle=45; Ailment=VoidSplinter; ForcedMovement=Pull; PullsToFarthest=1",
              cooldown=0, mana=9, damage=224, use_time=1.3),
    VoidSkill("Whip", "Ultimate", "Many Arms",
              "Arms lash every enemy within 8 meters of you 9 times in 4 seconds, at once and then every half second, "
              "for 200% weapon damage a lash. Each lash drags what it hits toward you, bosses too: 2 meters the first "
              "time, and each drag within 5 seconds of the last half as far as the one before. A higher attack speed "
              "lashes more often in that time. You can use only movement skills and auras until it ends.",
              "Type.AOE.PointBlank, Type.Melee, Keyword.CC",
              "Strike", "Radius=8; Angle=360; Duration=4; Interval=0.5; ForcedMovement=Pull; ForcedMovementDistance=2",
              cooldown=31.3, mana=234, damage=200),
    VoidSkill("Whip", "Movement", "Dragged Under",
              "An arm pulls you under the floor and puts you down up to 12 meters away. Every enemy within 3 meters of "
              "you is taken along and set down around you, except a boss. Every enemy within 3 meters of where you "
              "left or where you arrive is struck.",
              "Type.AOE.PointBlank, Keyword.CC, Type.Melee",
              "Movement", "Mode=Blink; Range=12; Radius=3; TakesEnemiesAlong=1",
              cooldown=4.4, mana=16),
    VoidSkill("Whip", "Special", "Snatch",
              "Arms come up at a point up to 14 meters away. Every enemy within 3 meters of it is dragged to it, "
              "struck, held in place for 2 seconds and splintered: " + SPLINTERS + ". A held enemy cannot move but can "
              "still attack.",
              "Type.Projectile, Type.Ranged, Type.AOE.PointBlank, Keyword.DoT.VoidSplinter, Keyword.CC",
              "Projectile",
              "Range=14; Radius=3; Speed=0; Pierce=0; ForcedMovement=Pull, Pin; ForcedMovementDuration=2; "
              "PullsToLandingPoint=1; Ailment=VoidSplinter",
              cooldown=1.4, mana=14),
)

ROWS: tuple[VoidSkill, ...] = FIST_AND_SPEAR + WAND_AND_WHIP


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
