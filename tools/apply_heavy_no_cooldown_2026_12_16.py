"""Write the Heavy skills' loss of their cooldowns into the design workbook, ruled 2026-12-16.

    python tools/apply_heavy_no_cooldown_2026_12_16.py
    python tools/apply_heavy_no_cooldown_2026_12_16.py --check

THE OWNER, 2026-12-16, chose "No cooldown, slower swing (Recommended)": Heavy skills lose their cooldowns, each takes
longer to use than a basic attack, attack speed shortens that time, and mana is repriced per use. The two Heavy traps,
Gut Wire and Impaler, follow the same rule since the owner's "The important thing to remember in aprgs is consistency.
Players shouldn't have to test and figure out every little thing, it creates frustration and confusion." the same day,
which removed the exception that had them keep their cooldowns. Then: "Make sure not every heavy attack has the same speed please.", and of
the table of per-skill speeds, "the heavy speed table looks fine, go ahead". This is the second of the two pull
requests; the first (#3376) rewrote the enchantments and the node that reset or cut a Heavy cooldown.

WHAT IT WRITES:

- SKILL SLOTS: a USE TIME column, added after the last: the Heavy 1.5, every other slot 1. The Heavy's Cooldown,
  Cooldown Lowest and Cooldown Highest become 0, its Mana Cost 12 (10 x 1.5 / 1.3, a typical weapon's attacks per
  second), and its Note says so.
- WEAPON SKILLS: a USE TIME column, added after Fervour Cost (the generator reads it fourteenth), and for each of the 38
  built Heavy rows (`HEAVY_ROWS`):
  - Use Time: the approved table's multiplier, 1.2 to 2.2.
  - Cooldown: 0, the two traps included.
  - Mana Cost: 10 x Use Time / the weapon's base attacks per second, rounded (`skill_costs`, the HEAVY rule).
  - Damage Percent, and a roll's or a ramp's ends in Shape Params, and the description sentence stating a figure: the
    per-skill damage method's figure with the row's budget made U x [H + (C - 1) x B] / C: Use Time U, the budget H,
    the seconds C of the cooldown it had, and the basic swings B that cooldown left room for
    (`skill_damage.use_time_factor`, `skill_damage.basic_swings_budget`, lambda pinned). A trap's C is the cooldown the
    method gives it as a damage row (1.5 s and 1.9 s), not its ruled trap figure (0.5 s and 1 s), as Mercy Stroke's is
    its priced 1.5 s. Cleaving Blow's Use Time is 1.4 and Mercy Stroke's 1.6, not the approved table's 1.7 and 1.8,
    so that the rule's figure for each fits the band's ceiling of 350 (the coordinating session, by the owner's
    delegation of 2026-12-16).
  - Mercy Stroke: `RefundsCooldown=Self` becomes `RefundsMana=1`, and "If the stroke kills, the sword is ready to strike
    again at once." becomes "If the stroke kills, its mana cost is refunded."
- ENCHANTMENTS and ENCHANTMENT EFFECTS: the two Heavy conversions' sentences (`CONVERSIONS`). Their row names are made
  from the first 48 characters, which do not change.
- `docs/Berserker_Class_Tree_Final.json`: the keystone's "at no cooldown cost" becomes "at no cost", byte for byte
  except those words. The PassiveNodes table is generated from it.

THE FIGURES ARE WRITTEN HERE AS LITERALS, before and after, so the script is a reword: each cell must hold the old value
or the new one; the old is written over, the new left alone, and anything else is refused and nothing is saved.
`tools/tests/test_apply_heavy_no_cooldown.py` checks the literals against the two methods. AFTER SAVING, IT READS THE
WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when
anything would be written; exit 2 is a refusal. `take_out` puts a copy back as it was, for tests. AFTERWARDS: run
`tools/generate_datatables.py`, then the editor step for the DataTable assets.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
from dataclasses import dataclass

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"
DOCS = REPO_ROOT / "docs"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import RulingError, _headers  # noqa: E402

USE_TIME = "Use Time"
#: Weapon Skills is read by position (`generate_datatables.weapon_skills`); Use Time is its fourteenth column.
WEAPON_SKILLS_USE_TIME_COLUMN = 14
WEAPON_SKILLS_LAST_BEFORE = "Fervour Cost"

#: The Skill Slots Heavy row: (column, before, after).
HEAVY_SLOT_CELLS = (
    ("Cooldown", 1.5, 0),
    ("Cooldown Lowest", 1, 0),
    ("Cooldown Highest", 4, 0),
    ("Mana Cost", 15, 12),
    ("Note", "The design calls it often the primary damage button, on a moderate cooldown.",
     "The design calls it often the primary damage button. It has no cooldown since 2026-12-16: one use takes 1.5 times "
     "its weapon's swing unless its row states its own Use Time, and attack speed shortens it."),
)
#: Each slot's Use Time: the Heavy 1.5, every other slot one swing.
SLOT_USE_TIMES = {"Heavy": 1.5}
OTHER_SLOT_USE_TIME = 1


@dataclass(frozen=True)
class HeavyRow:
    """One built Heavy row: its Use Time, and each cell it rewrites as (before, after)."""

    name: str
    use_time: float
    cooldown: tuple[float, float]
    mana: tuple[float, float]
    damage: tuple[float | None, float | None]
    params: tuple[str, str]
    description: tuple[str, str]

    def cells(self) -> dict[str, tuple[object, object]]:
        return {"Cooldown": self.cooldown, "Mana Cost": self.mana, "Damage Percent": self.damage,
                "Shape Params": self.params, "Skill Description": self.description}


HEAVY_ROWS = (
    HeavyRow('Quench', 1.4, cooldown=(1.6, 0), mana=(16, 11), damage=(232, 241),
             params=('Radius=3; Angle=90; Burn=1; ConsumeBurn=1; MoreDamagePer=50; ScalingSource=Consume',
                     'Radius=3; Angle=90; Burn=1; ConsumeBurn=1; MoreDamagePer=50; ScalingSource=Consume'),
             description=('Draw a burning cut across everything in front of you. Any enemy already alight has their fire consumed and takes 50% more damage for it, and the whole arc is set alight anew behind the blade.',
                          'Draw a burning cut across everything in front of you. Any enemy already alight has their fire consumed and takes 50% more damage for it, and the whole arc is set alight anew behind the blade.')),
    # NINE AFTER-VALUES ARE THOSE OF A LATER SCRIPT, `reapply_bug_batch_12_workbook` (2026-12-23), as Molten Cleave's below
    # follows its own: Sundering Arc (307 here, 309 from 2026-12-22), Siege Bolt, Cleaving Blow, Gut Wire, Rending Strike,
    # Flaying Lash, Gravetouch, Searing Lash and the roll of Wild Lash.
    HeavyRow('Sundering Arc', 1.8, cooldown=(1.8, 0), mana=(18, 14), damage=(250, 306),
             params=('Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20',
                     'Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20'),
             description=('Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, dealing massive damage and applying a bleed to each target hit. Heavily armored enemies take 20% more damage from this attack.',
                          'Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, dealing massive damage and applying a bleed to each target hit. Heavily armored enemies take 20% more damage from this attack.')),
    HeavyRow('Mercy Stroke', 1.6, cooldown=(4, 0), mana=(15, 12), damage=(281, 348),
             params=('Radius=2.5; Angle=60; MaxTargets=1; RefundsCooldown=Self',
                     'Radius=2.5; Angle=60; MaxTargets=1; RefundsMana=1'),
             description=('One slow, deliberate stroke at a single enemy for 281% weapon damage. If the stroke kills, the sword is ready to strike again at once.',
                          'One slow, deliberate stroke at a single enemy for 348% weapon damage. If the stroke kills, its mana cost is refunded.')),
    HeavyRow('Hollow Cut', 1.4, cooldown=(1.6, 0), mana=(16, 11), damage=(276, 285),
             params=('Radius=3; Angle=90; IncreasedDamagePer=1; ScalingSource=HealthMissing',
                     'Radius=3; Angle=90; IncreasedDamagePer=1; ScalingSource=HealthMissing'),
             description=('Cut across everything in front of you, deeper the hungrier you are: the blow deals 1% increased damage for every 1% of your maximum health you are missing.',
                          'Cut across everything in front of you, deeper the hungrier you are: the blow deals 1% increased damage for every 1% of your maximum health you are missing.')),
    HeavyRow('Siege Bolt', 1.8, cooldown=(1.9, 0), mana=(19, 14), damage=(253, 293),
             params=('Range=14; Radius=0.5; Pierce=2; Speed=3000; Ailment=Bleed',
                     'Range=14; Radius=0.5; Pierce=2; Speed=3000; Ailment=Bleed'),
             description=('Fire a massive bolt that punches through up to 3 enemies in a line, dealing enormous damage to each. The bolt leaves a wound on every enemy it passes through, causing them to bleed.',
                          'Fire a massive bolt that punches through up to 3 enemies in a line, dealing enormous damage to each. The bolt leaves a wound on every enemy it passes through, causing them to bleed.')),
    HeavyRow("Executioner's Arc", 1.8, cooldown=(1.9, 0), mana=(19, 14), damage=(223, 262),
             params=('Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90',
                     'Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90'),
             description=('Swing your greatsword in a wide horizontal arc, hitting all enemies in a 180 degree cone in front of you. Enemies below 5% HP are instantly killed. Enemies above 90% HP are staggered for 1.5 seconds.',
                          'Swing your greatsword in a wide horizontal arc, hitting all enemies in a 180 degree cone in front of you. Enemies below 5% HP are instantly killed. Enemies above 90% HP are staggered for 1.5 seconds.')),
    HeavyRow('Earthquake', 2.0, cooldown=(2.2, 0), mana=(22, 17), damage=(124, 144),
             params=('Radius=6; Angle=360; GroundRadius=2; GroundDuration=5; GroundPercent=20; Stagger=0.5; ArmourRemoved=20; ArmourRemovedDuration=6',
                     'Radius=6; Angle=360; GroundRadius=2; GroundDuration=5; GroundPercent=20; Stagger=0.5; ArmourRemoved=20; ArmourRemovedDuration=6'),
             description=('Slam your warhammer into the ground with tremendous force, sending a shockwave rippling outward in a 6 meter radius. Enemies caught in the shockwave are staggered for 0.5 seconds and have their armor reduced by 20% for 6 seconds. A fissure remains at the impact point dealing damage per second to enemies standing on it for 5 seconds.',
                          'Slam your warhammer into the ground with tremendous force, sending a shockwave rippling outward in a 6 meter radius. Enemies caught in the shockwave are staggered for 0.5 seconds and have their armor reduced by 20% for 6 seconds. A fissure remains at the impact point dealing damage per second to enemies standing on it for 5 seconds.')),
    HeavyRow('Cleaving Blow', 1.4, cooldown=(1.5, 0), mana=(15, 11), damage=(301, 326),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; AilmentChance=30; ArmourRemoved=20; ArmourRemovedDuration=8',
                     'Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; AilmentChance=30; ArmourRemoved=20; ArmourRemovedDuration=8'),
             description=("Deliver a savage overhead chop that deals heavy damage and reduces the target's armor by 20% for 8 seconds. The blow has a 30% chance to cause a deep bleed.",
                          "Deliver a savage overhead chop that deals heavy damage and reduces the target's armor by 20% for 8 seconds. The blow has a 30% chance to cause a deep bleed.")),
    HeavyRow('Backswing', 1.6, cooldown=(2, 0), mana=(20, 13), damage=(190, 191),
             params=('Radius=4.5; Angle=140; Burn=1; ChargeTime=2; MinDamagePercent=190; MaxDamagePercent=380; ChargeBreaksOn=Stagger',
                     'Radius=4.5; Angle=140; Burn=1; ChargeTime=2; MinDamagePercent=191; MaxDamagePercent=382; ChargeBreaksOn=Stagger'),
             description=('Draw the greatsword back and hold. Release at any time: the swing lands for 190% weapon damage at once, rising to 380% if you hold the full 2 seconds, and sets alight everything in a wide arc. You cannot move while holding, and being staggered loses the swing entirely.',
                          'Draw the greatsword back and hold. Release at any time: the swing lands for 191% weapon damage at once, rising to 382% if you hold the full 2 seconds, and sets alight everything in a wide arc. You cannot move while holding, and being staggered loses the swing entirely.')),
    HeavyRow('Erasure', 1.7, cooldown=(1.8, 0), mana=(18, 14), damage=(260, 301),
             params=('Radius=3.5; Angle=140; Ailment=VoidSplinter',
                     'Radius=3.5; Angle=140; Ailment=VoidSplinter'),
             description=('Sweep the greatsword through a wide arc, splintering everything it touches: for 4 seconds each loses 1% of its current health every second.',
                          'Sweep the greatsword through a wide arc, splintering everything it touches: for 4 seconds each loses 1% of its current health every second.')),
    HeavyRow('Armor Piercing Bolt', 1.4, cooldown=(1.5, 0), mana=(15, 10), damage=(304, 329),
             params=('Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40',
                     'Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40'),
             description=("Fire a specially crafted bolt that ignores 40% of the target's armor, dealing heavy damage.",
                          "Fire a specially crafted bolt that ignores 40% of the target's armor, dealing heavy damage.")),
    HeavyRow('Gravebell', 1.8, cooldown=(1.8, 0), mana=(18, 14), damage=(197, 240),
             params=('Radius=4.5; Angle=140; Ailment=Necrosis; Detonates=1; CommandStrike=1',
                     'Radius=4.5; Angle=140; Ailment=Necrosis; Detonates=1; CommandStrike=1'),
             description=('Swing the greatsword through a wide arc like a tolling bell, giving Necrosis to everything it strikes. Your dead answer the bell: every minion of yours the arc passes through explodes, and every other creature you command strikes the first enemy the arc hit, wherever it is standing.',
                          'Swing the greatsword through a wide arc like a tolling bell, giving Necrosis to everything it strikes. Your dead answer the bell: every minion of yours the arc passes through explodes, and every other creature you command strikes the first enemy the arc hit, wherever it is standing.')),
    HeavyRow('Gut Wire', 1.2, cooldown=(0.5, 0), mana=(6, 8), damage=(311, 284),
             params=('PlacesTrap=1; ArmingSeconds=0; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2',
                     # THE CELL SINCE 2026-12-23, `tools/reapply_bug_batch_10_workbook.py`.
                     'PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2'),
             description=('Slash a razor-thin tripwire across the ground directly in front of you, instantly arming a close-range trap that triggers on the next enemy to cross it. The trap deals heavy bleed damage and applies bleed at double its normal damage. Each trap it places reserves 5 Fervour while it stands.',
                          'Slash a razor-thin tripwire across the ground directly in front of you, instantly arming a close-range trap that triggers on the next enemy to cross it. The trap deals heavy bleed damage and applies bleed at double its normal damage. Each trap it places reserves 5 Fervour while it stands.')),
    HeavyRow('Haymaker', 1.7, cooldown=(1.5, 0), mana=(15, 12), damage=(234, 312),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100',
                     'Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100'),
             description=('Wind up and deliver a devastating hook that deals massive damage to a single target and knocks them back 4 meters. If the target hits a wall or obstacle they take an additional 100% weapon damage from the impact.',
                          'Wind up and deliver a devastating hook that deals massive damage to a single target and knocks them back 4 meters. If the target hits a wall or obstacle they take an additional 100% weapon damage from the impact.')),
    HeavyRow('Shield Bash', 1.5, cooldown=(1.5, 0), mana=(15, 13), damage=(249, 290),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5',
                     # THE CELL AND THE LAST SENTENCE SINCE 2026-12-23, `tools/reapply_bug_batch_10_workbook.py`.
                     'Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5; BlockedDamageWithin=3'),
             description=('Slam your shield into an enemy with full force, dealing damage and stunning them for 1.5 seconds. If you have blocked an attack in the last 3 seconds, the bash also deals bonus damage equal to the amount blocked.',
                          'Slam your shield into an enemy with full force, dealing damage and stunning them for 1.5 seconds. If you have blocked an attack in the last 3 seconds, the bash also deals bonus damage equal to the largest amount you blocked in that time.')),
    HeavyRow('Impaler', 1.6, cooldown=(1, 0), mana=(8, 12), damage=(204, 212),
             params=('PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2',
                     'PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2'),
             description=('Drive your spear into the ground with force, creating a spike trap. When an enemy walks over it, spikes erupt in a 2 meter circle, dealing heavy damage to every enemy in it and pinning them in place for 2 seconds. Each trap it places reserves 5 Fervour while it stands.',
                          'Drive your spear into the ground with force, creating a spike trap. When an enemy walks over it, spikes erupt in a 2 meter circle, dealing heavy damage to every enemy in it and pinning them in place for 2 seconds. Each trap it places reserves 5 Fervour while it stands.')),
    HeavyRow('Emberpierce', 1.2, cooldown=(1.5, 0), mana=(15, 8), damage=(280, 261),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Burn=1; MoreDamageFromBehind=40',
                     'Radius=2.5; Angle=60; MaxTargets=1; Burn=1; MoreDamageFromBehind=40'),
             description=('Drive the dagger into a single enemy and leave the heat behind in the wound, setting them alight. The strike deals 40% more damage from behind.',
                          'Drive the dagger into a single enemy and leave the heat behind in the wound, setting them alight. The strike deals 40% more damage from behind.')),
    HeavyRow('Rending Strike', 1.5, cooldown=(1.6, 0), mana=(16, 12), damage=(296, 328),
             params=('Radius=3; Angle=30; Ailment=Bleed; ArmourRemoved=15; ArmourRemovedDuration=8',
                     'Radius=3; Angle=30; Ailment=Bleed; ArmourRemoved=15; ArmourRemovedDuration=8'),
             description=("Drive your sword forward in a powerful lunge that pierces through the target, dealing heavy damage and applying a deep wound that causes the target to bleed. The wound reduces the target's armor by 15% for 8 seconds.",
                          "Drive your sword forward in a powerful lunge that pierces through the target, dealing heavy damage and applying a deep wound that causes the target to bleed. The wound reduces the target's armor by 15% for 8 seconds.")),
    HeavyRow('Gravepoint', 1.2, cooldown=(1.5, 0), mana=(15, 8), damage=(282, 263),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Ailment=Necrosis; MoreDamageFromBehind=40',
                     'Radius=2.5; Angle=60; MaxTargets=1; Ailment=Necrosis; MoreDamageFromBehind=40'),
             description=('Drive the dagger into a single enemy and leave the grave in the wound, inflicting Necrosis: for 10 seconds its regeneration and leech restore nothing, and what they would have restored is dealt to it as damage afterwards. The strike deals 40% more damage from behind.',
                          'Drive the dagger into a single enemy and leave the grave in the wound, inflicting Necrosis: for 10 seconds its regeneration and leech restore nothing, and what they would have restored is dealt to it as damage afterwards. The strike deals 40% more damage from behind.')),
    HeavyRow('Flaying Lash', 1.3, cooldown=(1.5, 0), mana=(15, 9), damage=(279, 279),
             params=('Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2; Effect=Weaken; EffectDuration=2',
                     'Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2; Effect=Weaken; EffectDuration=2'),
             description=('Crack your whip with full force against a target up to 6 meters away, dealing heavy damage and applying bleed at double its normal damage. The force of the blow also Weakens the target for 2 seconds.',
                          'Crack your whip with full force against a target up to 6 meters away, dealing heavy damage and applying bleed at double its normal damage. The force of the blow also Weakens the target for 2 seconds.')),
    HeavyRow('Carom', 1.6, cooldown=(2.5, 0), mana=(25, 13), damage=(174, 146),
             params=('Range=11; Radius=1.2; Bounces=3; Returns=1; Speed=2000; Burn=1; IncreasedDamagePer=20; ScalingSource=Bounce',
                     'Range=11; Radius=1.2; Bounces=3; Returns=1; Speed=2000; Burn=1; IncreasedDamagePer=20; ScalingSource=Bounce'),
             description=('Hurl your axe at an enemy up to 11 meters away. It glances from them to the next nearest and onward through three more, setting each one alight, then returns to your hand. Every enemy it touches after the first adds 20% to its damage.',
                          'Hurl your axe at an enemy up to 11 meters away. It glances from them to the next nearest and onward through three more, setting each one alight, then returns to your hand. Every enemy it touches after the first adds 20% to its damage.')),
    # MOLTEN CLEAVE'S AFTER-VALUES SINCE 2026-12-18: its line of slag across its arc and the damage that gives it,
    # written by `apply_molten_cleave_line_across_arc_2026_12_18` (186 and `GroundRadius=4` until then). The coordinating
    # session ruled that this script's recorded after-values follow, so it still agrees with the workbook it describes.
    HeavyRow('Molten Cleave', 1.8, cooldown=(1.8, 0), mana=(18, 14), damage=(151, 209),
             params=('Radius=4; Angle=120; Burn=1; GroundRadius=4; GroundDuration=6; GroundPercent=16.7',
                     'Radius=4; Angle=120; Burn=1; GroundRadius=1.5; GroundAcrossArc=1; GroundDuration=6; '
                     'GroundPercent=16.7'),
             description=('Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, setting each one alight. The arc drags a line of molten slag across the ground behind it that burns enemies standing in it for 6 seconds.',
                          'Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, setting each one alight. The arc drags a line of molten slag across the ground behind it that burns enemies standing in it for 6 seconds.')),
    HeavyRow('Grim Swath', 1.8, cooldown=(1.9, 0), mana=(19, 14), damage=(208, 244),
             params=('Radius=4; Angle=160; MoreDamagePer=0.5; ScalingSource=Fervour; MaxDamagePercent=364; KillFervour=2',
                     'Radius=4; Angle=160; MoreDamagePer=0.5; ScalingSource=Fervour; MaxDamagePercent=427; KillFervour=2'),
             description=('Mow a wide swath in front of you for 208% weapon damage, 1% more for every 2 Fervour you hold, to at most 364%. Every enemy it kills gives you 2 more Fervour.',
                          'Mow a wide swath in front of you for 244% weapon damage, 1% more for every 2 Fervour you hold, to at most 427%. Every enemy it kills gives you 2 more Fervour.')),
    HeavyRow('Reaping Arc', 1.7, cooldown=(1.9, 0), mana=(19, 13), damage=(252, 280),
             params=('Radius=7; Angle=120; Ailment=Necrosis',
                     'Radius=7; Angle=120; Ailment=Necrosis'),
             description=('Sweep the spear through a third of a circle in front of you, 7 meters deep, for 252% weapon damage, giving Necrosis to everything it strikes.',
                          'Sweep the spear through a third of a circle in front of you, 7 meters deep, for 280% weapon damage, giving Necrosis to everything it strikes.')),
    HeavyRow('Impale', 1.5, cooldown=(1.5, 0), mana=(15, 11), damage=(150, 190),
             params=('Radius=4; Angle=30; MaxTargets=1; Burn=1; ForcedMovement=Pin; ForcedMovementDuration=4; EffectMagnitude=30',
                     'Radius=4; Angle=30; MaxTargets=1; Burn=1; ForcedMovement=Pin; ForcedMovementDuration=4; EffectMagnitude=30'),
             description=('Drive the spear clean through an enemy up to 4 meters away and leave it standing in them, setting them alight and holding them in place for 4 seconds. While a target is pinned it takes 30% more damage from every source.',
                          'Drive the spear clean through an enemy up to 4 meters away and leave it standing in them, setting them alight and holding them in place for 4 seconds. While a target is pinned it takes 30% more damage from every source.')),
    HeavyRow('Searing Hook', 1.6, cooldown=(1.5, 0), mana=(15, 11), damage=(231, 287),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; Burn=1; IncreasedDamagePer=1; ScalingSource=HealthMissing',
                     'Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; Burn=1; IncreasedDamagePer=1; ScalingSource=HealthMissing'),
             description=('Wind up and deliver a devastating burning hook that deals massive damage to a single target, knocks them back 4 meters and sets them alight. The blow deals 1% increased damage for every 1% of your maximum health you are currently missing.',
                          'Wind up and deliver a devastating burning hook that deals massive damage to a single target, knocks them back 4 meters and sets them alight. The blow deals 1% increased damage for every 1% of your maximum health you are currently missing.')),
    HeavyRow('Septic Hook', 1.4, cooldown=(1.5, 0), mana=(15, 10), damage=(175, 197),
             params=('Radius=2.5; Angle=60; MaxTargets=1; Knockback=2; Ailment=Poison; Effect=Shred; EffectMagnitude=15',
                     'Radius=2.5; Angle=60; MaxTargets=1; Knockback=2; Ailment=Poison; Effect=Shred; EffectMagnitude=15'),
             description=('A rotting hook to a single enemy that knocks them back 2 meters, poisons them, and cuts their Pestilence resistance by 15 for 6 seconds.',
                          'A rotting hook to a single enemy that knocks them back 2 meters, poisons them, and cuts their Pestilence resistance by 15 for 6 seconds.')),
    HeavyRow('Gravetouch', 1.3, cooldown=(1.5, 0), mana=(15, 9), damage=(278, 278),
             params=('Radius=2; Angle=60; MaxTargets=1; Ailment=Bleed; OnDeath=Burst; BurstPercentOfMaximumHealth=10; OnDeathRange=4',
                     'Radius=2; Angle=60; MaxTargets=1; Ailment=Bleed; OnDeath=Burst; BurstPercentOfMaximumHealth=10; OnDeathRange=4'),
             description=('Lay a hand of grave-cold on one enemy and open a wound that Bleeds. If it dies while the wound still bleeds, it bursts, dealing 10% of its maximum health to every enemy within 4 meters.',
                          'Lay a hand of grave-cold on one enemy and open a wound that Bleeds. If it dies while the wound still bleeds, it bursts, dealing 10% of its maximum health to every enemy within 4 meters.')),
    HeavyRow('Malefice', 1.2, cooldown=(1.5, 0), mana=(15, 9), damage=(277, 258),
             params=('Range=14; Radius=1; Speed=2600; Burn=1; SpreadCurses=2',
                     'Range=14; Radius=1; Speed=2600; Burn=1; SpreadCurses=2'),
             description=('Snap a bolt of hellfire at an enemy up to 14 meters away, setting it alight and copying every curse it already carries onto the two nearest enemies.',
                          'Snap a bolt of hellfire at an enemy up to 14 meters away, setting it alight and copying every curse it already carries onto the two nearest enemies.')),
    HeavyRow('Hungering Soul', 1.3, cooldown=(1.5, 0), mana=(15, 10), damage=(275, 281),
             params=('Range=14; Radius=1; Speed=2600; Ailment=Necrosis; OnDeath=Leap; OnDeathRange=8; KillFervour=2',
                     'Range=14; Radius=1; Speed=2600; Ailment=Necrosis; OnDeath=Leap; OnDeathRange=8; KillFervour=2'),
             description=('Loose a hungering soul at an enemy up to 14 meters away. It lodges in it, giving it Necrosis, and when its host dies it tears free and flies into the nearest living enemy within 8 meters, again and again until nothing is left in reach. Every host it leaves dead gives you 2 Fervour.',
                          'Loose a hungering soul at an enemy up to 14 meters away. It lodges in it, giving it Necrosis, and when its host dies it tears free and flies into the nearest living enemy within 8 meters, again and again until nothing is left in reach. Every host it leaves dead gives you 2 Fervour.')),
    HeavyRow('Compel', 1.6, cooldown=(1.9, 0), mana=(19, 12), damage=(186, 195),
             params=('Range=14; Radius=1.5; Pierce=0; Speed=0; Burn=1; CommandStrike=1',
                     'Range=14; Radius=1.5; Pierce=0; Speed=0; Burn=1; CommandStrike=1'),
             description=('Drive a lance of hellfire through an enemy up to 14 meters away, setting it alight. Everything you command strikes that same enemy at once, wherever it happens to be standing.',
                          'Drive a lance of hellfire through an enemy up to 14 meters away, setting it alight. Everything you command strikes that same enemy at once, wherever it happens to be standing.')),
    HeavyRow('Marrow Lance', 2.2, cooldown=(2.7, 0), mana=(27, 17), damage=(132, 143),
             params=('Range=14; Radius=1.2; Pierce=99; Speed=2400; Ailment=Necrosis; Detonates=1',
                     'Range=14; Radius=1.2; Pierce=99; Speed=2400; Ailment=Necrosis; Detonates=1'),
             description=('Drive a lance of bone up out of the ground along a line up to 14 meters long, giving Necrosis to everything it passes. Every minion of yours on the line explodes.',
                          'Drive a lance of bone up out of the ground along a line up to 14 meters long, giving Necrosis to everything it passes. Every minion of yours on the line explodes.')),
    HeavyRow('Searing Lash', 1.3, cooldown=(1.6, 0), mana=(16, 9), damage=(290, 282),
             params=('Radius=5; Angle=45; Burn=1',
                     'Radius=5; Angle=45; Burn=1'),
             description=("Crack the whip out to 5 meters, setting alight everything it touches. The lash reaches further than any other one-handed weapon's heavy blow.",
                          "Crack the whip out to 5 meters, setting alight everything it touches. The lash reaches further than any other one-handed weapon's heavy blow.")),
    HeavyRow('Soul Lash', 1.3, cooldown=(1.6, 0), mana=(16, 9), damage=(233, 225),
             params=('Radius=5; Angle=45; Ailment=Necrosis; ForcedMovement=Pull; ForcedMovementDistance=2',
                     'Radius=5; Angle=45; Ailment=Necrosis; ForcedMovement=Pull; ForcedMovementDistance=2'),
             description=('Lash everything in a long, narrow cone up to 5 meters away, giving it Necrosis and dragging it 2 meters toward you.',
                          'Lash everything in a long, narrow cone up to 5 meters away, giving it Necrosis and dragging it 2 meters toward you.')),
    HeavyRow('Wild Lash', 1.3, cooldown=(1.6, 0), mana=(16, 9), damage=(None, None),
             params=('Radius=5; Angle=45; DamageRollMin=59; DamageRollMax=529',
                     'Radius=5; Angle=45; DamageRollMin=57; DamageRollMax=509'),
             description=('Crack the whip out to 5 meters. Nobody, you included, knows how hard it lands: anywhere from 59% to 529% weapon damage.',
                          'Crack the whip out to 5 meters. Nobody, you included, knows how hard it lands: anywhere from 57% to 509% weapon damage.')),
    HeavyRow('Sentence', 1.9, cooldown=(1.7, 0), mana=(17, 16), damage=(106, 184),
             params=('Radius=3.5; Angle=80; Knockback=2; Effect=Shred; EffectMagnitude=25',
                     'Radius=3.5; Angle=80; Knockback=2; Effect=Shred; EffectMagnitude=25'),
             description=('Bring the hammer down on everything in front of you, knocking them back 2 meters and laying bare their weakness: their Celestial resistance is cut by 25 for 6 seconds.',
                          'Bring the hammer down on everything in front of you, knocking them back 2 meters and laying bare their weakness: their Celestial resistance is cut by 25 for 6 seconds.')),
    HeavyRow('Molten Crush', 1.9, cooldown=(1.7, 0), mana=(17, 16), damage=(222, 300),
             params=('Radius=3.5; Angle=80; Knockback=3; Burn=1',
                     'Radius=3.5; Angle=80; Knockback=3; Burn=1'),
             description=('Bring the hammer down on everything in front of you, knocking them back 3 meters and setting them alight.',
                          'Bring the hammer down on everything in front of you, knocking them back 3 meters and setting them alight.')),
    HeavyRow('Coffin Nail', 1.3, cooldown=(1.5, 0), mana=(15, 10), damage=(297, 299),
             params=('Range=14; Radius=0.4; Pierce=0; Speed=3000; CritChanceAgainst=5; CritChanceAgainstMax=20; EffectDuration=4',
                     'Range=14; Radius=0.4; Pierce=0; Speed=3000; CritChanceAgainst=5; CritChanceAgainstMax=20; EffectDuration=4'),
             description=('Drive a coffin nail into the first enemy in a line up to 14 meters away. The nail stays in: for every nail an enemy carries, your critical strike chance against it is 5% higher, up to 4 nails, and they stay until 4 seconds pass without a new one.',
                          'Drive a coffin nail into the first enemy in a line up to 14 meters away. The nail stays in: for every nail an enemy carries, your critical strike chance against it is 5% higher, up to 4 nails, and they stay until 4 seconds pass without a new one.')),
)

#: The two Heavy conversions, (before, after): the trap (Enchantments Positive row 67) and the gadget (row 68). Ruled
#: 2026-12-16 (C): each runs once per Heavy use time.
CONVERSIONS = (
    ("Your heavy attack is converted into a placeable trap. When triggered, it fires your heavy attack at the nearest "
     "enemy. Scales off trap damage. All placed copies share the heavy attack cooldown.",
     "Your heavy attack is converted into a placeable trap. When triggered, it fires your heavy attack at the nearest "
     "enemy. Scales off trap damage. A copy is placed at most once per heavy attack use time."),
    ("Your heavy attack is converted into a deployable gadget that fires your heavy attack at the nearest enemy within "
     "range once per heavy attack cooldown. Scales off gadget damage.",
     "Your heavy attack is converted into a deployable gadget that fires your heavy attack at the nearest enemy within "
     "range once per heavy attack use time. Scales off gadget damage."),
)

#: The Berserker keystone's words, in its tree file.
BERSERKER_TREE = "Berserker_Class_Tree_Final.json"
BERSERKER_BEFORE = b"at your landing location at no cooldown cost."
BERSERKER_AFTER = b"at your landing location at no cost."


def _empty(value: object) -> object:
    return None if value == "" else value


def _same(a: object, b: object) -> bool:
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return float(a) == float(b)
    return a == b


class _Plan:
    """The writes a run would make, collected before any is made, and the report."""

    def __init__(self) -> None:
        self.writes: list[tuple[object, int, int, object]] = []
        self.tree: tuple[pathlib.Path, bytes] | None = None
        self.report: list[str] = []

    def reword(self, sheet, row: int, column: int, before: object, after: object, where: str) -> None:
        current = _empty(sheet.cell(row, column).value)
        if _same(current, after):
            return
        if _same(current, before):
            self.writes.append((sheet, row, column, after))
            self.report.append(f"{where}: {before!r} -> {after!r}")
            return
        raise RulingError(f"{where} is {current!r}, neither {before!r} nor {after!r}. Nothing was written")

    @property
    def pending(self) -> int:
        return len(self.writes) + (1 if self.tree else 0)


def _one_row(sheet, where: str, matches) -> int:
    found = [row for row in range(2, sheet.max_row + 1) if matches(row)]
    if len(found) != 1:
        raise RulingError(f"{where}: {len(found)} rows match; expected one. Nothing was written")
    return found[0]


def _use_time_column(sheet, plan: _Plan, column: int, backwards: bool, sheet_name: str) -> int | None:
    """The Use Time column at `column`: planned in going forwards, out going backwards. None when it is absent and is
    being taken out. Every other cell of the column must be empty before it is added."""
    header = _empty(sheet.cell(1, column).value)
    if backwards:
        if header is None:
            return None
        if header != USE_TIME:
            raise RulingError(f"{sheet_name} column {column} is {header!r}, not {USE_TIME!r}. Nothing was written")
        # THE HEADER GOES TOO, so the copy reads as the sheet did before the column: a blank Use Time on Skill Slots
        # would be refused by the generator.
        plan.writes.append((sheet, 1, column, None))
        plan.report.append(f"{sheet_name}: column {column} {USE_TIME!r} taken out")
        return column
    if header == USE_TIME:
        return column
    if header is not None or any(_empty(sheet.cell(row, column).value) is not None
                                 for row in range(2, sheet.max_row + 1)):
        raise RulingError(f"{sheet_name} column {column} is not empty. Nothing was written")
    plan.writes.append((sheet, 1, column, USE_TIME))
    plan.report.append(f"{sheet_name}: column {column} {USE_TIME!r} added")
    return column


def _plan(book, trees: pathlib.Path | None, backwards: bool = False) -> _Plan:
    """Every write, forwards (the ruling) or backwards (`take_out`)."""
    plan = _Plan()

    def reword(sheet, row, column, before, after, where):
        if backwards:
            before, after = after, before
        plan.reword(sheet, row, column, before, after, where)

    # SKILL SLOTS.
    slots = book["Skill Slots"]
    headers = _headers(slots)
    column = headers.get(USE_TIME)
    if column is None and backwards:
        use_time = None
    else:
        # AFTER THE LAST HEADER THAT HOLDS A VALUE, not after `max_column`: openpyxl still counts a column whose cells
        # were emptied, so a sheet `take_out` emptied would get the column one place further right.
        last = max((c for c in range(1, slots.max_column + 1) if _empty(slots.cell(1, c).value) is not None), default=0)
        use_time = _use_time_column(slots, plan, column or last + 1, backwards, "Skill Slots")
    for row in range(2, slots.max_row + 1):
        slot = _empty(slots.cell(row, headers["Slot"]).value)
        if slot is None:
            continue
        if use_time is not None:
            wanted = SLOT_USE_TIMES.get(slot, OTHER_SLOT_USE_TIME)
            reword(slots, row, use_time, None, wanted, f"Skill Slots {slot} {USE_TIME}")
        if slot == "Heavy":
            for name, before, after in HEAVY_SLOT_CELLS:
                reword(slots, row, headers[name], before, after, f"Skill Slots Heavy {name}")

    # WEAPON SKILLS.
    skills = book["Weapon Skills"]
    headers = _headers(skills)
    if skills.cell(1, WEAPON_SKILLS_USE_TIME_COLUMN - 1).value != WEAPON_SKILLS_LAST_BEFORE:
        raise RulingError(f"Weapon Skills column {WEAPON_SKILLS_USE_TIME_COLUMN - 1} is not "
                          f"{WEAPON_SKILLS_LAST_BEFORE!r}. Nothing was written")
    use_time = _use_time_column(skills, plan, WEAPON_SKILLS_USE_TIME_COLUMN, backwards, "Weapon Skills")
    name_column, slot_column = headers["Skill Name"], headers["Slot"]
    for each in HEAVY_ROWS:
        row = _one_row(skills, f"Weapon Skills {each.name!r}",
                       lambda r, n=each.name: skills.cell(r, name_column).value == n
                       and skills.cell(r, slot_column).value == "Heavy")
        if use_time is not None:
            reword(skills, row, use_time, None, each.use_time, f"Weapon Skills {each.name} {USE_TIME}")
        for name, (before, after) in each.cells().items():
            reword(skills, row, headers[name], before, after, f"Weapon Skills {each.name} {name}")

    # THE TWO CONVERSIONS, on both sheets that state the sentence.
    for sheet_name, column_name in (("Enchantments", "Positives"), ("Enchantment Effects", "Effect")):
        sheet = book[sheet_name]
        column = _headers(sheet)[column_name]
        for before, after in CONVERSIONS:
            row = _one_row(sheet, f"{sheet_name} {before[:48]!r}",
                           lambda r, b=before, a=after, s=sheet, c=column: s.cell(r, c).value in (b, a))
            reword(sheet, row, column, before, after, f"{sheet_name} row {row}")

    if trees is not None:
        before, after = (BERSERKER_AFTER, BERSERKER_BEFORE) if backwards else (BERSERKER_BEFORE, BERSERKER_AFTER)
        path = trees / BERSERKER_TREE
        raw = path.read_bytes()
        if raw.count(after) == 1 and before not in raw:
            pass
        elif raw.count(before) == 1 and after not in raw:
            plan.tree = (path, raw.replace(before, after))
            plan.report.append(f"{BERSERKER_TREE}: {before.decode()!r} -> {after.decode()!r}")
        else:
            raise RulingError(f"{BERSERKER_TREE} holds neither exactly one {before!r} nor exactly one {after!r}. "
                              "Nothing was written")
    return plan


def _write(path: pathlib.Path, trees: pathlib.Path | None, backwards: bool, check_only: bool) -> list[str]:
    book = openpyxl.load_workbook(path)
    plan = _plan(book, trees, backwards)
    if plan.pending and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        if plan.tree:
            plan.tree[0].write_bytes(plan.tree[1])
        # READ BACK: a fresh load of the saved files must need nothing more.
        again = _plan(openpyxl.load_workbook(path), trees, backwards)
        if again.pending:
            raise RulingError(f"read back after saving, {again.pending} change(s) are still pending")
    if not plan.pending:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{plan.pending} change(s) would be made; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.report)} change(s) made, and read back")
    return plan.report


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False, trees: pathlib.Path | None = DOCS) -> list[str]:
    """Write the ruling; return the report. The last line says whether anything was or would be written. `trees` is
    the folder holding the class tree files; None leaves them alone."""
    return _write(path, trees, backwards=False, check_only=check_only)


def take_out(path: pathlib.Path, trees: pathlib.Path | None = None) -> list[str]:
    """Put a workbook (and, given `trees`, the Berserker's tree file) back as they stood before this script, for
    tests. A copy that does not hold this script's edit is refused."""
    if not _plan(openpyxl.load_workbook(path), trees, backwards=True).pending:
        raise RulingError(f"{path.name} does not hold the Heavy no-cooldown edit; cannot take it out")
    return _write(path, trees, backwards=True, check_only=False)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--trees", type=pathlib.Path, default=DOCS, help="the folder holding the class tree files")
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check, trees=args.trees)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    return 1 if report[-1].endswith("(--check)") else 0


if __name__ == "__main__":
    sys.exit(main())
