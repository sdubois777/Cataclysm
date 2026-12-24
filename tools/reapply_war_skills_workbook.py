"""Write the War weapon skills' shapes into the design workbook, and regenerate the CSVs. Issue #2972.

    python tools/reapply_war_skills_workbook.py              # write the cells, then run tools/generate_datatables.py
    python tools/reapply_war_skills_workbook.py --check      # say what would change, write nothing
    python tools/reapply_war_skills_workbook.py --workbook COPY.xlsx --no-generate    # a copy, nothing regenerated

WHY THIS EXISTS, as `tools/reapply_death_skills_workbook.py` (issue #2885) does: `docs/All_Things_Cataclysm.xlsx` is a
binary git cannot merge, so the branch records its edit as this script, run on whichever workbook development holds
when the branch lands. It reuses that script's helpers.

WHAT IT WRITES. The 61 War rows already hold their names, descriptions, tags and numbers; 53 have no Shape. Each row
here is found by its Weapon Type, Damage Type (War) and Slot, never by position, and gets:
- its Shape and Shape Params, ONLY when every code piece it needs is in `BUILT` (the plan's keys W1 to W11). A row still
  waiting keeps an empty Shape, so the game grants the "not designed yet" placeholder;
- the sentence the coordinating session's rulings of 2026-11-28 reword, as one fragment replaced by another;
- a Damage Percent cell changed by a ruling (Annihilator's 300 is its final hit, `FinalHitPercent=300`; its swings deal
  150% and Bladestorm's 195% since 2026-12-22, `tools/apply_many_hit_ultimates_2026_12_22.py`, and dealt 57.14% before);
- Shape Params an earlier run wrote and a later ruling replaces (`replaces`: Impaler and Snare Line, 2026-11-28);
- one tag of a weapon skill's Tags cell swapped for another in its place, every other tag kept (Snare Line's
  `Type.Deployable` became `Type.Trap`, 2026-11-28).
After a run that regenerates the CSVs it prints each regenerated line of `game/Data/WeaponSkills.csv` it touched.

WHAT IT REFUSES: a workbook holding formulas, charts or images; a War row missing or found twice; and a cell holding
neither what it held before nor what this writes, which means somebody else changed it. It reads the file back and
refuses if any other cell changed. Run on a workbook already carrying the edit, it writes nothing (its positive control).
Afterwards the editor step regenerates `DT_WeaponSkills`.
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
from typing import NamedTuple

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import reapply_death_skills_workbook as death  # noqa: E402

REPO_ROOT = death.REPO_ROOT
WORKBOOK = death.WORKBOOK
GENERATOR = death.GENERATOR
SKILLS_SHEET = death.SKILLS_SHEET
DAMAGE_TYPE = "War"
ApplyError = death.ApplyError

#: The code pieces this branch has built, by the plan's numbering (`.claude/windows/war_skills_plan.md`, accepted by the
#: coordinating session on 2026-11-28). Slice WS1: W1 `AilmentChance`, W2 `AilmentMagnitude`, W3 `ArmourRemoved`, W4
#: `DamageTakenIncreased`, W5 `Stagger`.
#: Slice WS2: W12, a blink away from the aim (`Backward=1`), accepted 2026-11-28.
#: And W10, `ScalingSource=Bleeding` (Blood Frenzy).
#: And W6, a self buff's `Grants=stat:kind:value, ...`, with Battle Rage's refill `KillRefreshesDuration=1` (both ruled by
#: the coordinating session 2026-11-28).
#: And W11, `SetsOffTrapsWithin=<metres>` on a Movement row that arrives at once (Cavalry Charge); `WallImpact`,
#: Haymaker's `WallImpactPercent`; and `ThrownRecall`, `DisarmsUntilRecalled` on a Projectile with the sword coming back by
#: itself after `GroundDuration`, and the ground it leaves laying `GroundAilment` (Sundering Throw). The plan's readings 10
#: and 11 and the two additions of its own section (b), accepted by the coordinating session 2026-11-28.
#: And W9, `Taunts=<seconds>` on a SelfBuff (Warcry), moved there from the plan's Strike and Aura by the coordinating
#: session's ruling of 2026-11-28: one row both taunts and buffs, where a Strike or an Aura would need a second shape for
#: the buff. And `HeavyArmour`, Sundering Arc's `MoreAgainstHeavilyArmoured` (the plan's "armoured bonus", reading (b)).
#: Slice WS3: W8, a trap that casts its own row (`PlacesTrap=1`, with `TriggerRadius` and `ArmingSeconds`), on a Strike
#: or a Projectile. Five of the plan's nine trap rows need nothing more; Vanishing Trap, Death by a Thousand Cuts, Grapple
#: and Artillery Barrage each need more than W8 and are not listed.
#: And the rest of slice WS3, by the owner's rulings of 2026-11-28 on Grapple ("Pull + mine (Rec.)") and Artillery Barrage
#: ("Build as written"): `LeftTrap`, a trap a row leaves beside what it does (`LeavesTrapAtDeparture=1` on a Movement,
#: `LeavesTrapWhereItLands=1` on a scattered rack, each with `TrapBlastRadius`), the coordinating session's shared piece A;
#: `CastDelay`, a cast resolved at a marked point after a delay, its shared piece B; and `Scatter`, a rack thrown over
#: the marked area (`ScatterRadius`). Vanishing Trap and Worldbreaker share A and B and need more; they are not listed.
#: Slice WS4a, by the WS4 plan's numbering (`.claude/windows/ws4_plan.md`, accepted by the coordinating session 2026-11-29
#: under the owner's "Build all as written"): P1, `cannot_walk` in `Grants` (Fortify); P2, a `Grants` entry's fourth part
#: `per=`, `when=` or `scope=`; P3, Iron Skin's shorter staggers -- built as `debuff_duration_taken` joining `Grants`,
#: scoped to `State.Staggered`, not the plan's new stat; P4, a stagger turned into a timed damage bonus
#: (`StaggerBecomesDamage`); P10, an execute and a stagger gated on health (`KillsBelowPercent`, `StaggerAbovePercent`);
#: P11, armour ignored (`ArmourIgnored`).
#: Slice WS4b: P5, blocked damage stored for the next attack (`StoresBlockedDamage`, Braced Guard); P6, a blocked hit
#: reflected (`ReflectsBlockedPercent`, Fortress); P7, figures a self buff lays on the allies near it at the cast
#: (`AllyRadius`, `AllySharePercent`, `AllyIncreasedDamage`, `AllyDamageTakenLess`, `AllyGadgetsOnly`; War Shout,
#: Fortress, Phalanx Stance); P8, the caster's gadgets' health raised for the buff (`GadgetHealthPercent`, Phalanx
#: Stance); P12, bonus damage on every hit of a share of maximum health (`HitBonusOfMaximumHealth`, Unchained Fury).
#: Slice WS4c: P9, a killing blow's gore laying an ailment (`OnDeath=Gore`, `OnDeathAilment`, Skull Splitter); P15, a
#: departure trap left only when the move passed an enemy (`DepartureTrapNeedsEnemyWithin`, Vanishing Trap); P16, a
#: left trap with its own life that strikes each enemy once (`TrapLifeSeconds`, `TrapStrikesEach`); P17, a left trap's
#: ailment (`TrapAilment`, `TrapAilmentMagnitude`); P18, a self buff's ring of traps (`LeavesTrapsInARing`,
#: `RingRadius`); P19, the ring's magnitude held while the buff runs (`TrapMagnitudeWhileBuffRuns`); P20, the ring's
#: standing traps set off as the buff ends (`TrapsGoOffAtEnd`) -- the last four Death by a Thousand Cuts'.
#: Slice WS4d: P13, a self buff raising a wall across its aim that shelters whoever stands behind it from the front
#: (`Terrain=Wall` read by a self buff, `WallSheltersPercent`, Shield Wall); P14, a self buff laying its row's ground at
#: its caster's feet and its `Effect` through it rather than on its caster (Smoke Bomb, no new key); P21, the caster held
#: still while a delayed cast waits out its delay (`HoldsDuringDelay`, Worldbreaker). With these every one of the WS4
#: plan's 21 pieces is built.
BUILT = frozenset({"W1", "W2", "W3", "W4", "W5", "W12", "W10", "W6", "W11", "WallImpact", "ThrownRecall", "W9",
                   "HeavyArmour", "W8", "LeftTrap", "CastDelay", "Scatter", "P1", "P2", "P3", "P4", "P10", "P11",
                   "P5", "P6", "P7", "P8", "P12", "P9", "P15", "P16", "P17", "P18", "P19", "P20", "P13", "P14", "P21"})
#: W12, a dash BACKWARD from where the player aims, joined during slice WS1: Recoil Dash's "propel yourself backward 6
#: meters". The existing Blink goes toward the aim, which would make a 6 m gap-closer, shorter than every Movement skill
#: before it, and three enemy designs are measured against the shortest gap-closer (`test_enemy_abilities.py`).
#: `WallImpact` and `ThrownRecall` are the two small additions the plan's section (b) names for Haymaker and Sundering
#: Throw without a W number.
#: `HeavyArmour` is a third such addition, Sundering Arc's bonus, which the plan's WS2 row names without a W number.
#: `LeftTrap`, `CastDelay` and `Scatter` are slice WS3's pieces for Grapple and Artillery Barrage, named above.
#: P1 to P21 are the WS4 plan's 21 new pieces, by its section 1; the slices after WS4a build the rest.
KNOWN_PIECES = frozenset({f"W{n}" for n in range(1, 13) if n != 7}
                         | {"WallImpact", "ThrownRecall", "HeavyArmour", "LeftTrap", "CastDelay", "Scatter"}
                         | {f"P{n}" for n in range(1, 22)})

WEAPON, DAMAGE, SLOT = "Weapon Type", "Damage Type", "Slot"
DESCRIPTION, SHAPE, PARAMS, DAMAGE_PERCENT = "Skill Description", "Shape", "Shape Params", "Damage Percent"
NAME = "Skill Name"
TAGS = "Tags"
#: The generated table, read back after a run so the rows it regenerated are printed beside the cells written.
WEAPON_SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

#: TWO SKILLS RENAMED BY THE OWNER, 2026-11-28, verbatim: "Rename them, your call". The names are the coordinating
#: session's choice, checked against game/Data and docs on development (no match for either). The War Fist Ultimate
#: shared its name with the Berserker keystone `Berserker_dw_ks_002`, which keeps "Unstoppable Force"; the War Warhammer
#: Ultimate was named "Cataclysm", the game's own name. (weapon, slot) -> (name before, name after). Row keys unchanged.
RENAMES: dict[tuple[str, str], tuple[str, str]] = {
    ("Warhammer", "Ultimate"): ("Cataclysm", "Worldbreaker"),
    ("Fist", "Ultimate"): ("Unstoppable Force", "Unchained Fury"),
}

#: "PHYSICAL" DROPPED FROM TEN WAR SENTENCES, issue #3042: the game has no physical damage type (decision #1001), so a
#: sentence must not name one. The coordinating session confirmed the ten on 2026-12-02, verbatim; each loses the word
#: "physical" and nothing else, as Armor Piercing Bolt's did. Impaler's and Snare Line's sentences, ruled verbatim in
#: slice WS3, are reopened for this word only. Shield Wall's "a physical barrier" is KEPT by the same ruling: there the
#: word means a solid wall that blocks bodies, not a damage type. Keyed by (weapon, slot), as `RENAMES` is, so a row no
#: entry of `ROWS` shapes (Bolt Turret and Ballista, written by `apply_war_gadget_reserves_2026_11_25.py`) is reached
#: too; (fragment before, fragment after). Applied after a row's own `reword`, on top of it.
PHYSICAL_DROPPED: dict[tuple[str, str], tuple[str, str]] = {
    ("Spear", "Heavy"): ("dealing heavy physical damage to every enemy in it",
                         "dealing heavy damage to every enemy in it"),
    ("Dagger", "Movement"): ("The trap deals physical damage and applies bleed.",
                             "The trap deals damage and applies bleed."),
    ("Warhammer", "Special"): ("The stone deals crushing physical damage in a 4 meter radius on impact",
                               "The stone deals crushing damage in a 4 meter radius on impact"),
    ("Crossbow", "Special"): ("dealing physical damage and applying bleed on each hit",
                              "dealing damage and applying bleed on each hit"),
    ("Dagger", "Special"): ("dealing heavy physical damage in a 3 meter blast radius",
                            "dealing heavy damage in a 3 meter blast radius"),
    ("Fist", "Special"): ("The bolas also deal physical damage on impact",
                          "The bolas also deal damage on impact"),
    ("Spear", "Special"): ("dealing enormous physical damage and pinning struck enemies",
                           "dealing enormous damage and pinning struck enemies"),
    ("Sword", "Special"): ("dealing physical damage and applying bleed",
                           "dealing damage and applying bleed"),
    ("Whip", "Special"): ("dealing a burst of physical damage and applying bleed",
                          "dealing a burst of damage and applying bleed"),
    ("2H Crossbow", "Ultimate"): ("dealing catastrophic physical damage in a 6 meter radius",
                                  "dealing catastrophic damage in a 6 meter radius"),
}


class WarRow(NamedTuple):
    weapon: str
    slot: str
    shape: str
    params: str
    needs: tuple[str, ...] = ()
    #: A fragment of the sentence a ruling rewords, and what replaces it.
    reword: tuple[str, str] | None = None
    #: A Damage Percent cell a ruling changes: (before, after); None for an empty cell.
    damage: tuple[object, object] | None = None
    #: THE SHAPE PARAMS AN EARLIER RUN OF THIS SCRIPT WROTE AND A LATER RULING REPLACES, accepted as the cell's old value
    #: beside an empty one. Anything else in the cell is still somebody else's edit and refused.
    replaces: str | None = None
    #: ONE TAG OF A WEAPON-SKILL ROW'S TAGS CELL SWAPPED FOR ANOTHER IN ITS PLACE: (tag taken out, tag put in). Every
    #: other tag, its order and the text between them are kept byte for byte. The project's rule that Tags are not
    #: edited is the enchantments'; a weapon skill's Tags change here only by a ruling.
    tags: tuple[str, str] | None = None

    @property
    def works(self) -> bool:
        return all(piece in BUILT for piece in self.needs)


ROWS: tuple[WarRow, ...] = (
    # ---- DATA: an existing Shape with parameters is enough (ranges past 14 m cut to 14, ruled 2026-11-28).
    WarRow("2H Crossbow", "Heavy", "Projectile", "Range=14; Radius=0.5; Pierce=2; Speed=3000; Ailment=Bleed",
           reword=(", causing them to bleed for 10 seconds.", ", causing them to bleed.")),
    WarRow("2H Crossbow", "Movement", "Movement", "Mode=Blink; Range=6; Radius=2.5; Knockback=2; Backward=1",
           needs=("W12",)),
    WarRow("2H Crossbow", "Ultimate", "Projectile", "Range=14; Radius=6; Speed=1400; Arc=0.25; Ailment=Bleed",
           reword=("up to 20 meters away", "up to 14 meters away")),
    WarRow("Axe", "Movement", "Movement",
           "Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=2; MoreDamagePer=5; ScalingSource=Meter; "
           "Ailment=Bleed"),
    WarRow("Crossbow", "Support", "Projectile",
           "Range=12; Radius=5; Speed=0; GroundRadius=5; GroundDuration=4; GroundPercent=25; Effect=Cripple; "
           "EffectMagnitude=40",
           reword=("have their movement speed reduced by 40%.", "move and attack 40% slower.")),
    WarRow("Fist", "Movement", "Movement",
           "Mode=Charge; Range=10; Radius=2; Duration=1.1; Knockback=2; Immune=CrowdControl"),
    WarRow("Greataxe", "Special", "Projectile", "Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; Ailment=Bleed"),
    WarRow("Greatsword", "Movement", "Movement",
           "Mode=Leap; Range=10; Radius=4; Knockback=3; Effect=Cripple; EffectMagnitude=30; EffectDuration=2",
           reword=("leaves a shockwave that briefly slows enemies caught in it.",
                   "leaves a shockwave that makes enemies caught in it move and attack 30% slower for 2 seconds.")),
    WarRow("Shield", "Movement", "Movement",
           "Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=1; MoreDamagePer=4; ScalingSource=Meter; "
           "Immune=Displacement, Stun"),
    WarRow("Sword", "Special", "Projectile",
           "Range=14; Radius=0.5; Speed=2400; Ailment=Bleed; Effect=Cripple; EffectMagnitude=30; EffectDuration=4",
           reword=("reducing their movement speed by 30% for 4 seconds.",
                   "making them move and attack 30% slower for 4 seconds.")),
    # ---- WS1's keys W1 to W5.
    WarRow("Axe", "Heavy", "Strike",
           "Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; AilmentChance=30; ArmourRemoved=20; "
           "ArmourRemovedDuration=8", needs=("W1", "W3")),
    WarRow("Axe", "Special", "Projectile",
           "Range=10; Radius=1; Speed=2000; Bounces=2; Ailment=Bleed; AilmentChance=40", needs=("W1",)),
    WarRow("Fist", "Special", "Projectile",
           "Range=12; Radius=1; Speed=2000; ForcedMovement=Pin; ForcedMovementDuration=3; Ailment=Bleed; "
           "AilmentChance=40", needs=("W1",)),
    WarRow("Greataxe", "Movement", "Movement", "Mode=Leap; Range=10; Radius=5; Ailment=Bleed; Stagger=1",
           needs=("W5",)),
    # ANNIHILATOR: the 300 is the final hit (ruled 2026-11-28), as Pyroclasm's. ITS SEVEN SWINGS DEAL 150% EACH
    # since 2026-12-22 (the owner, 2026-12-21: 450% for every second). Until then they shared the Ultimate's 400%,
    # 57.14% a swing (issue #3019, ruled by the coordinating session 2026-12-02, reopening its ruling of 2026-11-28
    # that each tick takes the slot's figure): spread over the whole cast as Living Pyre's 66.67% a pulse is over its six.
    # A 3 s spin at 0.5 s swings at once and six times after (`UCataclysmStrikeSkill::RepeatsInTheSpin`). The cell held
    # 300 until 2026-11-28 and was emptied then; this writes it only from empty.
    # A JUDGEMENT, KEPT BY THE COORDINATING SESSION ON 2026-12-02: the swings shared the 400% and the closing hit kept
    # its own 300%, so a cast was about 700% for Pyroclasm and Annihilator and 400% for Bladestorm, against Requiem's
    # 375% to 500% (250%, 1% more for each Fervour spent, 50 to 100 Fervour on a 100-point bar; at most 700%).
    WarRow("Greataxe", "Ultimate", "Strike",
           "Radius=3.5; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; FinalHitPercent=300; ArmourRemoved=5; "
           "ArmourRemovedDuration=6; ArmourRemovedCap=0", needs=("W3",), damage=(None, 150)),
    WarRow("Greatsword", "Ultimate", "Strike",
           "ChargeTime=1; Radius=8; Angle=360; ForcedMovement=Knockdown; ForcedMovementDuration=2; "
           "DamageTakenIncreased=40; DamageTakenIncreasedDuration=8", needs=("W4",)),
    WarRow("Sword", "Heavy", "Strike",
           "Radius=3; Angle=30; Ailment=Bleed; ArmourRemoved=15; ArmourRemovedDuration=8", needs=("W3",),
           reword=("that causes the target to bleed for 8 seconds. The wound reduces the target's armor by 15% for "
                   "the duration.",
                   "that causes the target to bleed. The wound reduces the target's armor by 15% for 8 seconds.")),
    # EARTHQUAKE (accepted 2026-11-28): the fissure is the Ground rider, 2 m for 5 s, a judgement.
    WarRow("Warhammer", "Heavy", "Strike",
           "Radius=6; Angle=360; GroundRadius=2; GroundDuration=5; GroundPercent=20; Stagger=0.5; ArmourRemoved=20; "
           "ArmourRemovedDuration=6", needs=("W3", "W5")),
    WarRow("Warhammer", "Special", "Projectile",
           "Range=12; Radius=4; Speed=1400; Arc=0.25; ArmourRemoved=25; ArmourRemovedDuration=8", needs=("W3",)),
    # BLOOD FRENZY (W10): "5% more damage for every enemy currently bleeding within 15 meters ... 10 seconds".
    WarRow("Greataxe", "Support", "SelfBuff", "Duration=10; Radius=15; MoreDamagePer=5; ScalingSource=Bleeding",
           needs=("W10",)),
    # BATTLE RAGE (W6): "increasing your damage by 15% and your attack speed by 20% for 8 seconds. Each kill during the
    # rage resets the duration." Both figures are "by N%" on a rating, so increased (the coordinating session's mapping).
    WarRow("Axe", "Support", "SelfBuff",
           "Duration=8; Grants=damage:increased:15,attack_speed:increased:20; KillRefreshesDuration=1",
           needs=("W6",)),
    # CAVALRY CHARGE (W11): "Sprint forward at high speed for up to 8 meters, impaling the first enemy in your path and
    # carrying them with you. On arrival, slam them into the ground -- any active trap within 3 meters of the landing
    # point is immediately triggered centered on the slammed enemy." The impaling and the carrying are Nail Down's: a
    # charge capped at one target that drags it to where the charge stops. A charge that arrives at once, which is
    # what W11 is heard on. Reading 11: skill traps only, through the existing set-off. AND IT RUNS ON PAST THE ENEMY WITH
    # IT since 2026-12-23 (`PassesThroughEnemies=1`, docs/DECISIONS.md); the cell before it is `replaces`.
    WarRow("Spear", "Movement", "Movement",
           "Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag; "
           "SetsOffTrapsWithin=3",
           needs=("W11",),
           replaces="Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; ForcedMovement=Drag; SetsOffTrapsWithin=3"),
    # HAYMAKER: "deals massive damage to a single target and knocks them back 4 meters. If the target hits a wall or
    # obstacle they take an additional 100% weapon damage from the impact." The Demonic Fist's Searing Hook's cone and
    # cap, with the impact.
    WarRow("Fist", "Heavy", "Strike", "Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100",
           needs=("WallImpact",)),
    # SUNDERING THROW: "Hurl your greatsword at a target location, dealing massive damage in a line as it travels and
    # embedding itself in the ground. Enemies that walk over the embedded sword take bleed damage. Recall the sword after
    # 5 seconds." Reading 10: it returns by itself at 5 s, the ground round the sword's GroundDuration. The 2 m round
    # the sword is a judgement, as Earthquake's fissure is; GroundPercent is 100 divided by GroundDuration (issue #361).
    # AND IT STILL LANDS AT THE TARGET LOCATION (`LandsAtAim=1`): the owner's ruling of 2026-12-02 sends every
    # straight-flying player projectile its whole range along the aim, and keeps placed areas landing at the cursor;
    # the coordinating session ruled this row, whose sentence says "at a target location", one of the five that keep
    # landing there. The cell before it is `replaces`.
    WarRow("Greatsword", "Special", "Projectile",
           "Range=12; Radius=1.5; Pierce=99; Speed=1800; LandsAtAim=1; GroundRadius=2; GroundDuration=5; "
           "GroundPercent=20; GroundAilment=Bleed; DisarmsUntilRecalled=1",
           needs=("ThrownRecall",),
           replaces=("Range=12; Radius=1.5; Pierce=99; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; "
                     "GroundAilment=Bleed; DisarmsUntilRecalled=1")),
    # WARCRY (W9 and W6): the coordinating session's ruling of 2026-11-28, the owner's "Accept, minions=allies". The
    # taunt, then a plain self buff: 20% less damage taken (a `more` of -20 on damage_taken, "less" being a multiplier of
    # its own) and 25% increased damage, both for the 5 seconds. The whole sentence is the ruling's, verbatim.
    WarRow("Warhammer", "Support", "SelfBuff",
           "Radius=10; Taunts=5; Duration=5; Grants=damage_taken:more:-20,damage:increased:25",
           needs=("W9", "W6"),
           reword=("Unleash a thunderous battle cry that taunts all nearby enemies within 10 meters to focus their attacks "
                   "on you for 5 seconds. While taunted enemies are attacking you, you take 20% reduced damage and deal "
                   "25% increased damage against them.",
                   "Unleash a thunderous battle cry that taunts all enemies within 10 meters to attack you for 5 seconds. "
                   "For those 5 seconds you take 20% less damage and deal 25% increased damage.")),
    # SUNDERING ARC (reading (b), ruled 2026-11-28): only the last sentence is the ruling's. "Heavily armored" is an
    # archetype ArmorShare above 1.0 (`UCataclysmEnemyStrength::IsHeavilyArmoured`), not the target's live armour. The
    # wide cone, 4 m and 120 degrees, is copied from the Demonic Greataxe's Heavy (Molten Cleave), the same weapon's
    # same slot, a judgement; the bleed is the War rows' plain `Ailment=Bleed`.
    WarRow("Greataxe", "Heavy", "Strike", "Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20",
           needs=("HeavyArmour",),
           reword=("Armored enemies take an additional 20% damage from this attack.",
                   "Heavily armored enemies take 20% more damage from this attack.")),
    # ---- Slice WS3: W8, a trap that casts its own row. Placed at the caster's feet; armed after `ArmingSeconds`, the
    # machinery's 1 s where the sentence states none (a judgement); set off by the first enemy within `TriggerRadius`, the
    # machinery's 3 m where none is stated; it casts the row once and is used up. A Strike's trap strikes centred on the
    # enemy that set it off (Angle=360), unless it pulls or drags, when it strikes from the trap (ruled 2026-11-28); a
    # Projectile's fires from the trap at that enemy. "Heavy damage" is the slot's Damage Percent, as every War row's is.
    # "Walk over it" and "cross it" are read as a trigger radius of 1.5 m, the War rows' melee reach (Cavalry Charge, Whip
    # Movement), and a strike of 1 m capped at the one enemy: a judgement, kept by Gut Wire. Impaler and Snare Line were
    # reshaped by the rulings of 2026-11-28 below.
    # BOLT TRAP: "fires a bolt at the first enemy to enter its 3 meter detection radius, dealing heavy damage and pinning
    # them in place for 2 seconds." The bolt is Siege Bolt's, the same weapon's: Range 14, Radius 0.5, Speed 3000.
    WarRow("2H Crossbow", "Special", "Projectile",
           "PlacesTrap=1; TriggerRadius=3; Range=14; Radius=0.5; Speed=3000; ForcedMovement=Pin; "
           "ForcedMovementDuration=2", needs=("W8",)),
    # PROXIMITY MINE: "arms after 0.5 seconds and detonates when an enemy enters its trigger radius, dealing heavy
    # physical damage in a 3 meter blast radius and applying a bleed to all enemies caught in the explosion."
    WarRow("Dagger", "Special", "Strike", "PlacesTrap=1; ArmingSeconds=0.5; Radius=3; Angle=360; Ailment=Bleed",
           needs=("W8",)),
    # SNARE LINE, MADE DISTINCT FROM IMPALER by the owner's "Yes, make them distinct (Rec.)" and the coordinating
    # session's ruling of 2026-11-28; the sentence is the ruling's, verbatim. A 4 m trigger and a 4 m strike capped at one
    # target; the Pull moves before the Pin holds, as The Gathering's does (`ApplyForcedMovementTo`), and states no
    # `ForcedMovementDistance`, which is the whole way (`ApplyPullFrom`). A row trap that pulls casts FROM THE TRAP
    # (`ACataclysmMinion::RowTrapCastsFromItsEnemy`), so the haul is to the trap; the trap's step and the strike from the
    # trap both take the nearest enemy first, so the one dragged is the one that set it off. Its Tags cell carries
    # `Type.Trap` in place of `Type.Deployable` (a trap is not a gadget, 2026-10-07), every other tag kept.
    WarRow("Whip", "Special", "Strike",
           "PlacesTrap=1; TriggerRadius=4; Radius=4; Angle=360; MaxTargets=1; ForcedMovement=Pull,Pin; "
           "ForcedMovementDuration=3; Ailment=Bleed", needs=("W8",),
           reword=("Lay a whip trap along the ground that snaps up when triggered, grabbing the first enemy to cross it "
                   "and immobilizing them for 3 seconds while dealing a burst of physical damage and applying bleed.",
                   "Lay a whip trap on the ground. When an enemy comes within 4 meters, the whip lashes out, drags it "
                   "back to the trap and holds it there for 3 seconds, dealing a burst of physical damage and applying "
                   "bleed."),
           replaces=("PlacesTrap=1; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; ForcedMovement=Pin; "
                     "ForcedMovementDuration=3; Ailment=Bleed"),
           tags=("Type.Deployable", "Type.Trap")),
    # IMPALER, by the same ruling; the sentence is the ruling's, verbatim. Set off within 1.5 m, a strike of 2 m round
    # the enemy that set it off (Angle=360, no target cap: "every enemy in it"), pinning for 2 s. Centred on its enemy:
    # it does not pull.
    WarRow("Spear", "Heavy", "Strike",
           "PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2",
           needs=("W8",),
           reword=("Drive your spear into the ground with force, creating a spike trap that erupts from beneath the "
                   "first enemy to walk over it, dealing heavy physical damage and pinning them in place for 2 seconds.",
                   "Drive your spear into the ground with force, creating a spike trap. When an enemy walks over it, "
                   "spikes erupt in a 2 meter circle, dealing heavy physical damage to every enemy in it and pinning "
                   "them in place for 2 seconds."),
           replaces=("PlacesTrap=1; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; ForcedMovement=Pin; "
                     "ForcedMovementDuration=2")),
    # GUT WIRE: "instantly arming a close-range trap that triggers on the next enemy to cross it. The trap deals heavy
    # bleed damage and applies bleed at double its normal damage." Instantly arming is ArmingSeconds=0; double is W2's
    # AilmentMagnitude=2. A wire a metre ahead since 2026-12-23 (`tools/reapply_bug_batch_10_workbook.py`); at the feet until
    # then, as every other W8 trap is.
    WarRow("Dagger", "Heavy", "Strike",
           "PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; "
           "MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2", needs=("W8", "W2")),
    # ---- The rest of slice WS3: the owner's rulings of 2026-11-28 on the two Crossbow trap rows.
    # GRAPPLE ("Pull + mine (Rec.)"): the sentence becomes the ruling's, verbatim. "Pull yourself there" is a Charge that
    # arrives at once -- a straight swept move to the aimed point, the grappling line, striking what it crosses as every
    # Movement row strikes, 1.5 m either side, the narrowest player charge's (a judgement; the Hellhound's corridor is anchored to it) -- not a Leap (a rise and fall touching only where it lands) and
    # not a Blink (no travel at all). "A trip mine at your departure point" is shared piece A: a trap of a 3 m blast, the
    # Dagger's Proximity Mine's, at the point left, with the machinery's 3 m trigger and 1 s arming (both judgements).
    # AND IT PASSES THROUGH ENEMY BODIES ON THE WAY (`PassesThroughEnemies=1`), so it arrives where it was aimed: the
    # owner's report of 2026-12-02, "Grapple doesn't let you move past enemies, you just get stuck on the first one you
    # hit", ruled a defect against "pull yourself there" by the coordinating session that day. The cell before it is
    # `replaces`.
    WarRow("Crossbow", "Movement", "Movement",
           "Mode=Charge; Range=14; Radius=1.5; LeavesTrapAtDeparture=1; TrapBlastRadius=3; PassesThroughEnemies=1",
           needs=("LeftTrap",),
           replaces="Mode=Charge; Range=14; Radius=1.5; LeavesTrapAtDeparture=1; TrapBlastRadius=3",
           reword=("Fire a grappling bolt at a surface or enemy within 15 meters. If fired at a surface, you are instantly "
                   "pulled to that location and a trip mine is deployed at your departure point. If fired at an enemy, "
                   "they are pulled to you and land on any active trap at your location.",
                   # "STRIKING EVERY ENEMY ON YOUR WAY AND" since 2026-12-23: the coordinating session's ruling that the
                   # text names the strike (docs/DECISIONS.md).
                   "Fire a grappling bolt at a location within 14 meters and pull yourself there, striking every enemy on "
                   "your way and leaving a trip mine at your departure point.")),
    # ARTILLERY BARRAGE ("Build as written"): 20 m read as 14 m (the accepted reading 4), and the trap-limit sentence the
    # earlier ruling's "Mines from this ability reserve no Fervour"; the rest verbatim. The marked point is the aim clamped
    # to 14 m (shared piece B, `CastDelay=1`); 18 bolts thrown 0.166 s apart (the last at 2.82 s, within the 3 s) land at
    # once on the points of a 6 m circle round it -- Artillery Strike's 6 m blast, the same family's area, a judgement --
    # each striking 1.5 m round where it lands (a judgement) and leaving a mine of a 3 m blast, Proximity Mine's, armed at
    # once (`ArmingSeconds=0`) with the machinery's 3 m trigger. A row trap reserves no Fervour (W8). EACH BOLT AND EACH
    # MINE DEALS 22% (a judgement): 18 bolts are the Ultimate slot's 400% between them, as Butcher's Bill's thirty axes of
    # 14% are; at the slot's 400% each, one use would be eighteen Ultimates.
    WarRow("Crossbow", "Ultimate", "Projectile",
           "Range=14; Radius=1.5; Speed=0; CastDelay=1; Count=18; Duration=3; Interval=0.166; ScatterRadius=6; "
           "LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0",
           needs=("CastDelay", "Scatter", "LeftTrap"),
           reword=("Mark a target location up to 20 meters away. After a 1 second delay, rain down 18 explosive bolts on "
                   "the marked area over 3 seconds, each bolt deploying a proximity mine on landing. All mines are fully "
                   "armed immediately. Mines from this ability do not count towards your trap limit.",
                   "Mark a target location up to 14 meters away. After a 1 second delay, rain down 18 explosive bolts on "
                   "the marked area over 3 seconds, each bolt deploying a proximity mine on landing. All mines are fully "
                   "armed immediately. Mines from this ability reserve no Fervour. A higher attack speed rains down "
                   # THE LAST SENTENCE ADDED ON 2026-12-14 (tools/apply_attack_speed_intervals_2026_12_14.py).
                   "more in that time."),
           damage=(None, 22.0)),
    # ENTANGLE: one Cripple figure, 50 (ruled 2026-11-28).
    WarRow("Whip", "Support", "Debuff",
           "Range=10; MaxTargets=1; Effect=Cripple; EffectMagnitude=50; EffectDuration=5; DamageTakenIncreased=20; "
           "DamageTakenIncreasedDuration=5", needs=("W4",),
           reword=("reducing their movement speed by 60% and attack speed by 40% for 5 seconds.",
                   "making them move and attack 50% slower for 5 seconds.")),
    # ---- Slice WS4a (the WS4 plan, accepted 2026-11-29): the owner's "Build all as written" for Fortify, Iron Skin and
    # Combat Stance, and "Accept, minions=allies" for Executioner's Arc, Armor Piercing Bolt and Flaying Lash. Every
    # reworded sentence is the coordinating session's CONFIRMED SENTENCES of 2026-11-29, verbatim.
    # FORTIFY: "physical damage" read as damage from War skills (decision #1001: the game has no physical type), the
    # sentence reworded so it names no type that does not exist; "You cannot move" is walking (`cannot_walk`, P1), a
    # movement skill still allowed (a judgement). Each "by N%" on a rating is increased, as Battle Rage's.
    WarRow("2H Crossbow", "Support", "SelfBuff",
           "Duration=10; Grants=armor:increased:25,damage:increased:20:scope=Element.War,attack_speed:increased:50,"
           "cannot_walk:flat:1",
           needs=("W6", "P1", "P2"),
           reword=("Brace your crossbow and dig in, increasing your armor by 25% and your physical damage by 20% for 10 "
                   "seconds. You cannot move while braced but your attack speed is increased by 50%.",
                   "Brace your crossbow and dig in, increasing your armor by 25% and your damage from War skills by 20% "
                   "for 10 seconds. You cannot move while braced but your attack speed is increased by 50%.")),
    # COMBAT STANCE, as written: "increasing your block chance by 20%" is 20 points of block chance (a chance is already a
    # percentage), "reducing incoming damage by 10%" a `more` of -10 on damage taken, as Warcry's "less" is, and "bonus
    # damage equal to your current block chance percentage" 1% increased damage for each whole point of the Block Chance
    # attribute, read at each blow, the stance's own 20 included (P2's `per=`; judgements of the plan).
    WarRow("Sword", "Support", "SelfBuff",
           "Duration=8; Grants=block_chance:flat:20,damage_taken:more:-10,damage:increased:1:per=block_chance",
           needs=("W6", "P2")),
    # IRON SKIN, as written, by the coordinating session's reading of 2026-11-29: armour 30% increased; staggers on the
    # caster last 40% as long (`debuff_duration_taken` increased by -60, scoped to `State.Staggered`, P2 and P3); and a
    # stagger that would land is turned into 10% increased damage for 3 seconds ONLY WHILE THAT BONUS IS NOT RUNNING (P4).
    WarRow("Fist", "Support", "SelfBuff",
           "Duration=10; Grants=armor:increased:30,debuff_duration_taken:increased:-60:scope=State.Staggered; "
           "StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=3",
           needs=("W6", "P2", "P3", "P4")),
    # EXECUTIONER'S ARC, as written: a 180 degree cone of 4 m (Sundering Arc's reach, a judgement); a target the blow
    # leaves below 5% health is killed, never a boss (reading 9), judged after the blow; one above 90% before the blow is
    # staggered for 1.5 seconds (W5, P10).
    WarRow("Greatsword", "Heavy", "Strike", "Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90",
           needs=("W5", "P10")),
    # ARMOR PIERCING BOLT: the overcharge dropped (the owner's "Accept, minions=allies") and "physical" dropped (decision
    # #1001); the bolt is Siege Bolt's, the same family's: Range 14, Radius 0.5, Speed 3000 (a judgement).
    WarRow("Crossbow", "Heavy", "Projectile", "Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40",
           needs=("P11",),
           reword=("Fire a specially crafted bolt that ignores 40% of the target's armor, dealing heavy physical damage. "
                   "If the bolt hits a gadget or trap you own, it overcharges it — the next time that gadget or trap "
                   "fires it deals 50% bonus damage.",
                   "Fire a specially crafted bolt that ignores 40% of the target's armor, dealing heavy damage.")),
    # FLAYING LASH: Weaken in place of the disarm (the owner's "Accept, minions=allies"). One target up to 6 m away in a
    # 30 degree cone, Rending Strike's (a judgement); the bleed at double its normal damage is W2's `AilmentMagnitude=2`;
    # the Weaken is the Status Effects row's own figure for 2 seconds (no magnitude is stated).
    WarRow("Whip", "Heavy", "Strike",
           "Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2; Effect=Weaken; EffectDuration=2",
           needs=("W2",),
           reword=("Crack your whip with full force against a target up to 6 meters away, dealing heavy damage and "
                   "applying bleed at double its normal damage. The force of the blow also disarms the target, knocking "
                   "their weapon aside for 2 seconds.",
                   "Crack your whip with full force against a target up to 6 meters away, dealing heavy damage and "
                   "applying bleed at double its normal damage. The force of the blow also Weakens the target for 2 "
                   "seconds.")),
    # ---- Slice WS4b (the WS4 plan, accepted 2026-11-29): the owner's "Accept, minions=allies" for War Shout, Fortress and
    # Unchained Fury, and "Build all as written" for Phalanx Stance and Braced Guard. No sentence is reworded: each is
    # built as its current sentence says. MINIONS ARE ALLIES (the owner, 2026-11-28).
    # WAR SHOUT: "increases your damage by 20% and your armor by 15% for 10 seconds" is increased damage and armour, as
    # Battle Rage's "by N%" is; "Nearby allies within 10 meters also receive half the bonus" is 10% increased damage and
    # 7.5% increased armour on each ally within 10 m at the cast, for the 10 seconds (P7; judged at the cast, a judgement
    # of the plan, accepted).
    WarRow("Greatsword", "Support", "SelfBuff",
           "Duration=10; Grants=damage:increased:20,armor:increased:15; AllyRadius=10; AllySharePercent=50",
           needs=("W6", "P7")),
    # FORTRESS: "All incoming damage is reduced by 60%" is a `more` of -60 on damage taken, as Warcry's "less" is; "Plant
    # yourself and become an immovable fortress" is both walking refused (`cannot_walk`, P1) and immunity to being moved
    # (`Immune=Displacement`), the plan's recommendation (a judgement); "every blocked hit is reflected back at the attacker
    # for 500% of the blocked damage" is P6; "nearby allies within 6 meters take 30% less damage" is P7, the caster not
    # among them (it has the 60%).
    WarRow("Shield", "Ultimate", "SelfBuff",
           "Duration=5; Immune=Displacement; Grants=damage_taken:more:-60,cannot_walk:flat:1; ReflectsBlockedPercent=500; "
           "AllyRadius=6; AllyDamageTakenLess=30",
           needs=("W6", "P1", "P6", "P7")),
    # PHALANX STANCE, as written, by the coordinating session's ruled reading of 2026-11-29: "reducing incoming melee
    # damage by 25%" is a `more` of -25 on damage taken while the blow is a melee attack (P2's `when=`); "granting all
    # active gadgets within 10 meters +20% HP and +15% damage for 8 seconds" is, at the cast, each of the caster's gadgets
    # within 10 m raised to 1.2 times its own maximum health, its current health raised by the same amount and lowered to
    # the restored maximum at the end, never killing it (P8), and 15% increased damage on each one's own ability system
    # (P7). Its Tags cell carries Type.Deployable though it places nothing; left as it is for the coordinating session.
    WarRow("Spear", "Support", "SelfBuff",
           "Duration=8; Grants=damage_taken:more:-25:when=hit_is_melee_attack; AllyRadius=10; AllyGadgetsOnly=1; "
           "AllyIncreasedDamage=15; GadgetHealthPercent=20",
           needs=("W6", "P2", "P7", "P8"),
           # ITS TAGS LOSE Type.Deployable: it places nothing (the coordinating session's ruling, slice WS4b).
           tags=("Type.Deployable", "")),
    # BRACED GUARD, as written: "increasing your block chance to 100% for 3 seconds" is 100 flat points of block chance,
    # which blocks every blow (block chance has no cap and the roll is drawn below 100; it differs from "set to 100" only
    # against Overwhelm, a judgement); "Damage blocked during this time is stored and added to your next attack as bonus
    # damage up to a cap of 200% weapon damage" is P5, a store filled from what each block removed, held at 200% of weapon
    # damage as it fills, and spent whole on the next hit that is not a spell and not a tick, after the buff as well.
    WarRow("Shield", "Support", "SelfBuff",
           "Duration=3; Grants=block_chance:flat:100; StoresBlockedDamage=1; StoreCapPercent=200",
           needs=("W6", "P5")),
    # UNCHAINED FURY: "you cannot be stunned, slowed or knocked back" is `Immune=Stun, Slow, Displacement`; "Every hit deals
    # bonus damage equal to 10% of your maximum HP" is P12, the caster's maximum health, on every hit that is not a tick,
    # for the 6 seconds; "each punch has a 50% chance to apply bleed" is every blow the caster lands while it runs
    # (`EveryBlow=1`) rolling W1's 50% for a bleed (judgements of the plan, accepted).
    WarRow("Fist", "Ultimate", "SelfBuff",
           "Duration=6; Immune=Stun, Slow, Displacement; EveryBlow=1; Ailment=Bleed; AilmentChance=50; "
           "HitBonusOfMaximumHealth=10",
           needs=("W1", "P12")),
    # ---- Slice WS4c (the WS4 plan, accepted 2026-11-29): the owner's "Build all as written" for Skull Splitter, Vanishing
    # Trap and Death by a Thousand Cuts, and "Accept, minions=allies" for Bladestorm, whose sentence is the coordinating
    # session's CONFIRMED SENTENCES of 2026-11-29, verbatim. The other three sentences are unchanged.
    # SKULL SPLITTER, as written: "Wind up for 0.5 seconds" is a forced wind-up, `ChargeTime=0.5` with no
    # `MinDamagePercent`, which roots and cannot be let go early, as Warlord's Decree's channel is; "a single catastrophic
    # overhead blow dealing 500% weapon damage to a single target" is the cell's 500 and one target, in the Axe Heavy's
    # cone (Cleaving Blow's 2.5 m and 60 degrees, a judgement); "If the blow kills the target it explodes in a shower of
    # gore that applies bleed at 15 times its normal damage to all enemies within 5 meters" is P9, read off the killing
    # blow's record, the dying creature excluded, a tick passed over. The row states no `Ailment`: the sentence gives the
    # blow none, and the blow's own bleed could never land on what it killed (the plan's section 3, ruled).
    WarRow("Axe", "Ultimate", "Strike",
           "ChargeTime=0.5; Radius=2.5; Angle=60; MaxTargets=1; OnDeath=Gore; OnDeathAilment=Bleed; "
           "OnDeathAilmentMagnitude=15; OnDeathRange=5",
           needs=("P9",)),
    # VANISHING TRAP, as written, by the coordinating session's three ruled readings of 2026-11-29: a blink of 12 m (the
    # sentence's); "through or past an enemy" is an enemy within 1.5 m of the line from departure to arrival (P15); "for 4
    # seconds" is the trap standing 4 s from placement, armed at once (`ArmingSeconds=0`, P16); "triggers on any enemy that
    # walks over it" is each enemy struck once by a 1 m blast centred on it and capped to it, the trap staying until its
    # 4 s end (P16); "applies bleed" is the trap's own `TrapAilment` (P17). "Walks over it" is a trigger radius of 1.5 m,
    # Gut Wire's (a judgement, as WS3's). The blink states no `Radius`: "Instantly teleport" strikes nobody (a judgement).
    WarRow("Dagger", "Movement", "Movement",
           "Mode=Blink; Range=12; LeavesTrapAtDeparture=1; DepartureTrapNeedsEnemyWithin=1.5; TrapBlastRadius=1; "
           "TriggerRadius=1.5; ArmingSeconds=0; TrapLifeSeconds=4; TrapStrikesEach=1; TrapAilment=Bleed",
           needs=("LeftTrap", "P15", "P16", "P17")),
    # DEATH BY A THOUSAND CUTS, as written, by the coordinating session's ruling of 2026-11-29: five mines in a ring of
    # 3 m round the caster (a judgement), each Proximity Mine's 3 m blast and 0.5 s arming (judgements copied); "30%
    # increased evasion chance" for 5 s is W6's `evasion:increased:30`; a mine set off during the frenzy lays bleed at
    # double (P17, P19), and the mines still standing as it ends go off together at bleed's normal damage (P19, P20);
    # 80% DAMAGE A MINE, so the five come to the Ultimate slot's 400% (ruled, as Artillery Barrage's 22% a bolt).
    WarRow("Dagger", "Ultimate", "SelfBuff",
           "Duration=5; Grants=evasion:increased:30; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; "
           "ArmingSeconds=0.5; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1; "
           "TrapsGoOffAtEnd=1",
           needs=("W6", "LeftTrap", "P17", "P18", "P19", "P20"),
           damage=(None, 80.0)),
    # BLADESTORM: the sentence the coordinating session CONFIRMED on 2026-11-29, verbatim. "Channel to spin" is a spin of
    # a fixed 3 s striking every 0.5 s, Annihilator's (a judgement: the Strike spin is not held by the key); "within melee
    # range" is 3 m all round, the Sword Heavy's reach (a judgement); "removes 20% of the target's armor for 6 seconds, up
    # to 100%" is W3's stacking `ArmourRemoved=20` for 6 s with a cap of 5 stacks, which is the 100%.
    WarRow("Sword", "Ultimate", "Strike",
           "Radius=3; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; ArmourRemoved=20; ArmourRemovedDuration=6; "
           "ArmourRemovedCap=5",
           needs=("W3",),
           reword=("Each strike applies bleed. Enemies hit 5 or more times have all their armor stripped for 6 seconds.",
                   "Each strike applies bleed and removes 20% of the target's armor for 6 seconds, up to 100%."),
           # 195% A STRIKE since 2026-12-22, as Annihilator's 150% (the owner's ruling of 2026-12-21); 57.14% before.
           damage=(None, 195)),
    # ---- Slice WS4d (the WS4 plan, accepted 2026-11-29): the owner's "Build all as written" for Worldbreaker, and
    # "Accept, minions=allies" for Shield Wall, Smoke Bomb and Whirlwind of Steel, whose two reworded sentences are the
    # coordinating session's CONFIRMED SENTENCES of 2026-11-29, verbatim. Worldbreaker's and Shield Wall's are unchanged.
    # WORLDBREAKER, as written, by the coordinating session's ruling of 2026-11-29 ("Projectile Speed=0, Range=8,
    # CastDelay=1.5, HoldsDuringDelay=1, rooting the caster through IsHoldingACast; a death or a cancel resolves
    # nothing"): the point is marked at the press up to 8 m away (`Range=8`, shared piece B); "Channel for 1.5 seconds" is
    # the 1.5 s delay with the caster held still through it (P21), refusing no other skill (a judgement: Warlord's
    # Decree's channel refuses none); the impact lands at once at the point (`Speed=0`) in "a 8 meter radius"; "knocking
    # them down for 3 seconds" is `ForcedMovement=Knockdown` for 3; "instantly shattering the armor" is W3's
    # `ArmourRemoved=100` for 6 s, the Warhammer's armour clock (Earthquake's 6 s), laid as the impact lands so it does
    # not raise the impact itself (a judgement); "a persistent fissure that deals damage per second for 10 seconds" is the
    # Ground rider, 2 m (Earthquake's fissure) for 10 s at `GroundPercent=10`, 100 divided by 10 (the issue #361 rule).
    WarRow("Warhammer", "Ultimate", "Projectile",
           "Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=1; ForcedMovement=Knockdown; "
           "ForcedMovementDuration=3; ArmourRemoved=100; ArmourRemovedDuration=6; GroundRadius=2; GroundDuration=10; "
           "GroundPercent=10",
           needs=("CastDelay", "W3", "P21")),
    # SMOKE BOMB: the sentence the coordinating session CONFIRMED on 2026-11-29, verbatim, from its ruling of 2026-11-28
    # ("WHILE THE CLOUD LASTS", flat points). A self buff that lays its ground at the caster's feet (P14): the cloud is
    # the Ground rider, 5 m (Suppressing Fire's Cripple zone, the War Crossbow Support's, a judgement) for 3 s (the
    # sentence's 3 seconds, a judgement: the cloud and its Cripple last alike), carrying `Effect=Cripple` at 40 for 3 s
    # onto the enemies in it, never onto the caster; `GroundPercent=33.3` is the issue #361 rule's 100 divided by 3 (the
    # Support slot deals no damage, so the cloud hurts nobody); "+20% evasion chance while the cloud lasts" is W6's
    # `evasion:flat:20` for the buff's 3 s, the cloud's life.
    WarRow("Dagger", "Support", "SelfBuff",
           "Duration=3; GroundRadius=5; GroundDuration=3; GroundPercent=33.3; Effect=Cripple; EffectMagnitude=40; "
           "EffectDuration=3; Grants=evasion:flat:20",
           needs=("W6", "P14"),
           reword=("creating a cloud that blinds nearby enemies for 3 seconds and reduces their chance to hit you by "
                   "40%. While inside the cloud your evasion chance is increased by 20% and placing traps costs no "
                   "arming delay.",
                   "creating a cloud that Cripples enemies in it by 40% for 3 seconds, and you gain +20% evasion chance "
                   "while the cloud lasts.")),
    # SHIELD WALL, as written, by the owner's ruling of 2026-11-28 ("allies (minions) behind it, and the player if behind
    # it, take 50% less damage from the front"): a self buff that raises a wall at the cast (P13) -- `Terrain=Wall`, 4 m
    # long (a judgement of the plan), standing 8 s (the sentence's "lasts 8 seconds"), across the aim with its middle 1 m
    # in front of the caster (a judgement), which blocks movement and projectiles as Upthrust's ridge does -- and
    # `WallSheltersPercent=50`: the caster and its allies standing behind the wall's line, within its length and up to 5 m
    # behind it (a judgement), take 50% less from a blow struck from the far side of the line.
    WarRow("Shield", "Special", "SelfBuff",
           "Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50",
           needs=("P13",),
           # ITS TAGS LOSE Type.Deployable (the coordinating session's ruling, slice WS4d): the wall is terrain, not a
           # gadget minion, so the gadget rules -- the Fervour reserve, the gadget health and damage rows, Phalanx
           # Stance's buff -- must not reach it. No duration or terrain row keys on Type.Deployable.
           tags=("Type.Deployable", "")),
    # WHIRLWIND OF STEEL: the sentence the coordinating session CONFIRMED on 2026-11-29, verbatim, its Cripple of 30
    # Skirmish's figure (the coordinator's judgement). A spin of 4 s striking every 0.5 s (Annihilator's beat, a
    # judgement) all round to 7 m, each strike laying bleed and a Cripple of 30 for 1 s, two strikes' worth, so an enemy
    # in the zone stays Crippled and one that leaves it recovers a second later (a judgement).
    WarRow("Whip", "Ultimate", "Strike",
           "Radius=7; Angle=360; Duration=4; Interval=0.5; Ailment=Bleed; Effect=Cripple; EffectMagnitude=30; "
           "EffectDuration=1",
           reword=("Enemies that attempt to move through the zone take double damage.",
                   # "Enemies in the zone are Crippled by 30%." until 2026-12-22, when the sentence got its figures.
                   "Each lash applies bleed and Cripples by 30% for 1 second.")),
)


class Write(NamedTuple):
    sheet: str
    row: int
    column: int
    before: object
    after: object
    what: str

    def describe(self) -> str:
        return f"{self.what}: {self.before!r} -> {self.after!r}"


def check_rows() -> None:
    seen = set()
    for row in ROWS:
        key = (row.weapon, row.slot)
        if key in seen:
            raise ApplyError(f"War {row.weapon} {row.slot} is listed twice")
        seen.add(key)
        unknown = set(row.needs) - KNOWN_PIECES
        if unknown:
            raise ApplyError(f"War {row.weapon} {row.slot} needs unknown pieces {sorted(unknown)}")


def plan(book) -> list[Write]:
    check_rows()
    death.refuse_what_a_save_would_lose(book)
    sheet = book[SKILLS_SHEET]
    columns = death.header_of(sheet, (WEAPON, DAMAGE, SLOT, NAME, DESCRIPTION, TAGS, SHAPE, PARAMS, DAMAGE_PERCENT))
    found: dict[tuple[str, str], list[int]] = {}
    for cells in sheet.iter_rows(min_row=2):
        if cells[columns[DAMAGE] - 1].value == DAMAGE_TYPE:
            found.setdefault((cells[columns[WEAPON] - 1].value, cells[columns[SLOT] - 1].value), []).append(
                cells[0].row)
    writes: list[Write] = []
    for (weapon, slot), (name_before, name_after) in RENAMES.items():
        rows = found.get((weapon, slot), [])
        if len(rows) != 1:
            raise ApplyError(f"War {weapon} {slot} is in the sheet {len(rows)} time(s), not once")
        held = sheet.cell(rows[0], columns[NAME]).value
        if death.same(held, name_after):
            continue
        if not death.same(held, name_before):
            raise ApplyError(f"War {weapon} {slot} {NAME} holds {held!r}, neither {name_before!r} nor {name_after!r}")
        writes.append(Write(SKILLS_SHEET, rows[0], columns[NAME], held, name_after, f"War {weapon} {slot} {NAME}"))
    for row in ROWS:
        rows = found.get((row.weapon, row.slot), [])
        if len(rows) != 1:
            raise ApplyError(f"War {row.weapon} {row.slot} is in the sheet {len(rows)} time(s), not once")
        at = rows[0]
        name = f"War {row.weapon} {row.slot}"

        def cell(column: str, at: int = at) -> object:
            return sheet.cell(at, columns[column]).value

        wanted_shape, wanted_params = (row.shape, row.params) if row.works else (None, None)
        for column, wanted in ((SHAPE, wanted_shape), (PARAMS, wanted_params)):
            held = cell(column)
            if death.same(held, wanted):
                continue
            # A ROW STILL WAITING MAY HOLD NOTHING, AND A WORKING ROW MAY HOLD NOTHING OR ITS OWN VALUE, OR THE PARAMS A
            # LATER RULING REPLACES (`replaces`): anything else is somebody else's edit.
            superseded = row.replaces if column == PARAMS and row.works else None
            if not death.same(held, None) and not (superseded is not None and death.same(held, superseded)):
                raise ApplyError(f"{name} {column} holds {held!r}, neither empty nor {wanted!r}; refusing")
            writes.append(Write(SKILLS_SHEET, at, columns[column], held, wanted, f"{name} {column}"))
        if row.tags:
            taken_out, put_in = row.tags
            held = cell(TAGS) or ""
            pieces = held.split(",")
            names = [piece.strip() for piece in pieces]
            if not put_in:
                # A TAG TAKEN OUT AND NONE PUT IN (Phalanx Stance, the coordinating session's ruling: it places nothing,
                # so gadget rows keyed on Type.Deployable must not reach it). The tag and the comma before it go; the
                # text of every other tag is kept.
                if taken_out not in names:
                    pass
                elif names.count(taken_out) == 1:
                    at_index = names.index(taken_out)
                    kept = pieces[:at_index] + pieces[at_index + 1:]
                    if at_index == 0 and kept:
                        kept[0] = kept[0].lstrip()
                    writes.append(Write(SKILLS_SHEET, at, columns[TAGS], held, ",".join(kept), f"{name} {TAGS}"))
                else:
                    raise ApplyError(f"{name} {TAGS} holds {taken_out!r} more than once: {held!r}; refusing")
            elif put_in in names and taken_out not in names:
                pass
            elif names.count(taken_out) == 1 and put_in not in names:
                # IN ITS PLACE, THE TEXT AROUND IT KEPT: only the one tag's own characters change.
                at_index = names.index(taken_out)
                pieces[at_index] = pieces[at_index].replace(taken_out, put_in)
                writes.append(Write(SKILLS_SHEET, at, columns[TAGS], held, ",".join(pieces), f"{name} {TAGS}"))
            else:
                raise ApplyError(f"{name} {TAGS} holds neither {taken_out!r} once without {put_in!r} nor {put_in!r} "
                                 f"without {taken_out!r}: {held!r}; refusing")
        if row.reword:
            before_fragment, after_fragment = row.reword
            held = cell(DESCRIPTION) or ""
            # THE RULED SENTENCE, OR IT WITH "physical" DROPPED (issue #3042): Impaler's and Snare Line's WS3 rulings
            # are reopened for that word only, so their record here stays as ruled and the later removal is accepted.
            dropped = PHYSICAL_DROPPED.get((row.weapon, row.slot))
            after_without_physical = after_fragment.replace(*dropped) if dropped else after_fragment
            if (after_fragment in held or after_without_physical in held) and before_fragment not in held:
                pass
            elif held.count(before_fragment) == 1:
                writes.append(Write(SKILLS_SHEET, at, columns[DESCRIPTION], held,
                                    held.replace(before_fragment, after_fragment), f"{name} {DESCRIPTION}"))
            else:
                raise ApplyError(f"{name} {DESCRIPTION} holds neither the ruled sentence nor the one it rewords: "
                                 f"{held!r}")
        if row.damage:
            before_value, after_value = row.damage
            held = cell(DAMAGE_PERCENT)
            if not death.same(held, after_value):
                if not death.same(held, before_value):
                    raise ApplyError(f"{name} {DAMAGE_PERCENT} holds {held!r}, neither {before_value!r} nor "
                                     f"{after_value!r}; refusing")
                writes.append(Write(SKILLS_SHEET, at, columns[DAMAGE_PERCENT], held, after_value,
                                    f"{name} {DAMAGE_PERCENT}"))
    # ISSUE #3042: "physical" dropped from ten sentences, on top of any `reword` a row's entry already wrote to the
    # same cell (Artillery Strike's and Skirmish's), so the cell is written once with both.
    for (weapon, slot), (before_fragment, after_fragment) in PHYSICAL_DROPPED.items():
        rows = found.get((weapon, slot), [])
        if len(rows) != 1:
            raise ApplyError(f"War {weapon} {slot} is in the sheet {len(rows)} time(s), not once")
        at = rows[0]
        name = f"War {weapon} {slot}"
        pending = [index for index, write in enumerate(writes)
                   if write.row == at and write.column == columns[DESCRIPTION]]
        held = writes[pending[0]].after if pending else (sheet.cell(at, columns[DESCRIPTION]).value or "")
        if after_fragment in held and before_fragment not in held:
            continue
        if held.count(before_fragment) != 1:
            raise ApplyError(f"{name} {DESCRIPTION} holds neither the ruled sentence nor the one it rewords: {held!r}")
        if pending:
            earlier = writes[pending[0]]
            writes[pending[0]] = earlier._replace(after=held.replace(before_fragment, after_fragment))
        else:
            writes.append(Write(SKILLS_SHEET, at, columns[DESCRIPTION], held,
                                held.replace(before_fragment, after_fragment), f"{name} {DESCRIPTION}"))
    return writes


def apply(path: pathlib.Path = WORKBOOK) -> list[Write]:
    """Write the cells, read the file back, and answer what was written."""
    book = openpyxl.load_workbook(path)
    writes = plan(book)
    if not writes:
        return []
    before = death.snapshot(book)
    sheets_before = list(book.sheetnames)
    for write in writes:
        book[write.sheet].cell(write.row, write.column).value = write.after
    book.save(path)
    after_book = openpyxl.load_workbook(path)
    if after_book.sheetnames != sheets_before:
        raise ApplyError(f"the sheets changed: {sheets_before} became {after_book.sheetnames}")
    after = death.snapshot(after_book)
    changed = {key for key in set(before) | set(after) if before.get(key) != after.get(key)}
    intended = {(write.sheet, write.row, write.column) for write in writes}
    if changed != intended:
        raise ApplyError(f"the save changed {sorted(changed - intended)} and missed {sorted(intended - changed)}; "
                         "inspect the workbook")
    if plan(after_book):
        raise ApplyError("read back, the workbook still has cells to write; inspect it")
    return writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--check", action="store_true", help="report what would change and write nothing")
    parser.add_argument("--no-generate", action="store_true", help="edit the workbook and do not regenerate the CSVs")
    args = parser.parse_args(argv)
    try:
        if args.check:
            writes = plan(openpyxl.load_workbook(args.workbook))
            for write in writes:
                print(f"to write   {write.describe()}")
            print(f"{len(writes)} cells to write; nothing written")
            return 0
        writes = apply(args.workbook)
    except ApplyError as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    for write in writes:
        print(f"wrote      {write.describe()}")
    working = sum(1 for row in ROWS if row.works)
    print(f"wrote {len(writes)} cells, and no other cell changed. {working} of the {len(ROWS)} War rows listed have "
          f"their shape.")
    if args.no_generate:
        return 0
    status = subprocess.call([sys.executable, str(GENERATOR), "--workbook", str(args.workbook)], cwd=REPO_ROOT)
    if status == 0 and writes:
        print_regenerated_rows(writes)
    return status


def print_regenerated_rows(writes: list[Write]) -> None:
    """Print each generated CSV line whose workbook row a write touched, as the generator wrote it.

    A write names its row as "War <weapon> <slot> <column>"; the CSV names it by the generator's row name, the same
    words joined by underscores (`generate_datatables.row_name`), which is the line's first field.
    """
    places = [(row.weapon, row.slot) for row in ROWS] + list(RENAMES)
    touched = {place for place in places for write in writes
               if write.what.startswith(f"{DAMAGE_TYPE} {place[0]} {place[1]} ")}
    names = {re.sub(r"[^A-Za-z0-9]+", "_", f"{DAMAGE_TYPE}_{weapon}_{slot}").strip("_") for weapon, slot in touched}
    for line in WEAPON_SKILLS_CSV.read_text(encoding="utf-8").splitlines():
        if line.split(",", 1)[0] in names:
            print(f"regenerated {line}")


if __name__ == "__main__":
    sys.exit(main())
