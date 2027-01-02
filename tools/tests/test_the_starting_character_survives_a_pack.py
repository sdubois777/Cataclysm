"""The character a player gets by pressing Play must win the fight in front of it.

WHY THIS FILE EXISTS. Issue #806. The project owner reported they could not
finish a dungeon floor. The character had 100 health, 1 health a second of
regeneration, no armour, no resistance, no block and no flat damage reduction,
against a pack of ten Imps dealing 100 damage a second between them.

Several things have been fixed since: the class stat line reaches the player
(#807), gear modifiers reach attributes, and life leech pays out (#905). Measured
on 2026-08-24 none of that was enough, for a reason nobody had looked at:
`Cataclysm.PlayerClass` defaulted to `Default`, which is the shared line every
class inherits a stat from when it states none of its own. That line carries no
defensive layer at all. Every character anyone had ever played sat on it, and it
is the only one of the four lines that loses the fight.

The console variable now defaults to the Ravager. This file is what stops that
being undone by accident, and what stops a class re-tune making the starting
character unplayable again without anybody noticing.

A NEW CHARACTER STARTS AT LEVEL 1 SINCE ISSUE #2744, AND LEVELS AS IT KILLS. The
guard on tier 1's creature damage, at the bottom of this file, walks that
character through the dungeons the first surge really makes, levelling as it
goes (issue #2749). The guard on each ring's tier 1 figure, after it, walks
every Bulwark and Sanctuary dungeon tier 1 campaigns clear, from the level the
character held when it entered. The Pillar's clears are all Cataclysm boss
dungeons, whose arenas hold no packs, so it has none to walk (issue #3037, S3). The sandbox's fixed pack in the first
tests is still fought at `DefaultLevel`, which stays the level of a character
nothing made or loaded.

WHAT IS MEASURED. A pack against one character, both dealing damage until one
side is gone, at difficulty tier 1. Modelled as a fight rather than compared as
two rates, because incoming damage falls as creatures die -- a rate comparison
says the character loses when they may out-kill the pack.

TWO FIGHTS, AND THE GUARDS USE THE OLDER ONE. `CORRECTIONS` lists what the
corrected fight (`CORRECTED_MODEL`, the coordinating session's rulings of
2026-12-16) changes: one action at a time, area skills reaching what their
shapes reach, the starting character's own skill rows and aura, critical
strikes, creature evasion, one potion, the game's groups and rarities in place
of ten Common Imps, creature shields refilling, creature modifiers, and a War
dungeon's floor fighting a War squad. The
guards in this file still fight the parallel fight described below, because the
game's tier 1 figures were set under it; `sim/analyse_opening.py` measures the
corrected one. THE CORRECTED FIGHT'S OWN LIMITS: a creature uses only its basic
attack, never its kind's skills; every creature stands in contact, a ranged one
too; the modifiers `MODELLED_MODIFIERS` leaves out do nothing; the timed
modifiers' clocks start with the fight, where the game starts them at spawn (a
judgement); Artillery Barrage's share of shells that land, `ARTILLERY_SHELL_HITS`,
is an estimate; and each floor is one pack fought from
full health and full mana, while the floor's experience is banked as half of
all its creatures.

THE OWNER'S GEAR IS A CHECK ON THE MODEL, NEVER A TARGET. The project owner,
2026-12-16: "make sure it remembers that my gear on most of my characters is
ridiculous and has a bunch of t7s and lvl 4+ gear so it shouldn't be used as the
measurement". A walk's `gear` multiplies the character's health and damage; read
from the owner's logs, it shows only whether the model reproduces the play those
logs record. A tier 1 figure is judged at gear level 0, or at a stated modest
dropped-gear level, and never at the owner's gear: it came from a crafting system
that is not in its final form.

THE PARALLEL FIGHT IS DELIBERATELY PESSIMISTIC, so that passing means something:

* All ten Imps are in contact from the first second and the character stands
  still and trades. A real pack arrives over time.
* Every skill is treated as single-target. Several designed Greataxe skills are
  area effects that would hit the whole pack.
* No critical strikes, and no potions.

WHAT IS LEFT OUT IN THE CHARACTER'S FAVOUR: an Imp's 25% evasion and its armour.
A skill's mana cost and the basic attack's mana on hit are the slot's level 100
figures scaled to the character's level, as `UCataclysmSkillSlots::ManaCostAtLevel`
scales them (issue #2749; until then this charged the level 100 figures at every
level, which overcharged a level 1 character about thirteen times). The starting
weapon's sub-type bonus counts against the Imps' health, as the game counts it.

WHAT IT READS RATHER THAN RESTATES. Every constant is parsed out of the C++ that
owns it and every table value out of the generated CSV, so a change to either
moves this measurement instead of leaving it asserting a stale number. A constant
that cannot be found fails the test rather than falling back to a literal.

THE READERS ARE PLAIN FUNCTIONS, WITH FIXTURES AROUND THEM, so
`sim/analyse_opening.py` runs this file's own fight and walk and the measurement
and the guard cannot part company.
"""

from __future__ import annotations

import contextlib
import csv
import functools
import io
import math
import pathlib
import random
import re
import runpy

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
EXPERIENCE_MODEL = REPO_ROOT / "sim" / "analyse_experience_curve.py"

#: Where each C++ constant lives, and the pattern that reads its value.
#: The name on the left is what this file calls it.
CONSTANTS: dict[str, tuple[pathlib.Path, str]] = {
    "starting_class": (
        SOURCE / "Character" / "CataclysmPlayerClassStats.cpp",
        r"StartingClassName\s*=\s*TEXT\(\"([^\"]+)\"\)"),
    "shared_line": (
        SOURCE / "Character" / "CataclysmClassStats.cpp",
        r"DefaultClassName\s*=\s*TEXT\(\"([^\"]+)\"\)"),
    "default_level": (
        SOURCE / "Character" / "CataclysmPlayerClassStats.h",
        r"DefaultLevel\s*=\s*(\d+)"),
    "starting_weapon": (
        SOURCE / "Character" / "CataclysmPlayerCharacter.h",
        r"StartingWeaponBase\s*=\s*TEXT\(\"([^\"]+)\"\)"),
    "imp_count": (
        SOURCE / "Player" / "CataclysmGameMode.h",
        r"int32 ImpCount\s*=\s*(\d+)"),
    "imp_health": (
        SOURCE / "Player" / "CataclysmGameMode.h",
        r"float ImpHealth\s*=\s*([\d.]+)f"),
    "imp_damage": (
        SOURCE / "Player" / "CataclysmGameMode.h",
        r"float ImpAttackDamage\s*=\s*([\d.]+)f"),
    "imp_interval": (
        SOURCE / "Character" / "CataclysmImpCharacter.h",
        r"DesignedAttackIntervalSeconds\s*=\s*([\d.]+)f"),
    "armour_constant_per_tier": (
        SOURCE / "AbilitySystem" / "CataclysmDamageCalculation.h",
        r"ArmorConstantPerTier\s*=\s*([\d.]+)f"),
    "armour_reduction_cap": (
        SOURCE / "AbilitySystem" / "CataclysmDamageCalculation.h",
        r"ArmorReductionCap\s*=\s*([\d.]+)f"),
    "damage_reduction_cap": (
        SOURCE / "AbilitySystem" / "CataclysmDamageCalculation.h",
        r"DamageReductionCap\s*=\s*([\d.]+)f"),
    "subtype_bonus": (
        SOURCE / "AbilitySystem" / "CataclysmDamageCalculation.h",
        r"SubtypeBonus\s*=\s*([\d.]+)f"),
    "mana_cost_reference_level": (
        SOURCE / "AbilitySystem" / "CataclysmSkillSlots.h",
        r"ManaCostReferenceLevel\s*=\s*(\d+)"),
    "gear_level_factor": (
        SOURCE / "Items" / "CataclysmItem.h",
        r"GearLevelFactor\s*=\s*([\d.]+)f?"),
    "max_gear_level": (
        SOURCE / "Items" / "CataclysmItem.h",
        r"MaxGearLevel\s*=\s*(\d+)"),
    "two_handed_multiplier": (
        SOURCE / "Items" / "CataclysmItem.h",
        r"TwoHandedMultiplier\s*=\s*([\d.]+)f"),
    # THE CORRECTED FIGHT'S, since 2026-12-16 (`CORRECTED_MODEL` below).
    "default_weapon_type": (
        SOURCE / "Character" / "CataclysmCharacterCreation.cpp",
        r"DefaultWeaponType\s*=\s*TEXT\(\"([^\"]+)\"\)"),
    "default_damage_type": (
        SOURCE / "Character" / "CataclysmCharacterCreation.cpp",
        r"DefaultDamageType\s*=\s*TEXT\(\"([^\"]+)\"\)"),
    "default_skill_crit_chance": (
        SOURCE / "Items" / "CataclysmWeaponSlotsComponent.h",
        r"DefaultSkillCritChancePercent\s*=\s*([\d.]+)f"),
    "imp_body_radius_cm": (
        SOURCE / "Character" / "CataclysmImpCharacter.h",
        r"ImpCapsuleRadius\s*=\s*([\d.]+)f"),
    "player_body_radius_cm": (
        SOURCE / "Character" / "CataclysmPlayerCharacter.cpp",
        r"constexpr float CapsuleRadius\s*=\s*([\d.]+)f"),
    "potion_heal_share": (
        SOURCE / "AbilitySystem" / "CataclysmPotions.h",
        r"HealShareOfMaximum\s*=\s*([\d.]+)f"),
    "potion_heal_seconds": (
        SOURCE / "AbilitySystem" / "CataclysmPotions.h",
        r"HealSeconds\s*=\s*([\d.]+)f"),
    "potion_slots": (
        SOURCE / "AbilitySystem" / "CataclysmPotions.h",
        r"SlotCount\s*=\s*(\d+);"),
    "potion_max_charges": (
        SOURCE / "AbilitySystem" / "CataclysmPotions.h",
        r"MaxCharges\s*=\s*([\d.]+)f"),
    "potion_charges_per_drink": (
        SOURCE / "AbilitySystem" / "CataclysmPotions.h",
        r"ChargesPerDrink\s*=\s*([\d.]+)f"),
    "escort_one_group_in": (
        SOURCE / "Dungeon" / "CataclysmFloorPopulation.h",
        r"SuccubusEscortsOnePackIn\s*=\s*(\d+);"),
}

#: The slots worth pressing, strongest first. Support deals nothing and an Aura
#: is a per-second drain rather than a hit, so neither is in a rotation.
ROTATION = ("Ultimate", "Heavy", "Special", "Movement")
#: THE ORDER UNDER THE CORRECTED FIGHT'S "hold": every skill with a cooldown as it comes ready, then the Heavy, which
#: has none, then the basic swing. A judgement of 2026-12-16: with one action at a time, `ROTATION`'s order spends every
#: free moment on the Heavy, which is always ready, so the Special and the movement skill were never used -- and the
#: starting character's Emberhurl reaches the whole pack twice while Molten Cleave reaches four.
HELD_ROTATION = ("Ultimate", "Special", "Movement", "Heavy")

#: How long one fight may run before it is called a stalemate, in seconds.
#: Far longer than any measured outcome; it exists so a bug cannot hang the run.
FIGHT_LIMIT_SECONDS = 180.0

#: The step the fight advances by, in seconds. Small enough that a 0.9 second
#: attack interval and a 1.5 second cooldown both land near their real times.
STEP_SECONDS = 0.05

#: The sub-type whose bonus is "more damage vs. HP" (`docs/Cataclysm_GDD_v2.md`,
#: "Weapon Sub-Types"), which is all an Imp has.
HEALTH_SUBTYPE = "Slashing"

#: WHAT THE CORRECTED FIGHT CHANGES, each a name `fight` asks about, in the order they were measured on 2026-12-16
#: (the coordinating session's ruling of that day, `docs/DECISIONS.md`):
#:
#: * "hold": ONE ACTION AT A TIME, as the game does. A skill's use keeps the basic attack waiting for its use time in
#:   swings (`UCataclysmSkillTemplate::SecondsOfTheWholeSwing`), a spin for its whole run
#:   (`ItsWholeRunBlocksOtherSkills`); a movement skill keeps nothing waiting.
#: * "area": a blow hits every Imp its shape reaches (`imps_reached`), not one.
#: * "rows": the starting character's own skill rows, not the slots' generic figures.
#: * "aura": the starting Aura ticks on every Imp it reaches.
#: * "crit": critical strikes, as their expected value.
#: * "evasion": an Imp evades the blows the game lets it evade, as their expected value.
#: * "potion": one health potion drunk a fight, when health falls below half.
#: * "kinds": a walk's floor fights one of the groups the game places (`read_pack_kinds`), each creature at its own
#:   drawn rarity and with its own kind's figures (`draw_pack`), and no longer ten Common Imps. The coordinating
#:   session's ruling of 2026-12-16 (step A1), after the owner's logs showed Herald and Legendary creatures dealing most
#:   of the damage a tier 1 character takes and Common creatures 13% of it.
#: * "refill": a creature's energy shield refills as the game refills every creature's, a fifth of its maximum a second
#:   once three seconds pass without damage (`ACataclysmEnemyCharacter::EnergyShieldRegenShareOfMaximum`,
#:   `UCataclysmRegeneration::ShieldRefillDelaySeconds`). Step A1 missed it; found while reading Shielder for step A2.
#: * "modifiers": each creature draws its rarity step's count of modifiers from its Cataclysm's rows and the Generic
#:   rows (`draw_modifiers`, `UCataclysmEnemyModifiers::Draw`), and the fight plays the ones `MODELLED_MODIFIERS`
#:   names. The coordinating session's ruling of 2026-12-16 (step A2).
#: * "squads": a War dungeon's floor fights one War squad (`draw_squad`, `FCataclysmFloorPopulator::WarSquadMembers`),
#:   not `WAR_STAND_IN`'s groups, and its creatures draw War's modifiers. The coordinating session's ruling of
#:   2026-12-16 (step A3).
#: * "ranks": ONLY THE MELEE CREATURES THAT FIT ROUND THE CHARACTER STRIKE (`melee_front`); the rest wait behind and
#:   step in as those in front die, and a kind whose class states no melee reach strikes from where it stands. The
#:   coordinating session's condition of 2026-12-16 on the floor sequence, a judgement on the game's own geometry.
#: * "escorts": one ordinary group in four is joined by its Cataclysm's escort, a Succubus, or a Lich on a Death floor,
#:   at a rarity of its own (`draw_pack`, `FCataclysmFloorPopulator::EscortFor`); the Succubus's Dominion hastens the
#:   creatures beside it as Commander does. The coordinating session's ruling of 2026-12-16.
#: * "sequence": A WALK'S FLOOR IS A SEQUENCE OF FIGHTS (`walk`), until the character has killed its share of the
#:   floor's creatures, with health, mana, cooldowns and potion charges carried from each fight to the next and rest
#:   between them; and the potion is the game's four slots of charges that kills refill (`UCataclysmPotions`), not one
#:   drink a fight. The coordinating session's ruling of 2026-12-16, made before step A4.
CORRECTIONS = ("hold", "area", "rows", "aura", "crit", "evasion", "potion", "kinds", "refill", "modifiers", "squads",
               "ranks", "escorts", "sequence")
#: A QUESTION THE CORRECTED FIGHT RAISED, NOT YET RULED (2026-12-16), so in no named model: "ultimate-spent" starts the
#: fight with the Ultimate's cooldown running, as if it were used on an earlier pack of the floor. A walk fights one
#: pack a floor from full mana with every skill ready, and with "area" an Ultimate ready at every pack wins most fights
#: before the Imps swing twice.
OPEN_QUESTIONS = ("ultimate-spent",)
#: "played": THE RULES AS THE OWNER'S LOGS WERE PLAYED, for the rows that check the model against those logs ONLY, never
#: for a row a figure is tuned at (the coordinating session, 2026-12-16). Every log line was written before 13:21 on
#: 2026-12-16 (local time), and the packaged game that wrote them predates three changes, so under "played":
#: Thorns of Glass also answers the aura's blows (`fix/thorns-answer-hits-only` stops that), for its whole attack damage
#: and not the fifth of it of 2026-12-30; Relentless regenerates
#: `PLAYED_RELENTLESS_HEALTH_PER_SECOND_SHARE` a second, 2%, not the game's `RelentlessHealthPerSecondShare`; and the Heavy,
#: Molten Cleave, has the cooldown issue #3379 took away (merged 15:27 that day), with `PLAYED_HEAVY`'s figures.
CHECK_RULES = ("played",)
#: Molten Cleave's row before issue #3379 (`game/Data/WeaponSkills.csv` at 8b5007bae^): 151% damage, a 1.8 second
#: cooldown and 18 mana. Its use time, 1.0 swing, IS AN ASSUMPTION: the row had no use time then, and 1.0 is what
#: `read_slots` gives a slot that states none.
PLAYED_HEAVY = {"damage": 1.51, "cooldown": 1.8, "mana": 18.0, "use_time": 1.0}
#: The fight every figure was tuned under until 2026-12-16: every skill in parallel with the basic swings, each striking
#: one Imp, on the slots' generic figures. KEPT AS THE GUARDS' FIGHT until the game's tier 1 damage figures are re-set
#: against the corrected one, in a pull request of its own that changes the C++ constants (the coordinating session,
#: 2026-12-16): the guards hold the game's figures, and the game's figures were set under this model.
PARALLEL_MODEL = frozenset()
#: Every correction.
CORRECTED_MODEL = frozenset(CORRECTIONS)
#: The corrected fight with no potion, for a player who cannot lean on one (hardcore).
CORRECTED_WITHOUT_POTION = CORRECTED_MODEL - {"potion"}
#: The corrected fight against ten Common Imps, as it was measured before "kinds" (2026-12-16). Ten Imps all fit the
#: two ranks that reach the character, so "ranks" changes nothing here.
CORRECTED_AGAINST_IMPS = CORRECTED_MODEL - {"kinds", "refill", "modifiers", "squads", "escorts", "sequence"}
#: The corrected fight as step A1 left it: the game's groups and rarities, no modifiers and no shield refill.
CORRECTED_WITHOUT_MODIFIERS = CORRECTED_MODEL - {"refill", "modifiers", "squads", "ranks", "escorts", "sequence"}
#: The corrected fight as step A2 left it: a War dungeon's floors still fight the stand-in's groups.
CORRECTED_WITHOUT_SQUADS = CORRECTED_MODEL - {"squads", "ranks", "escorts", "sequence"}
#: The corrected fight as step A3 left it: one group a floor, fought from full health, every creature in contact.
CORRECTED_WITHOUT_SEQUENCE = CORRECTED_MODEL - {"ranks", "escorts", "sequence"}
#: The fights `sim/analyse_opening.py` and `sim/analyse_enemy_burn_and_thorns.py` can be told to run, by name.
NAMED_MODELS = {"parallel": PARALLEL_MODEL, "corrected": CORRECTED_MODEL,
                "corrected-without-potion": CORRECTED_WITHOUT_POTION,
                "corrected-against-imps": CORRECTED_AGAINST_IMPS,
                "corrected-without-modifiers": CORRECTED_WITHOUT_MODIFIERS,
                "corrected-without-squads": CORRECTED_WITHOUT_SQUADS,
                "corrected-without-sequence": CORRECTED_WITHOUT_SEQUENCE}
#: The fight `fight` runs when it is not told: read when it is called, so a script may set it.
FIGHT_MODEL = PARALLEL_MODEL
#: The share of health below which the corrected fight drinks its potion. A judgement (2026-12-16): a player drinks when
#: half their health is gone, and the game decides nothing here.
POTION_BELOW_SHARE = 0.5
#: WHERE A KILL'S POTION CHARGES ARE LISTED BY RARITY RUNG: `UCataclysmPotions::ChargesForKillOf`'s `ByRung`.
POTIONS_SOURCE = SOURCE / "AbilitySystem" / "CataclysmPotions.cpp"
#: THE SECONDS OF REST BETWEEN TWO FIGHTS OF A FLOOR, under "sequence": the median gap in the owner's logs between two
#: stretches of fighting on a floor, a stretch being hits taken or dealt with no gap above 5 seconds (10.3 seconds at
#: levels 1 to 5 and at 6 to 10, read 2026-12-16 from the packaged game's logs of 2026-12-13 to 16, 173 floors). The
#: 5 second line is a judgement; at 3 seconds the gap is about 6.
STRETCH_GAP_SECONDS = 10.0
#: THE SECONDS OF REST BETWEEN TWO FLOORS, by the highest character level of a band: the median, in the same logs, from
#: the last hit on a floor to the first on the floor below it (9.4 seconds at levels 1 to 5, 40 descents; 3.2 at 6 to
#: 10, 111 descents). A level above the last band takes the last band's.
FLOOR_GAP_SECONDS = {5: 9.4, 10: 3.2}
#: HOW MANY CREATURES ONE FIGHT HOLDS IN THE OWNER'S LOGS, by the highest character level of a band: the median count
#: of creatures hit in one stretch of fighting (15 at levels 1 to 5, 35 at 6 to 10), from the same scan. FOR THE ROWS
#: THAT CHECK THE MODEL AGAINST THOSE LOGS ONLY (`walk`'s `logged_stretches`): how many creatures a player pulls at once
#: depends on how strong they are, so these sizes describe the owner's characters at their gear and not a fresh one
#: (the coordinating session, 2026-12-16).
LOGGED_STRETCH_CREATURES = {5: 15, 10: 35}

#: WHERE THE GAME LISTS THE GROUPS A FLOOR PLACES: `FCataclysmFloorPopulator::PackKinds`, each a kind, how many of it
#: stand together and its weight, and `PackKindsFor`, which gives a Death dungeon a Wraith and a Void dungeon a Rift
#: Duelist where the others have a Hellhound, a Void dungeon three Voidlings as a sixth group, and a War dungeon none of
#: them, since War places squads.
FLOOR_POPULATION = SOURCE / "Dungeon" / "CataclysmFloorPopulation.cpp"
#: WHAT A WAR DUNGEON'S FLOOR FIGHTS UNDER "kinds" WITHOUT "squads": the Demonic groups, which is also what the game
#: places for a dungeon sent by no Cataclysm. A stand-in, kept so step A3's effect can be measured against it.
WAR_STAND_IN = "Demonic"
#: WHERE EACH MODIFIER'S ROW AND CATACLYSM ARE LISTED: `game/Data/EnemyModifiers.csv`.
ENEMY_MODIFIERS = DATA / "EnemyModifiers.csv"
#: THE MODIFIERS THE FIGHT PLAYS, the coordinating session's list of 2026-12-16 (step A2), each as the game builds it
#: (`fight` says how, beside each). A creature still draws the others, as the game draws them, and they do nothing
#: here: Unyielding (the model has no crowd control); Phasewalker and Shadow Step (movement and sight, and the model
#: has no space); Perfect Aim (it answers the character's evasion, which the starting character has none of); Soul
#: Eater (the starting character has no energy shield); Abyssal Aura and Battle Cry (each cuts a resistance the
#: starting character does not have, and the cut stops at nought at tiers 1 to 3); Lingering Decay and Funeral Pyre
#: (ground the character walks out of or breaks). The War rows are the coordinating session's list of step A3.
MODELLED_MODIFIERS = frozenset({
    "Generic_Titanic_Resolve", "Generic_Overpowered", "Generic_Bloodthirsty", "Generic_Relentless",
    "Generic_Shielder", "Generic_Horde_Leader", "Generic_Thorns_of_Glass",
    "Demonic_Hellfire_Aura", "Demonic_Infernal_Brand", "Demonic_Inferno_Charge", "Demonic_Sacrificial_Bond",
    "Demonic_Infernal_Sacrifice", "Demonic_Beguiling", "Demonic_Unholy_Sigils",
    "Death_Grave_Touch", "Death_Undying_Will", "Death_Haunting", "Death_Soul_Tether", "Death_Final_Curse",
    "Death_Spectral_Shift", "Death_Mortal_Reminder",
    "War_Commander", "War_Drums_of_War", "War_Armored_Juggernaut", "War_Battle_Scarred", "War_Phalanx",
    "War_Shield_Wall", "War_Artillery_Barrage", "War_1_On_1",
})
#: ARTILLERY BARRAGE: THE SHARE OF ITS SHELLS THAT LAND ON A CHARACTER STANDING STILL. AN ESTIMATE, NOT A GAME FIGURE:
#: a shell is a 3 m circle centred up to 4 m from the character, the distance even over 0 to 4 m
#: (`UCataclysmEnemyModifiers::CallArtilleryBarrage`), and it reaches the character's 0.42 m body edge from up to
#: 3.42 m, so 3.42 / 4. A character that moves is the sensitivity row at 0.5 (the coordinating session, 2026-12-16).
ARTILLERY_SHELL_HITS = 0.86
#: The War squad's make-up, its leader's rung and the Gunner's three pellets are read from these.
GUNNER_HEADER = SOURCE / "Character" / "CataclysmGunnerCharacter.h"
WAR_FORMATION_HEADER = SOURCE / "Character" / "CataclysmWarFormation.h"


# ---------------------------------------------------------------------------
# The readers: plain functions, so `sim/analyse_opening.py` can call them.


def read_constants() -> dict[str, str]:
    """Every C++ constant this measurement needs, read from the file owning it.

    A pattern that does not match fails here rather than anywhere else, because
    a measurement quietly using a made-up number is worse than one that stops.
    """
    found: dict[str, str] = {}
    for name, (path, pattern) in CONSTANTS.items():
        if not path.is_file():
            pytest.fail(f"{name}: {path} is not here, so the constant it owns "
                        f"cannot be read. If the file moved, update CONSTANTS.")
        match = re.search(pattern, path.read_text(encoding="utf-8"))
        if not match:
            pytest.fail(
                f"{name}: nothing in {path.name} matches {pattern!r}. Either "
                f"the constant was renamed, in which case update CONSTANTS "
                f"here, or it was removed, in which case this measurement no "
                f"longer describes the game. Issue #806.")
        found[name] = match.group(1)
    return found


def read_class_lines() -> dict[str, dict[str, tuple[float, float]]]:
    """class -> stat -> (base, per level), from game/Data/ClassStats.csv."""
    path = DATA / "ClassStats.csv"
    if not path.is_file():
        pytest.skip(f"{path} has not been generated")
    out: dict[str, dict[str, tuple[float, float]]] = {}
    with path.open(newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle):
            out.setdefault(row["ClassName"], {})[row["Stat"]] = (
                float(row["Base"]), float(row["PerLevel"]))
    assert out, f"{path} holds no class stat rows"
    return out


def read_slots() -> dict[str, dict[str, float]]:
    """slot -> its damage percent, cooldown, mana and use time, from SkillSlots.csv.

    These are the generic figures a skill row takes where it states -1
    (`UCataclysmSkillTemplate::GetDamagePercent`). THEY ARE NOT WHAT THE STARTING
    CHARACTER'S SKILLS ARE WORTH: this said every row of WeaponSkills.csv states
    -1 until 2026-12-16, when Molten Cleave stated 186% at a use time of 1.8
    against the Heavy slot's 250% at 1.5. `read_starting_skills` reads those rows,
    and the corrected fight uses them. The mana figures are the LEVEL 100 ones;
    `slots_at_level` scales them.
    """
    path = DATA / "SkillSlots.csv"
    if not path.is_file():
        pytest.skip(f"{path} has not been generated")
    out: dict[str, dict[str, float]] = {}
    with path.open(newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle):
            out[row["Slot"]] = {
                "damage": float(row["DamagePercent"]) / 100.0,
                "cooldown": float(row["Cooldown"]),
                "mana": float(row["ManaCost"]),
                "mana_on_hit": float(row["ManaOnHit"]),
                # THE SWINGS ONE USE TAKES: the Heavy's 1.5 since 2026-12-16, when it lost its cooldown.
                "use_time": float(row.get("UseTime") or 1.0),
            }
    assert "Basic" in out, f"{path} has no Basic row, so nothing swings"
    return out


def read_weapon(constants: dict[str, str]) -> dict:
    """What the starting weapon actually grants, not what its row states.

    THE STATED VALUE IS THE FIGURE AT MAXIMUM GEAR LEVEL.
    `UCataclysmItemValues::ImplicitValue` divides a stated implicit by the
    multiplier at MaxGearLevel and scales back up to the item's own level, then
    applies the two-handed multiplier. `GiveStartingWeapon` builds the item at
    gear level 0 with no affixes, so the Greataxe's stated 72 attack damage is
    not 72 in a player's hands. `docs/Cataclysm_GDD_v2.md` states the rule:
    "A built-in stat is a whole number at +0, and gear upgrade level multiplies
    it as it multiplies an affix, 2.5 times from +0 to +10". (Until the 126
    bases of 2026-12-30 the document's table showed the stated +10 figures; it
    shows the worn ones at +0 and at +10 now.)
    """
    path = DATA / "ItemBases.csv"
    if not path.is_file():
        pytest.skip(f"{path} has not been generated")
    wanted = constants["starting_weapon"]
    with path.open(newline="", encoding="utf-8") as handle:
        row = next((r for r in csv.DictReader(handle) if r["Name"] == wanted), None)
    assert row is not None, (
        f"game/Data/ItemBases.csv has no {wanted!r} row, and that is what "
        f"ACataclysmPlayerCharacter::StartingWeaponBase names. A character "
        f"would start holding nothing.")

    stated = 0.0
    crit_at_zero = 0.0
    for index in (1, 2):
        if row.get(f"Implicit{index}Stat") == "attack_damage":
            stated = float(row[f"Implicit{index}Value"])
        if row.get(f"Implicit{index}Stat") == "crit_multiplier":
            crit_at_zero = float(row[f"Implicit{index}AtZero"])
    assert stated > 0.0, (
        f"the {wanted!r} row states no attack_damage implicit, so the starting "
        f"weapon would deal nothing")

    factor = float(constants["gear_level_factor"])
    at_max = 1.0 + factor * int(constants["max_gear_level"])
    two_handed = (float(constants["two_handed_multiplier"])
                  if int(row["Hands"]) == 2 else 1.0)
    # Gear level 0, so the multiplier at the item's own level is exactly 1.
    return {"damage": stated / at_max * two_handed,
            "speed": float(row["AttackSpeed"]),
            "subtype": row["SubType"],
            # THE CRITICAL MULTIPLIER IT ADDS, in percentage points: its figure at gear level 0 times the two-handed
            # multiplier, as `UCataclysmItemValues::ImplicitValueAtLevel` builds it. Read by the corrected fight only.
            "crit_multiplier": crit_at_zero * two_handed,
            # Its basic attack's shape, for the corrected fight's area rule: the Greataxe's states MaxTargets=1.
            "basic_shape": parse_shape_params(row.get("BasicShapeParams", ""))}


def parse_shape_params(text: str) -> dict:
    """A row's ShapeParams, `Radius=4; Angle=120; Burn=1`, as a dictionary: a number where the value is one."""
    out: dict = {}
    for part in (text or "").split(";"):
        if "=" in part:
            key, value = (piece.strip() for piece in part.split("=", 1))
            try:
                out[key] = float(value)
            except ValueError:
                out[key] = value
    return out


#: THE TAGS THAT MAKE A SKILL'S HIT AREA DAMAGE, which an enemy cannot evade: `UCataclysmSkillEffects::IsAreaDamage`
#: asks for these two (`PointBlankAreaTagName`, `AuraAreaTagName`). A projectile's hit is not one: it found its target
#: by contact.
AREA_DAMAGE_TAGS = ("Type.AOE.PointBlank", "Type.AOE.Aura")


def read_starting_skills(constants: dict[str, str]) -> dict[str, dict]:
    """slot -> the starting character's own skill row: its figures (None where the row states -1 and the slot's is
    taken), its shape's parameters and whether its hits are area damage. The starting character holds the default pair
    `UCataclysmCharacterCreation::DefaultWeaponType` and `DefaultDamageType`, "the pair a character has when nobody
    chose", the rotation's four slots from that pair's rows and the Aura from the damage type's `All` row."""
    path = DATA / "WeaponSkills.csv"
    if not path.is_file():
        pytest.skip(f"{path} has not been generated")
    weapon_type, damage_type = constants["default_weapon_type"], constants["default_damage_type"]
    wanted = {f"{damage_type}_{weapon_type}_{slot}": slot for slot in ROTATION}
    wanted[f"{damage_type}_All_Aura"] = "Aura"

    def figure(value: str, scale: float = 1.0):
        number = float(value) if value not in ("", None) else -1.0
        return None if number < 0.0 else number * scale

    out: dict[str, dict] = {}
    with path.open(newline="", encoding="utf-8-sig") as handle:
        for row in csv.DictReader(handle):
            slot = wanted.get(row["Name"])
            if slot is None:
                continue
            tags = {tag.strip() for tag in row["Tags"].split(",")}
            out[slot] = {"row": row["Name"], "skill": row["SkillName"],
                         "damage": figure(row["DamagePercent"], 0.01), "cooldown": figure(row["Cooldown"]),
                         "mana": figure(row["ManaCost"]), "use_time": figure(row["UseTime"]),
                         "params": parse_shape_params(row["ShapeParams"]),
                         "area_damage": any(tag in tags for tag in AREA_DAMAGE_TAGS)}
    missing = sorted(set(wanted.values()) - set(out))
    assert not missing, f"{path} has no {weapon_type} {damage_type} row for {missing}"
    return out


def read_imp_evasion() -> float:
    """The Imp's evasion chance, in percent: `EvasionPercent` on the Imp's row of EnemyArchetypes.csv."""
    path = DATA / "EnemyArchetypes.csv"
    if not path.is_file():
        pytest.skip(f"{path} has not been generated")
    with path.open(newline="", encoding="utf-8-sig") as handle:
        for row in csv.DictReader(handle):
            if row["Name"] == "Imp":
                return float(row["EvasionPercent"])
    raise AssertionError(f"{path} has no Imp row")


@pytest.fixture(scope="module")
def constants() -> dict[str, str]:
    return read_constants()


@pytest.fixture(scope="module")
def class_lines() -> dict[str, dict[str, tuple[float, float]]]:
    return read_class_lines()


@pytest.fixture(scope="module")
def slots() -> dict[str, dict[str, float]]:
    return read_slots()


@pytest.fixture(scope="module")
def weapon(constants) -> dict:
    return read_weapon(constants)


# ---------------------------------------------------------------------------
# The fight.


def stat(lines, constants, class_name: str, name: str, level: int) -> float:
    """What a class has at a level.

    Falls back to the shared line when the class states nothing, which is what
    `UCataclysmClassStats::BaseFor` does, and applies the per-level gain to
    levels above the first, which is what it does too.
    """
    row = (lines.get(class_name, {}).get(name)
           or lines.get(constants["shared_line"], {}).get(name))
    if row is None:
        return 0.0
    base, per_level = row
    return base + per_level * (max(1, level) - 1)


def seconds_until_ready(spec: dict[str, float], swing_gap: float) -> float:
    """How long after a use a slot's skill may be used again: its cooldown, or, for a slot with none (the Heavy since
    2026-12-16), its use time in swings of the weapon, as `UCataclysmSkillTemplate::SecondsOfTheWholeSwing` and the
    same-skill wait (`UCataclysmAbilitySystemComponent::WaitsOutItsOwnSwing`) hold it in the game."""
    return spec["cooldown"] if spec["cooldown"] > 0.0 else spec["use_time"] * swing_gap


def slots_at_level(slots, lines, constants, level: int) -> dict[str, dict[str, float]]:
    """The slots with their mana cost and mana on hit at a character's level.

    `UCataclysmSkillSlots::ManaCostAtLevel`: the level 100 figure times the shared
    line's maximum mana at the level over the same at `ManaCostReferenceLevel`,
    for every class ("Costs ride the default mana progression", the design's
    "What a Skill Costs"). The game charged the level 1 figure at every level
    until issue #2749 made a skill's cost read the character's level.
    """
    shared = constants["shared_line"]
    reference = stat(lines, constants, shared, "max_mana", int(constants["mana_cost_reference_level"]))
    share = stat(lines, constants, shared, "max_mana", level) / reference
    return {name: dict(spec, mana=spec["mana"] * share, mana_on_hit=spec["mana_on_hit"] * share)
            for name, spec in slots.items()}


def weapon_against_health(weapon, constants) -> dict:
    """The weapon's damage against a creature's health: a Slashing weapon's sub-type
    bonus is `SubtypeBonus`% more damage against health, as
    `UCataclysmDamageCalculation` applies it, and an Imp has nothing else."""
    if weapon.get("subtype") != HEALTH_SUBTYPE:
        return weapon
    return dict(weapon, damage=weapon["damage"] * (1.0 + float(constants["subtype_bonus"]) / 100.0))


def share_of_a_hit_taken(lines, constants, class_name: str, level: int,
                         tier: int) -> float:
    """After every defensive layer the class has, which multiply.

    Only armour and the damage reduction percentage are ever above zero for a
    starting character: no class line states a resistance or a block chance, and
    the starting weapon carries no affixes.
    """
    armour = stat(lines, constants, class_name, "armor", level)
    reduction = 0.0
    if armour > 0.0:
        k = float(constants["armour_constant_per_tier"]) * max(1, tier)
        reduction = min(float(constants["armour_reduction_cap"]),
                        100.0 * armour / (armour + k))
    flat = min(stat(lines, constants, class_name, "damage_reduction", level),
               float(constants["damage_reduction_cap"]))
    return (1.0 - reduction / 100.0) * (1.0 - flat / 100.0)


def share_of_a_tick_taken(lines, constants, class_name: str, level: int) -> float:
    """What a damage over time tick keeps after the class's flat damage reduction. Armour is left off: whether it meets
    a tick is what `Cataclysm.EnemyBurn.ATableBurnFromACreatureArrivesAtWhatTheDefendersStepsLeave` measures, and
    leaving it off overstates a tick by at most the 3.4% a level 2 Ravager's armour takes, so this errs harder."""
    flat = min(stat(lines, constants, class_name, "damage_reduction", level),
               float(constants["damage_reduction_cap"]))
    return 1.0 - flat / 100.0


def creature_name(enumerator: str) -> str:
    """The simulation's archetype name for a `ECataclysmDungeonCreature` enumerator: `AbyssalWarden` is "Abyssal
    Warden"."""
    return re.sub(r"(?<!^)(?=[A-Z])", " ", enumerator)


def read_pack_kinds() -> dict[str, list[tuple[str, int, float]]]:
    """Cataclysm -> the groups a floor of its dungeon draws from, as (creature, how many, weight), read from
    `FCataclysmFloorPopulator::PackKinds` and `PackKindsFor`. "Demonic" holds `PackKinds()` itself, which the game
    gives every Cataclysm but Death, the Void and War; "Death" and "Void" hold it with the one creature each swaps in
    for the Hellhound, and with the one group either adds after them (the Void's Voidlings); "War" holds
    `WAR_STAND_IN`'s."""
    text = FLOOR_POPULATION.read_text(encoding="utf-8")
    body = re.search(r"FCataclysmFloorPopulator::PackKinds\(\)\s*\{(.*?)\n\}", text, re.S)
    if body is None:
        raise ValueError(f"FCataclysmFloorPopulator::PackKinds was not found in {FLOOR_POPULATION}")
    kinds = [(creature_name(name), int(count), float(weight)) for name, count, weight in re.findall(
        r"\{\s*ECataclysmDungeonCreature::(\w+),\s*(\d+),\s*([\d.]+)f\s*\}", body.group(1))]
    swapped = re.search(r"Kind\.Creature == ECataclysmDungeonCreature::(\w+)\)\s*\{\s*Kind\.Creature = Instead;", text)
    swaps, added = {}, {}
    for cataclysm, now, more, count, weight in re.findall(
            r"if \(Cataclysm == ECataclysmType::(\w+)\)\s*\{\s*static const TArray<FPackKind> \w+\s*=\s*"
            r"(?:AndAGroupOf\(\s*)?WithTheHellhoundsGroupGivenTo\(ECataclysmDungeonCreature::(\w+)\)"
            r"(?:,\s*\{\s*ECataclysmDungeonCreature::(\w+),\s*(\d+),\s*([\d.]+)f\s*\}\))?;", text):
        swaps[cataclysm] = now
        added[cataclysm] = [(creature_name(more), int(count), float(weight))] if more else []
    if not kinds or swapped is None or set(swaps) != {"Death", "Void"}:
        raise ValueError(f"the floor's groups, or Death's and the Void's swaps, could not be read from {FLOOR_POPULATION}")
    was = creature_name(swapped.group(1))
    own = {cataclysm: [(creature_name(now) if name == was else name, count, weight) for name, count, weight in kinds]
           + added[cataclysm] for cataclysm, now in swaps.items()}
    return {"Demonic": kinds, **own, "War": kinds if WAR_STAND_IN == "Demonic" else own[WAR_STAND_IN]}


def rarity_draw() -> list[tuple[str, float]]:
    """The rarities a creature a floor places may draw, with their spawn weights (`game/Data/EnemyRarities.csv`, read
    by the simulation): every rung whose weight is above nought, which leaves the boss rungs out, as
    `UCataclysmEnemyRarity::RollRarityStep` does."""
    from cataclysm_sim import enemy_stats as es

    return [(rarity, es.spawn_weight(rarity)) for rarity in es.RARITY_ORDER if es.spawn_weight(rarity) > 0.0]


#: RELENTLESS AS THE OWNER'S LOGS WERE PLAYED: 2% of maximum health a second, for the "played" rules only. The game's
#: `UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare` became 0.005 in #3383 (the project owner's ruling of
#: 2026-12-16), after the logs were written, and every other rule set reads that header.
PLAYED_RELENTLESS_HEALTH_PER_SECOND_SHARE = 0.02
#: The game's files a modifier's figures are read from, beside the header itself.
REGENERATION_HEADER = SOURCE / "AbilitySystem" / "CataclysmRegeneration.h"
LEECH_HEADER = SOURCE / "AbilitySystem" / "CataclysmLeech.h"
RETALIATION_HEADER = SOURCE / "AbilitySystem" / "CataclysmRetaliation.h"
STACKS_SOURCE = SOURCE / "AbilitySystem" / "CataclysmStacks.cpp"
ENEMY_HEADER = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
MODIFIERS_HEADER = SOURCE / "Character" / "CataclysmEnemyModifiers.h"
DAMAGE_HEADER = SOURCE / "AbilitySystem" / "CataclysmDamageCalculation.h"


@functools.lru_cache(maxsize=None)
def modifier_figures() -> dict[str, float]:
    """Every `static constexpr float` in `CataclysmEnemyModifiers.h`, by name, and the few figures a modifier reads from
    elsewhere: a creature's shield refill (`EnergyShieldRegenShareOfMaximum`, `ShieldRefillDelaySeconds`), Commander's
    20% (`CommanderIncreasePercent`), leech's three-second payout (`PayoutSeconds`) and Infernal Brand's eight-second
    window and five-stack cap (`UCataclysmStacks::WindowSecondsFor`, `CapFor`), and Thorns of Glass's strike back
    (`UCataclysmRetaliation::StrikeBackDamagePercent`)."""
    figures: dict[str, float] = {}
    pattern = re.compile(r"static constexpr float (\w+)\s*=\s*(-?[\d.]+)f")
    for path in (MODIFIERS_HEADER, REGENERATION_HEADER, LEECH_HEADER, ENEMY_HEADER, DAMAGE_HEADER, GUNNER_HEADER):
        for name, value in pattern.findall(path.read_text(encoding="utf-8")):
            figures.setdefault(name, float(value))
    stacks = STACKS_SOURCE.read_text(encoding="utf-8")
    window = re.search(r"case ECataclysmStackKind::InfernalBrand:\s*return ([\d.]+)f", stacks)
    cap = re.search(r"case ECataclysmStackKind::InfernalBrand:\s*return (\d+);", stacks)
    if window is None or cap is None:
        raise AssertionError(f"Infernal Brand's window or cap is not where {STACKS_SOURCE.name} kept it")
    strike_back = re.search(r"static constexpr float StrikeBackDamagePercent\s*=\s*([\d.]+)f;",
                            RETALIATION_HEADER.read_text(encoding="utf-8"))
    if strike_back is None:
        raise AssertionError(f"Thorns of Glass's strike back is not where {RETALIATION_HEADER.name} kept it")
    figures["StrikeBackDamagePercent"] = float(strike_back.group(1))
    figures["InfernalBrandWindowSeconds"] = float(window.group(1))
    figures["InfernalBrandCap"] = float(cap.group(1))
    pellets = re.search(r"static constexpr int32 SpreadShotPellets\s*=\s*(\d+);", GUNNER_HEADER.read_text(encoding="utf-8"))
    if pellets is None:
        raise AssertionError(f"the Gunner's pellet count is not where {GUNNER_HEADER.name} kept it")
    figures["SpreadShotPellets"] = float(pellets.group(1))
    shells = re.search(r"static constexpr int32 ArtilleryBarrageShells\s*=\s*(\d+);",
                       MODIFIERS_HEADER.read_text(encoding="utf-8"))
    pause = re.search(r"static constexpr float LeaderFallPauseSeconds\s*=\s*([\d.]+)f;",
                      WAR_FORMATION_HEADER.read_text(encoding="utf-8"))
    if shells is None or pause is None:
        raise AssertionError("Artillery Barrage's shell count or a squad's pause after its leader falls is missing")
    figures["ArtilleryBarrageShells"] = float(shells.group(1))
    figures["LeaderFallPauseSeconds"] = float(pause.group(1))
    return figures


def read_war_squads() -> tuple[tuple[str, ...], dict[int, tuple[int, ...]], int]:
    """What `FCataclysmFloorPopulator::WarSquadMembers` places: (the kinds after the Centurion, in the game's order;
    squad rung -> how many of each; the highest rung a squad may draw). The last `case` stands for every rung above
    it, as the game's `default` does."""
    text = FLOOR_POPULATION.read_text(encoding="utf-8")
    shape = re.search(r"FCataclysmFloorPopulator::WarSquadShapeFor\(int32 SquadRung\)\s*\{(.*?)\n\}", text, re.S)
    members = re.search(r"FCataclysmFloorPopulator::WarSquadMembers\(int32 SquadRung\)\s*\{(.*?)\n\}", text, re.S)
    first_boss = re.search(r"static constexpr int32 FirstBossRarityStep\s*=\s*(\d+);",
                           ENEMY_HEADER.read_text(encoding="utf-8"))
    if shape is None or members is None or first_boss is None:
        raise ValueError(f"the War squad's make-up could not be read from {FLOOR_POPULATION}")
    kinds = tuple(creature_name(name) for name in re.findall(
        r"AddMany\(ECataclysmDungeonCreature::(\w+),", members.group(1)))
    shapes: dict[int, tuple[int, ...]] = {}
    for rung, counts in re.findall(r"(case \d+|default):\s*Shape = \{([\d,\s]+)\};", shape.group(1)):
        shapes[int(rung.split()[1]) if rung.startswith("case") else max(shapes) + 1] = tuple(
            int(count) for count in counts.split(","))
    if "ECataclysmDungeonCreature::Centurion" not in members.group(1) or not kinds or \
            any(len(counts) != len(kinds) for counts in shapes.values()):
        raise ValueError(f"the War squad's members and shapes do not line up in {FLOOR_POPULATION}")
    return kinds, shapes, int(first_boss.group(1)) - 1


def draw_squad(rng: random.Random, mod_rng: random.Random, context: tuple, modifiers: bool, *,
               played: bool = False) -> list[dict]:
    """One War squad: one rung drawn for the whole squad at the spawn weights (`DrawWarSquadRung`), held below the
    boss rungs; its Centurion one rung up, held there too (`WarSquadLeaderRung`), first in the list as the game places
    it; then the rest in the game's order. Each member draws its own modifiers by its own rung from War's rows."""
    from cataclysm_sim import enemy_stats as es

    kinds, shapes, highest = read_war_squads()
    rarities = rarity_draw()
    rung = min(es.rarity_step(rng.choices([name for name, _ in rarities],
                                          weights=[weight for _, weight in rarities])[0]), highest)
    counts = shapes[min(rung, max(shapes))]
    members = [("Centurion", min(rung + 1, highest))]
    members += [(kind, rung) for kind, count in zip(kinds, counts, strict=True) for _ in range(count)]
    squad = []
    for kind, step in members:
        rarity = es.RARITY_ORDER[step]
        drawn = draw_modifiers(mod_rng, "War", rarity) if modifiers else []
        squad.append(dict(make_creature(kind, rarity, context, drawn, played=played), leader=kind == "Centurion"))
    return squad


def modifier_pool(cataclysm: str) -> list[str]:
    """The rows a creature of `cataclysm` draws its modifiers from: its own Cataclysm's and the Generic ones, sorted
    (`UCataclysmEnemyModifiers::PoolFor`, `IsDrawableBy`)."""
    with ENEMY_MODIFIERS.open(encoding="utf-8-sig", newline="") as handle:
        return sorted(row["Name"] for row in csv.DictReader(handle) if row["CataclysmType"] in (cataclysm, "Generic"))


def pool_of(cataclysm: str, squads: bool) -> str:
    """Whose modifier rows a creature of a dungeon `cataclysm` sent draws from: its own, but a War dungeon's floor
    fights the stand-in's groups, with the stand-in's rows, until "squads" gives it War's own squads."""
    return cataclysm if cataclysm in ("Death", "Demonic") or (cataclysm == "War" and squads) else WAR_STAND_IN


def draw_modifiers(rng: random.Random, cataclysm: str, rarity: str) -> list[str]:
    """A creature's modifiers: as many as its rarity's step (Common none, Elite one, Legendary two, Herald three;
    `UCataclysmEnemyModifiers::CountForRarityStep`), drawn evenly and without repeats from `modifier_pool`
    (`UCataclysmEnemyModifiers::Draw`). No kind the floor places has an innate effect that closes a row."""
    from cataclysm_sim import enemy_stats as es

    pool = modifier_pool(cataclysm)
    return rng.sample(pool, min(len(pool), es.rarity_step(rarity)))


def make_creature(kind: str, rarity: str, context: tuple, modifiers: list[str], *, played: bool = False) -> dict:
    """One creature as `fight` takes it, at `context` = (tier, dungeon type, sub-type, floors, floor, modifier score,
    ring, first tier scale, cataclysm) and carrying `modifiers`. Titanic Resolve's half again of maximum health and
    Shielder's half of it as energy shield are built in here, as the game builds them at spawn
    (`UCataclysmEnemyModifiers::MaxHealthMultiplier`, `EnergyShieldShareOfHealth`); Overpowered's certain critical
    strike too (`ApplyModifierAttributes`), at the kind's own multiplier; and Armored Juggernaut's armour and Battle
    Scarred's critical strike chance and resistance. A Gunner's `volley` is its three pellets of 40%.

    `played`, under the rules as the owner's logs were played: a tier-1 or tier-2 Legendary or Herald at its full
    health, energy shield and damage. The logs were written before #3388 halved them at tier 1 and before the tier 2
    curve of 2026-12-19 halved them at tier 2 (`enemy_stats.herald_and_legendary_cut`), so the cut `strength_on_floor`
    applies is divided out again at whatever tier it applies (the coordinating session, 2026-12-18)."""
    from cataclysm_sim import damage as dm
    from cataclysm_sim import enemy_stats as es

    tier, dungeon_type, subtype, floors, floor, modifier_score, ring, first_tier_scale, _ = context
    stats = es.strength_on_floor(rarity, tier, dungeon_type, subtype, floors, floor, modifier_score, kind=kind,
                                 ring=ring)
    uncut = 1.0 / es.herald_and_legendary_cut(rarity, tier) if played else 1.0
    damage = stats.damage_per_hit * uncut
    if first_tier_scale is not None:
        damage = damage / es.damage_scale(tier, ring) * first_tier_scale
    figures = modifier_figures()
    # ARMORED JUGGERNAUT: half again of armour (`ArmoredJuggernautArmourMultiplier`). BATTLE SCARRED: its critical
    # strike chance doubled, held at 100, and 30 resistance more, under the cap (`BattleScarredCritChanceIncreasedPercent`,
    # `BattleScarredResistance`). Both set once, when its stats are built.
    armour = stats.armor * (figures["ArmoredJuggernautArmourMultiplier"] if "War_Armored_Juggernaut" in modifiers
                            else 1.0)
    resistance = stats.archetype.resistance + (figures["BattleScarredResistance"] if "War_Battle_Scarred" in modifiers
                                               else 0.0)
    resisted = dm.effective_resistance(resistance, 0.0)
    health, shield = stats.health * uncut, stats.energy_shield * uncut
    if "Generic_Titanic_Resolve" in modifiers:
        fraction = shield / health if health > 0.0 else 0.0
        health *= figures["TitanicResolveHealthMultiplier"]
        shield = health * fraction
    if "Generic_Shielder" in modifiers:
        shield += health * figures["ShielderShareOfHealth"]
    chance = 100.0 if "Generic_Overpowered" in modifiers else stats.crit_chance
    if "War_Battle_Scarred" in modifiers:
        chance = min(100.0, chance * (1.0 + figures["BattleScarredCritChanceIncreasedPercent"] / 100.0))
    # THE GUNNER'S BASIC ATTACK IS THREE PELLETS OF 40%, all of which reach a character in contact
    # (`ACataclysmGunnerCharacter::SpreadShotPellets`, `SpreadShotDamagePercent`).
    volley = figures["SpreadShotPellets"] * figures["SpreadShotDamagePercent"] / 100.0 if kind == "Gunner" else 1.0
    return {
        "kind": kind, "rarity": rarity, "health": health, "shield": shield,
        "damage": damage, "interval": stats.attack_interval,
        "crit": 1.0 + chance / 100.0 * (stats.crit_multiplier / 100.0 - 1.0),
        "evasion": stats.archetype.evasion, "body": stats.archetype.body_radius,
        "mitigation": (1.0 - dm.armor_reduction(armour, tier) / 100.0) * (1.0 - resisted / 100.0),
        "mods": tuple(modifiers), "context": context, "volley": volley,
        "reach": melee_reach().get(kind), "dominion": kind == "Succubus",
    }


@functools.lru_cache(maxsize=None)
def melee_reach() -> dict[str, float]:
    """Each kind's melee reach in metres, measured from the character's centre to the creature's, as its class states
    it (`DesignedMeleeReachCm`); a kind whose class states none is left out, and strikes from range. The Imp's 1.32 m
    is where its second rank stands, which is how its class sets it."""
    reach = {}
    for path in (SOURCE / "Character").glob("Cataclysm*Character.h"):
        found = re.search(r"static constexpr float DesignedMeleeReachCm\s*=\s*([\d.]+)f;",
                          path.read_text(encoding="utf-8"))
        if found:
            name = path.name[len("Cataclysm"):-len("Character.h")]
            reach[creature_name(name)] = float(found.group(1)) / 100.0
    if "Imp" not in reach or "Brute" not in reach:
        raise AssertionError("the melee reaches could not be read from the creature classes")
    return reach


def melee_front(creatures: list[dict], player_body: float) -> list[dict]:
    """WHICH OF `creatures` STRIKE THE CHARACTER THIS MOMENT, under "ranks". A judgement of 2026-12-16 on the game's
    own geometry, the coordinating session's condition on the floor sequence:

    * a melee creature stands in rings round the character, as `imp_ranks` places the Imps: its rank k stands at the
      character's body plus 2k + 1 of its own bodies, and there covers 2 x arcsin(body / distance) of the circle;
    * the creatures take places in list order, each in the first rank with room left, and strike only from a rank its
      reach reaches (`melee_reach`), so 7 Imps at 0.72 m and 13 at 1.32 m strike, and 5 creatures of 0.48 m;
    * the rest wait behind and step in as those in front die, since the list is asked again each step;
    * a kind with no melee reach strikes from where it stands, whatever stands round the character.

    Ranks of creatures of different sizes are counted as if each stood behind its own kind. The character's own blows
    still count every living creature as standing round it (`imps_reached`), the ranged ones too: a limit."""
    used: list[float] = []
    striking = []
    for foe in creatures:
        reach = foe.get("reach")
        if reach is None:
            striking.append(foe)
            continue
        body = foe["body"]
        rank = 0
        while True:
            distance = player_body + (2 * rank + 1) * body
            if distance > reach + 1e-6:
                break
            if rank == len(used):
                used.append(0.0)
            width = 2.0 * math.degrees(math.asin(min(1.0, body / distance)))
            if used[rank] + width <= 360.0 + 1e-9:
                used[rank] += width
                striking.append(foe)
                break
            rank += 1
    return striking


@functools.lru_cache(maxsize=None)
def escort_one_group_in() -> int:
    """`FCataclysmFloorPopulator::SuccubusEscortsOnePackIn`: one group in this many is joined by an escort."""
    return int(read_constants()["escort_one_group_in"])


@functools.lru_cache(maxsize=None)
def potion_charges_by_rung() -> tuple[float, ...]:
    """The charges a kill adds to every potion slot, by the dead creature's rarity rung from Common
    (`UCataclysmPotions::ChargesForKillOf`): Path of Exile's normal, magic, rare and unique figures."""
    found = re.search(r"static constexpr float ByRung\[\]\s*=\s*\{([^}]*)\};",
                      POTIONS_SOURCE.read_text(encoding="utf-8"))
    if found is None:
        raise AssertionError(f"the charges a kill adds are not where {POTIONS_SOURCE.name} kept them")
    return tuple(float(value.strip().rstrip("f")) for value in found.group(1).split(","))


def draw_pack(key: str, cataclysm: str, *, floors: int, floor: int, dungeon_type: str = "Basic",
              subtype: str = "None", modifier_score: float = 0.0, ring: str = "Outpost", tier: int = 1,
              first_tier_scale: float | None = None, modifiers: bool = False, squads: bool = False,
              escorts: bool = False, played: bool = False) -> list[dict]:
    """The group one floor's fight is against: a kind drawn at the game's weights from `cataclysm`'s groups, then each
    of its creatures' rarity drawn on its own at the spawn weights, as the game draws it
    (`ACataclysmGameMode`'s "EVERY CREATURE DRAWS ITS OWN, INDEPENDENTLY"). Seeded by `key`, so the same floor of the
    same dungeon draws the same group in every measurement.

    Each creature's figures are the simulation's stat block for it on this floor (`enemy_stats.strength_on_floor`),
    which reads `game/Data/EnemyArchetypes.csv` and `EnemyRarities.csv`: health, energy shield, damage, attack
    interval, critical strikes as their expected value, evasion, body radius, and what of the character's blows its
    armour and resistance let through (`damage.armor_reduction`, `damage.effective_resistance`, the order
    `damage.resolve` takes). ONLY ITS BASIC ATTACK: a kind's own skills (the Brute's rock, the Warden's roar, the
    Hellhound's charge, the Sentinel's bolts from range) are a limit of this model, as is where a creature stands --
    every one of them stands in contact, the Sentinel too.

    `modifiers` DRAWS EACH CREATURE'S MODIFIERS (`draw_modifiers`) from a stream of its own, seeded by `key`, so the
    group and its rarities are the same with and without them. `squads` GIVES A WAR DUNGEON'S FLOOR A WAR SQUAD
    (`draw_squad`); without it, the stand-in's groups, whose creatures draw the stand-in's modifiers.

    `escorts` JOINS ONE GROUP IN FOUR TO ITS CATACLYSM'S ESCORT, last in the list, as `FCataclysmFloorPopulator` places
    it: the game draws a 1 in `SuccubusEscortsOnePackIn` chance for each group, and the escort is a Lich on a Death
    floor and a Succubus otherwise, at a rarity drawn on its own. ON A VOID FLOOR THE GAME'S ESCORT IS THE ANGLER SINCE
    2026-12-23 (`EscortFor`); the Succubus stands in for it here, as Demonic's groups do for the Void's. A War floor places squads and no
    escort. From streams of their own, so the group is the same with and without escorts. The game places the escort
    only where a cell stands within its aura of the group; every group here is given that cell."""
    rng = random.Random(key)
    mod_rng = random.Random(f"{key}/modifiers")
    drawn_from = pool_of(cataclysm, squads)
    context = (tier, dungeon_type, subtype, floors, floor, modifier_score, ring, first_tier_scale, cataclysm)
    if cataclysm == "War" and squads:
        return draw_squad(rng, mod_rng, context, modifiers, played=played)
    groups = read_pack_kinds()[cataclysm if cataclysm in ("Death", "War") else "Demonic"]
    kind, count, _ = rng.choices(groups, weights=[weight for _, _, weight in groups])[0]
    rarities = rarity_draw()
    pack = []
    for _ in range(count):
        rarity = rng.choices([name for name, _ in rarities], weights=[weight for _, weight in rarities])[0]
        drawn = draw_modifiers(mod_rng, drawn_from, rarity) if modifiers else []
        pack.append(make_creature(kind, rarity, context, drawn, played=played))
    if escorts and cataclysm != "War":
        escort_rng = random.Random(f"{key}/escort")
        if escort_rng.randrange(escort_one_group_in()) == 0:
            rarity = escort_rng.choices([name for name, _ in rarities], weights=[weight for _, weight in rarities])[0]
            drawn = (draw_modifiers(random.Random(f"{key}/escort/modifiers"), drawn_from, rarity) if modifiers
                     else [])
            pack.append(make_creature("Lich" if cataclysm == "Death" else "Succubus", rarity, context, drawn,
                                      played=played))
    return pack


def imp_pack(constants, rules) -> list[dict]:
    """The pack a fight is against when it is given none: `imp_count` Common Imps of `imp_health` striking for
    `imp_damage` every `imp_interval`, with no armour, no energy shield and no critical strikes, evading as the Imp's
    row states when the fight models evasion. The fight every caller had before "kinds"."""
    imp = {"kind": "Imp", "rarity": "Common", "health": float(constants["imp_health"]), "shield": 0.0,
           "damage": float(constants["imp_damage"]), "interval": float(constants["imp_interval"]), "crit": 1.0,
           "evasion": read_imp_evasion() if "evasion" in rules else 0.0, "mitigation": 1.0,
           "body": float(constants["imp_body_radius_cm"]) / 100.0, "reach": melee_reach()["Imp"]}
    return [dict(imp) for _ in range(int(constants["imp_count"]))]


def imp_ranks(constants, count: int, body: float | None = None) -> list[tuple[float, int]]:
    """(distance from the character's centre in metres, how many fit) for each rank of a pack, enough ranks for
    `count`. The rule `ACataclysmImpCharacter::DesignedMeleeReachCm` states: bodies cannot overlap, so a pack queues in
    rings, a body of radius r standing D out covers 2 x arcsin(r / D) of the circle, and each rank stands one body
    further out. With the 0.42 m character and the 0.30 m Imp: 7 at 0.72 m, then 13 at 1.32 m. `body` is the
    creatures' radius in metres, the Imp's when not given; every creature of a group shares one."""
    if body is None:
        body = float(constants["imp_body_radius_cm"]) / 100.0
    distance = float(constants["player_body_radius_cm"]) / 100.0 + body
    ranks, placed = [], 0
    while placed < count:
        fit = max(1, int(360.0 // (2.0 * math.degrees(math.asin(min(1.0, body / distance))))))
        ranks.append((distance, fit))
        placed += fit
        distance += 2.0 * body
    return ranks


def imps_reached(alive: int, shape: dict, ranks: list[tuple[float, int]], body: float) -> int:
    """How many of `alive` Imps one blow of `shape` hits. THE AREA RULE, a judgement of 2026-12-16 built on the game's
    own geometry and hit test (`docs/DECISIONS.md`), since the genre's planners count damage against one target and
    leave the count of enemies to the player:

    * the living Imps stand on `imp_ranks`, the first rank filled first, so a survivor moves up when one in front dies;
    * a blow hits every Imp whose body overlaps its shape, as the game's sweeps do: within `Radius` plus the body, and
      for a cone within half its `Angle` plus arcsin(body / distance) of the aim;
    * it is aimed at a living Imp of the first rank, so it always hits one, and that rank's Imps are counted by place;
      a further rank's are counted as the cone's share of it, rounded, since where they stand against the aim is not
      known;
    * `MaxTargets` caps it, as the game caps it (the Greataxe's basic attack states 1).

    A shape with no `Radius` hits one. A projectile is counted as a circle of its `Radius` round the character, because
    the game launches it from the character's centre (`UCataclysmSkillTemplate::CastOrigin`) and its first sweep
    starts there (`ACataclysmProjectile::HitAlongStep`); a leap is counted as landing where the character stands."""
    if alive <= 0:
        return 0
    radius = float(shape.get("Radius", 0.0) or 0.0)
    if radius <= 0.0:
        return 1
    angle = float(shape.get("Angle", 360.0) or 360.0)
    caught, left = 0, alive
    for index, (distance, fit) in enumerate(ranks):
        here = min(left, fit)
        left -= here
        if here > 0 and distance - body <= radius:
            half = angle / 2.0 + math.degrees(math.asin(min(1.0, body / distance)))
            if half >= 180.0:
                caught += here
            elif index == 0:
                caught += min(here, 1 + 2 * int(half // (360.0 / here)))
            else:
                caught += min(here, int(round(here * 2.0 * half / 360.0)))
        if left <= 0:
            break
    caught = max(1, caught)
    most = shape.get("MaxTargets")
    if isinstance(most, float) and most > 0.0:
        caught = min(caught, int(most))
    return min(caught, alive)


def skills_for_the_fight(slots, constants, weapon, rules) -> dict[str, dict]:
    """slot -> what the fight uses it for: the slot's generic figures, and under the corrected fight's rules the
    starting character's own row's figures ("rows"), its shape ("area") and whether its hits are area damage, which
    an Imp cannot evade. A spin -- a Strike stating `Duration` and `Interval` -- strikes once at its start and every
    interval to the end, and then its `FinalHitPercent` (`UCataclysmStrikeSkill::Finish`, issue #3019): Pyroclasm's 3 s
    at 0.5 s is seven swings and the final hit. A row stating `Returns` hits each Imp going out and coming back."""
    rows = read_starting_skills(constants) if rules & {"area", "rows", "aura", "evasion"} else {}
    out: dict[str, dict] = {}
    for slot, spec in slots.items():
        entry = dict(spec, shape={}, area_damage=False, hits=1, spin=None)
        if slot == "Basic" and "area" in rules:
            entry["shape"] = weapon.get("basic_shape", {})
        row = rows.get(slot)
        if row is not None:
            entry["area_damage"] = row["area_damage"]
            if "area" in rules or slot == "Aura":
                entry["shape"] = row["params"]
            if "rows" in rules or slot == "Aura":
                for key in ("damage", "cooldown", "mana", "use_time"):
                    if row[key] is not None:
                        entry[key] = row[key]
                if slot == "Heavy" and "played" in rules:
                    entry.update(PLAYED_HEAVY)
                params = row["params"]
                entry["hits"] = 2 if params.get("Returns") else 1
                duration, interval = params.get("Duration", 0.0), params.get("Interval", 0.0)
                if slot != "Aura" and isinstance(duration, float) and isinstance(interval, float) \
                        and duration > 0.0 and interval > 0.0:
                    entry["spin"] = (duration, interval, float(params.get("FinalHitPercent", 0.0)) / 100.0)
        out[slot] = entry
    return out


def fight(class_name: str, level: int, *, lines, constants, slots, weapon,
          tier: int = 1, use_skills: bool = True, burn_per_second: float = 0.0,
          slot_factor: dict | None = None, dealt: dict | None = None, fight_model=None,
          counted: dict | None = None, pack: list[dict] | None = None,
          gear: tuple[float, float] | None = None, watch: list | None = None, carry: dict | None = None) -> dict:
    """A pack against one character, ten Imps when no `pack` is given. Returns who won, how long it took and the
    lowest share of health the character fell to (`lowest`).

    `pack` IS THE CREATURES, as `draw_pack` and `imp_pack` build them: each with its own health, energy shield, damage,
    attack interval, critical strikes, evasion, body and the share of the character's blows its defences let through.
    Each swings on its own clock from the fight's start, and one killed in a step still swings in it. A creature's
    modifiers (its "mods", which `draw_pack` draws under "modifiers") act as the game's code does, each described where
    it acts; one `MODELLED_MODIFIERS` does not name does nothing.

    `watch`, WHEN GIVEN, RECEIVES THE CREATURES AS THE FIGHT LEFT THEM, those that rose or were copied too, for the
    tests that ask what a modifier did to a creature.

    `carry` IS WHAT AN EARLIER FIGHT OF THE SAME DUNGEON LEFT THE CHARACTER, under "sequence": the "carry" a won fight
    returns, with "rest", the seconds since it ended. The character starts with that health and mana (as shares of
    its maxima, which a level gained between floors raises), that energy shield, its cooldowns that much further run,
    its potion slots' charges and what was left of a potion's heal, and spends the rest regenerating at its class
    line's rates and drinking down that heal. THE GAME HAS NO FASTER REGENERATION OUT OF COMBAT for a starting
    character: `SecondsOutOfCombat` is read only by stat rows that ask for it, on enchantments and passive nodes, and
    by War's Fervour. With no `carry`, the fight starts from full, as every fight did before "sequence".

    `gear` IS (HEALTH, DAMAGE) MULTIPLIERS on the class line's maximum health and the weapon's damage, for a character
    whose gear is not the starting weapon at gear level 0: the coordinating session's ruling of 2026-12-16 measures the
    model at the gear the owner's logs show as well as at level 0. Nought gear when not given.

    Everything after `level` is keyword-only, because `lines`, `constants`,
    `slots` and `weapon` are four dictionaries and passing them positionally is
    a mistake nothing would catch. The mana costs are taken at `level` and the
    weapon's sub-type bonus is applied here, so every caller fights the same way.

    `burn_per_second` IS A BURN TICKING ONCE A SECOND FOR THE WHOLE FIGHT, before the character's defences: a Hellfire
    Aura the character stands in throughout (issue #2749's enemy burn slice). Nought by default, which is the fight
    every caller had before.

    `fight_model` IS WHICH OF `CORRECTIONS` THE FIGHT MAKES; `FIGHT_MODEL` when not given, which is `PARALLEL_MODEL`
    until the game's tier 1 figures are re-set. THE PARALLEL FIGHT USES EVERY SKILL IN PARALLEL WITH THE BASIC SWINGS,
    which the game does not do, and every blow strikes one Imp. Measured on 2026-12-16 against the corrected fight, it
    overstates what the game's character deals in the opening seconds of a pack fight, where four skills land in the
    first 0.2 s on top of the basic swings, and understates what its area skills reach. THE TUNED TIER 1 DAMAGE SCALES
    AND THE HELLFIRE AURA'S BURN SHARE WERE SET UNDER IT, which is why the guards still use it.

    FOR THE SKILL-LEVEL MEASUREMENT (issue #2764, `sim/analyse_opening.py` section 5), and for nothing this file
    asserts: `slot_factor` multiplies a rotation slot's blow by its skill level's factor, and `dealt`, when given,
    gathers the health each slot removed. Neither is passed by any test here, so the guard fights as it did.
    `counted`, when given, gathers how many Imps each slot's blows struck, for `sim/analyse_enemy_burn_and_thorns.py`,
    which counts the hits a Thorns of Glass carrier takes.
    """
    rules = FIGHT_MODEL if fight_model is None else frozenset(fight_model)
    unknown = set(rules) - set(CORRECTIONS) - set(OPEN_QUESTIONS) - set(CHECK_RULES)
    if unknown:
        raise ValueError(f"unknown corrections {sorted(unknown)}; the known ones are {CORRECTIONS + OPEN_QUESTIONS}")

    def line(name: str) -> float:
        return stat(lines, constants, class_name, name, level)

    skills = slots_at_level(skills_for_the_fight(slots, constants, weapon, rules), lines, constants, level)
    weapon = weapon_against_health(weapon, constants)

    figures = modifier_figures()
    health_gear, damage_gear = gear if gear is not None else (1.0, 1.0)
    max_health, max_shield = line("max_health") * health_gear, line("max_energy_shield")
    max_mana = line("max_mana")
    health, shield, mana = max_health, max_shield, max_mana
    leech = line("life_leech") / 100.0
    through = share_of_a_hit_taken(lines, constants, class_name, level, tier)

    # A CREATURE'S MODIFIERS, AS THE GAME PLAYS THEM (step A2, the coordinating session's ruling of 2026-12-16). Each
    # is read from `UCataclysmEnemyModifiers` and named beside where it acts below. THE TIMED ONES RUN FROM THE FIGHT'S
    # START: the game runs them on a clock from the creature's spawn, which nothing ties to when the character arrives,
    # so starting them with the fight is a judgement. Infernal Sacrifice first acts at 6 s, Spectral Shift first goes
    # out at 15 s, Unholy Sigils first at 20 s and Inferno Charge first lands at 12 s.
    def born(foe: dict, at: float) -> dict:
        mods = frozenset(foe.get("mods", ())) & MODELLED_MODIFIERS
        return dict(foe, since=0.0, max=foe.get("max", foe["health"]), max_shield=foe.get("max_shield", foe["shield"]),
                    m=mods, quiet_since=-1.0e9,
                    out_until=-1.0, sigil_until=-1.0, fast_until=-1.0, charm_ready=at, thorns_ready=at,
                    clocks={}, leech=[], done=False, increased=foe.get("increased", 1.0),
                    volley=foe.get("volley", 1.0), drummed_until=-1.0, silent_until=-1.0, dueled=False)

    foes = [born(foe, 0.0) for foe in (imp_pack(constants, rules) if pack is None else pack)]
    # THE SUCCUBUS'S DOMINION IS A MODIFIER IN ALL BUT NAME, so a group with one plays the modifiers' clocks.
    modded = any(foe["m"] or foe.get("dominion") for foe in foes)
    led = any(foe.get("leader") for foe in foes)
    commander = 1.0 + figures["CommanderIncreasePercent"] / 100.0
    strike_back = figures["StrikeBackDamagePercent"] / 100.0
    drums = 1.0 + figures["DrumsOfWarIncreasePercent"] / 100.0
    relentless = PLAYED_RELENTLESS_HEALTH_PER_SECOND_SHARE if "played" in rules else figures["RelentlessHealthPerSecondShare"]
    volleys: list[tuple[float, dict]] = []
    tick_share = share_of_a_tick_taken(lines, constants, class_name, level)
    # What the character's side holds against it: Infernal Brand's shared stacks, Mortal Reminder's healing ceiling,
    # Beguiling's charm, Final Curse, Soul Tether's degeneration, and the burns of Hellfire Aura and Inferno Charge's
    # path.
    brand = 0
    brand_until = ceiling = ceiling_until = charmed_until = cursed_until = -1.0
    hellfire = hellfire_until = 0.0
    hellfire_leech: dict | None = None
    paths: list[list[float]] = []
    tether_left = tether_per_tick = 0.0
    since_mod_tick = 0.0
    reflected = 0.0
    rise_count = 0
    ranks = imp_ranks(constants, len(foes), foes[0]["body"]) if "area" in rules and foes else []
    player_body = float(constants["player_body_radius_cm"]) / 100.0
    front_of: tuple = ()
    front: set[int] = set()
    dominions = 0
    body = foes[0]["body"] if "area" in rules and foes else 0.0
    # THE SUB-TYPE BONUS MEETS HEALTH AND NOT AN ENERGY SHIELD (`damage.resolve`): the weapon's damage already carries
    # it, so a blow is divided by it where a shield takes it.
    bonus = 1.0 + float(constants["subtype_bonus"]) / 100.0 if weapon.get("subtype") == HEALTH_SUBTYPE else 1.0
    lowest = 1.0

    # THE EXPECTED VALUE OF A CRITICAL STRIKE: the default skill chance, which every starting row takes (each states
    # -1), at the class's critical multiplier plus the weapon's implicit one.
    crit = 1.0
    if "crit" in rules:
        chance = float(constants["default_skill_crit_chance"]) / 100.0
        multiplier = (line("crit_multiplier") + weapon.get("crit_multiplier", 0.0)) / 100.0
        crit = 1.0 + chance * (multiplier - 1.0)
    # AN EVADED BLOW DEALS NOTHING, as its expected value, at each creature's own evasion (`strike`). Area damage
    # cannot be evaded (`FCataclysmHitDelivery`).

    ready = {slot: 0.0 for slot in ROTATION}
    if "ultimate-spent" in rules and "Ultimate" in skills:
        ready["Ultimate"] = skills["Ultimate"]["cooldown"]
    elapsed = since_basic = since_tick = since_aura = 0.0
    busy = 0.0
    spinning: list[tuple[float, str, float]] = []
    potion_left = potion_rate = 0.0
    drunk = False
    # THE GAME'S POTIONS, under "sequence": four slots of charges, full on entering a dungeon (`RefillAll`), a drink
    # spending a slot's `ChargesPerDrink` and healing its share of maximum health over its seconds, one heal at a time
    # (`AHealIsRunning`), and every kill adding its rung's charges to every slot, up to `MaxCharges`.
    from cataclysm_sim import enemy_stats as es

    sequence = "sequence" in rules
    per_drink = float(constants["potion_charges_per_drink"])
    most_charges = float(constants["potion_max_charges"])
    potion_charges = [most_charges] * int(constants["potion_slots"])
    by_rung = potion_charges_by_rung()
    if carry is not None:
        rest = carry["rest"]
        potion_charges = list(carry["charges"])
        potion_rate = float(constants["potion_heal_share"]) * max_health / float(constants["potion_heal_seconds"])
        potion_left = carry["potion_left"] * max_health
        paid = min(potion_left, potion_rate * rest)
        potion_left -= paid
        health = min(max_health, carry["health"] * max_health + line("health_regen") * rest + paid)
        shield = min(max_shield, carry["shield"] + line("energy_shield_regen") * rest)
        mana = min(max_mana, carry["mana"] * max_mana + line("mana_regen") * rest)
        ready = {slot: max(0.0, carry["ready"].get(slot, 0.0) - rest) for slot in ROTATION}
    swing_gap = 1.0 / weapon["speed"]
    tick = burn_per_second * share_of_a_tick_taken(lines, constants, class_name, level)

    def heal(amount: float) -> None:
        """Every heal of the character's health, under Mortal Reminder's ceiling while it lasts: the health just after
        the carrier's last hit (`UCataclysmRegeneration::HealthHealingCeiling`, which `TopUp` consults for
        regeneration, leech and a potion alike)."""
        nonlocal health
        if elapsed < ceiling_until:
            health = max(health, min(max_health, ceiling, health + amount))
        else:
            health = min(max_health, health + amount)

    def protected(foe: dict) -> bool:
        """Unholy Sigils: a blow that would kill a creature standing in another's sigil holds it at 1 health
        (`UCataclysmEnemyModifiers::IsProtectedBySigil`). The caster's own sigil does not cover it; every creature
        here stands inside the 12 m circle."""
        return any(other is not foe and other["sigil_until"] > elapsed for other in foes)

    def lose(foe: dict, amount: float) -> float:
        """Take `amount` from a creature's health, under the sigil's hold; what it lost."""
        remaining = foe["health"]
        after = remaining - amount
        if after <= 0.0 and modded and protected(foe):
            after = min(remaining, 1.0)
        foe["health"] = max(0.0, after)
        return remaining - foe["health"]

    def tether(amount: float) -> None:
        """Soul Tether: a tenth of the health the carrier lost, added to what the last tether still had to deal and
        spread over a fresh four seconds, a tick a second (`UCataclysmEnemyModifiers::TetherOnHealthLost`)."""
        nonlocal tether_left, tether_per_tick
        tether_left += amount * figures["SoulTetherShareOfHealthLost"]
        tether_per_tick = tether_left / figures["SoulTetherSeconds"]

    def strike(amount: float, slot: str = "Basic", targets: int = 1, area: bool = False,
               projectile: bool = False) -> None:
        nonlocal charmed_until, reflected
        struck = 0
        for foe in foes:
            if struck >= targets:
                return
            remaining = foe["health"]
            if remaining > 0.0:
                struck += 1
                # SPECTRAL SHIFT EMPTIES EVERY BLOW while the creature is out (`UCataclysmVitalAttributeSet`).
                if foe["out_until"] > elapsed:
                    continue
                hit = amount * foe["mitigation"]
                if not area:
                    hit *= 1.0 - foe["evasion"] / 100.0
                # BEGUILING: while charmed, a blow without the area tag deals nothing to any creature carrying it.
                if elapsed < charmed_until and not area and "Demonic_Beguiling" in foe["m"]:
                    hit = 0.0
                # PHALANX: 10% damage reduction for each other living creature within 5 m, every one here, held at the
                # cap (`UCataclysmDamageCalculation::EffectiveDamageReduction`). SHIELD WALL: a quarter of a
                # projectile's blow (`ACataclysmProjectile::HitOne`), whatever else hits in full.
                if "War_Phalanx" in foe["m"]:
                    others = sum(1 for o in foes if o is not foe and o["health"] > 0.0 and o["out_until"] <= elapsed)
                    hit *= 1.0 - min(figures["DamageReductionCap"],
                                     figures["PhalanxDamageReductionPerAlly"] * others) / 100.0
                if projectile and "War_Shield_Wall" in foe["m"]:
                    hit *= figures["ShieldWallProjectileDamageShare"]
                absorbed = 0.0
                if foe["shield"] > 0.0:
                    taken = min(foe["shield"], hit / bonus)
                    foe["shield"] -= taken
                    hit = (hit / bonus - taken) * bonus
                    absorbed = taken
                if dealt is not None:
                    dealt[slot] = dealt.get(slot, 0.0) + min(remaining, hit)
                if counted is not None:
                    counted[slot] = counted.get(slot, 0) + 1
                kept = hit
                # SACRIFICIAL BOND: the carrier keeps its share of what reached its health, and each ally within 6 m
                # takes an even part of the rest straight off its health (`ShareOfDamageKept`).
                if "Demonic_Sacrificial_Bond" in foe["m"] and hit > 0.0:
                    allies = [o for o in foes if o is not foe and o["health"] > 0.0 and o["out_until"] <= elapsed]
                    if allies:
                        kept = hit / (len(allies) + 1)
                        for ally in allies:
                            lose(ally, (hit - kept) / len(allies))
                lost = lose(foe, kept) if modded else remaining - max(0.0, remaining - hit)
                if not modded:
                    foe["health"] = max(0.0, remaining - hit)
                if lost > 0.0 or absorbed > 0.0:
                    foe["quiet_since"] = elapsed
                if lost > 0.0 and foe["m"]:
                    if "Death_Soul_Tether" in foe["m"]:
                        tether(lost)
                    # BEGUILING'S CHARM: any blow that reached the carrier's health, two seconds, then ten before the
                    # same carrier charms again (`CharmWhoeverStruck`).
                    if "Demonic_Beguiling" in foe["m"] and elapsed >= foe["charm_ready"]:
                        charmed_until = max(charmed_until, elapsed + figures["BeguilingSeconds"])
                        foe["charm_ready"] = elapsed + figures["BeguilingCooldownSeconds"]
                # THORNS OF GLASS, HITS ONLY: the project owner's ruling of 2026-12-16, "Your attacks and skills set it
                # off. Auras, burns, poison and other damage-over-time effects don't." Once per the carrier's attack
                # interval, the first at once, for its attack damage through the character's defences
                # (`UCataclysmRetaliation::StrikeBack`, `TakeAStrikeBackIfDue`). THE AURA'S PULSE IS A HIT IN THE GAME,
                # refused because an aura skill dealt it (`UCataclysmSkillEffects::IsAnAurasPulse`); a blow marked as
                # damage over time is refused as well, and this fight deals none. As built on the branch
                # fix/thorns-answer-hits-only, confirmed by the session building it on 2026-12-16; that branch had not
                # been compiled or merged when this was written.
                # Under "played", as the logs were played, the aura's blows set it off too, for its whole attack damage: it
                # is a fifth of it since 2026-12-30.
                if ("Generic_Thorns_of_Glass" in foe["m"] and (slot != "Aura" or "played" in rules)
                        and (lost > 0.0 or absorbed > 0.0)
                        and elapsed >= foe["thorns_ready"]):
                    reflected += foe["damage"] * (1.0 if "played" in rules else strike_back)
                    foe["thorns_ready"] = elapsed + gap_of(foe)
                heal(hit * leech)

    def gap_of(foe: dict) -> float:
        """A creature's seconds between attacks, a fifth faster under Commander (Horde Leader's rage, Infernal
        Sacrifice's buff, War's Commander, a living Succubus's Dominion on every creature but itself) and half again
        under Drums of War, the two multiplying (`ACataclysmEnemyCharacter::SecondsBetweenAttacks`). Commander is one
        effect whatever grants it, so two grants do not multiply."""
        commanded = foe["fast_until"] > elapsed or dominions - (1 if foe.get("dominion") else 0) > 0
        hastened = (commander if commanded else 1.0) * (drums if foe["drummed_until"] > elapsed else 1.0)
        return foe["interval"] / hastened if hastened != 1.0 else foe["interval"]

    def swing(foe: dict) -> float:
        """One creature's hit before the character's defences. GRAVE TOUCH: half again while the character is below
        half health (`GraveTouchMultiplier`, which reads the defender's health). UNDYING WILL'S RISEN creature: 50%
        increased damage."""
        return foe["damage"] * foe["crit"] * raised(foe)

    def raised(foe: dict) -> float:
        """What Grave Touch and Undying Will multiply a creature's hit by: 1.0 for every other creature."""
        touched = "Death_Grave_Touch" in foe["m"] and health < figures["GraveTouchBelowHealthShare"] * max_health
        return (figures["GraveTouchDamageMultiplier"] if touched else 1.0) * foe["increased"] * foe["volley"]

    def blow(slot: str, percent: float) -> None:
        spec = skills[slot]
        amount = weapon["damage"] * percent * crit * damage_gear
        if slot != "Basic":
            amount *= (slot_factor or {}).get(slot, 1.0)
        alive_now = sum(1 for foe in foes if foe["health"] > 0.0)
        targets = imps_reached(alive_now, spec["shape"], ranks, body) if "area" in rules else 1
        # A PROJECTILE IS A SKILL WHOSE SHAPE HAS A SPEED: the starting character's Emberhurl.
        strike(amount, slot, targets, spec["area_damage"], "Speed" in spec["shape"])

    def curse(slot: str) -> None:
        """Final Curse: each skill but the basic attack used while cursed costs 5% of maximum health, an area hit the
        character's defences meet (`FinalCurseOnSkillUse`)."""
        nonlocal self_hit
        if slot != "Basic" and elapsed < cursed_until:
            self_hit += figures["FinalCurseMaximumHealthPercentPerUse"] / 100.0 * max_health * through

    def settle_deaths() -> None:
        """What a creature's death sets off (`ACataclysmDungeonGameMode`'s death notice, `RallyAlliesOnDeath`,
        `NoteDeathOfACarrier`), whoever killed it: Horde Leader's rage on the others, Final Curse on the character,
        Undying Will's rising and Haunting's copy."""
        nonlocal cursed_until, rise_count
        for foe in list(foes):
            if foe["health"] > 0.0 or foe["done"]:
                continue
            foe["done"] = True
            # A KILL ADDS ITS RUNG'S CHARGES TO EVERY POTION SLOT (`NoteEnemyKilled`): a creature 1 On 1 took is not
            # the character's kill.
            if sequence and not foe.get("eaten"):
                rung = es.rarity_step(foe["rarity"])
                added = by_rung[rung] if 0 <= rung < len(by_rung) else by_rung[0]
                potion_charges[:] = [min(most_charges, held + added) for held in potion_charges]
            # A WAR SQUAD'S LEADER FALLS: no member starts an attack for two seconds (`LeaderFallPauseSeconds`).
            if foe.get("leader"):
                for other in foes:
                    other["silent_until"] = max(other["silent_until"], elapsed + figures["LeaderFallPauseSeconds"])
            if not foe["m"]:
                continue
            if "Generic_Horde_Leader" in foe["m"]:
                for other in foes:
                    if other is not foe and other["health"] > 0.0:
                        other["fast_until"] = max(other["fast_until"], elapsed + figures["HordeLeaderSeconds"])
            if "Death_Final_Curse" in foe["m"]:
                cursed_until = max(cursed_until, elapsed + figures["FinalCurseSeconds"])
            context = foe.get("context")
            if context is None:
                continue
            # UNDYING WILL: at once, a new creature of its kind and rung with modifiers drawn afresh, at half its
            # maximum health and 50% increased damage, which never rises again (`MakeUndyingWillRisen`).
            if "Death_Undying_Will" in foe["m"] and not foe.get("risen"):
                rise_count += 1
                fresh = draw_modifiers(random.Random(f"{context}/{rise_count}/risen"),
                                       pool_of(context[8], "squads" in rules), foe["rarity"])
                risen = born(make_creature(foe["kind"], foe["rarity"], context, fresh, played="played" in rules),
                             elapsed)
                risen.update(risen=True, health=risen["max"] * figures["UndyingWillHealthShare"],
                             increased=1.0 + figures["UndyingWillDamageIncreasedPercent"] / 100.0)
                foes.append(risen)
            # HAUNTING: a Common of its kind with no modifiers at half its health, which leaves no copy
            # (`MakeSpectralCopy`). Its hits cut the character's resistances, which a starting character has none of.
            if "Death_Haunting" in foe["m"] and not foe.get("copy"):
                copy = born(make_creature(foe["kind"], "Common", context, [], played="played" in rules), elapsed)
                copy.update(copy=True, health=copy["max"] * figures["HauntingCopyHealthShare"])
                foes.append(copy)

    while elapsed < FIGHT_LIMIT_SECONDS:
        living = [foe for foe in foes if foe["health"] > 0.0]
        alive = len(living)
        if alive == 0:
            if watch is not None:
                watch.extend(foes)
            return {"won": True, "seconds": round(elapsed, 2),
                    "health_left": round(health, 1), "max_health": max_health, "lowest": lowest,
                    "carry": {"health": health / max_health, "shield": shield,
                              "mana": mana / max_mana if max_mana > 0.0 else 0.0,
                              "ready": {slot: max(0.0, ready[slot] - elapsed) for slot in ready},
                              "charges": list(potion_charges), "potion_left": potion_left / max_health, "rest": 0.0}}
        self_hit = 0.0
        charges: list[dict] = []

        if modded or "refill" in rules:
            hellfire_now = 0.0
            for foe in living:
                m = foe["m"]
                clocks = foe["clocks"]
                # A CREATURE'S SHIELD REFILLS a fifth of its maximum a second once three seconds pass without damage.
                if "refill" in rules and foe["max_shield"] > 0.0 and foe["shield"] < foe["max_shield"] and \
                        elapsed - foe["quiet_since"] >= figures["ShieldRefillDelaySeconds"]:
                    foe["shield"] = min(foe["max_shield"], foe["shield"] + figures["EnergyShieldRegenShareOfMaximum"]
                                        * foe["max_shield"] * STEP_SECONDS)
                if not m:
                    continue
                if "Generic_Relentless" in m:
                    foe["health"] = min(foe["max"], foe["health"] + relentless * foe["max"] * STEP_SECONDS)
                # BLOODTHIRSTY'S LEECH is paid in a straight line over three seconds (`UCataclysmLeech::PaidInStep`).
                for owed in foe["leech"]:
                    paid = min(owed[0], owed[1] * STEP_SECONDS)
                    owed[0] -= paid
                    foe["health"] = min(foe["max"], foe["health"] + paid)
                foe["leech"] = [owed for owed in foe["leech"] if owed[0] > 1e-12]
                for row, period in (("Death_Spectral_Shift", "SpectralShiftIntervalSeconds"),
                                    ("Demonic_Unholy_Sigils", "SigilIntervalSeconds"),
                                    ("Demonic_Infernal_Sacrifice", "SacrificeIntervalSeconds"),
                                    ("Demonic_Inferno_Charge", "InfernoChargeIntervalSeconds")):
                    if row not in m:
                        continue
                    clocks[row] = clocks.get(row, 0.0) + STEP_SECONDS
                    if clocks[row] < figures[period] - 1e-9:
                        continue
                    clocks[row] = 0.0
                    if row == "Death_Spectral_Shift":
                        foe["out_until"] = elapsed + figures["SpectralShiftOutSeconds"]
                    elif row == "Demonic_Unholy_Sigils":
                        foe["sigil_until"] = elapsed + figures["SigilSeconds"]
                    elif row == "Demonic_Infernal_Sacrifice":
                        # THE NEAREST ALLY, killed outright, and a quarter of the CARRIER's maximum health healed, with
                        # Commander on itself for eight seconds; with no ally, nothing for another six. The first ally
                        # in the list stands nearest.
                        victims = [o for o in foes if o is not foe and o["health"] > 0.0 and o["out_until"] <= elapsed]
                        if victims:
                            victims[0]["health"] = 0.0
                            foe["health"] = min(foe["max"],
                                                foe["health"] + figures["SacrificeHealShareOfHealth"] * foe["max"])
                            foe["fast_until"] = max(foe["fast_until"], elapsed + figures["SacrificeBuffSeconds"])
                    else:
                        charges.append(foe)
                # COMMANDER AND DRUMS OF WAR: each pulse, once a second from the fight's start, hastens every other
                # creature for two seconds (`WarAuraGrantSeconds`; all stand within the 4 m and 8 m reaches).
                if ("War_Commander" in m or "War_Drums_of_War" in m) and foe["health"] > 0.0:
                    clocks["pulse"] = clocks.get("pulse", 0.0) + STEP_SECONDS
                    if clocks["pulse"] >= figures["AuraPulseIntervalSeconds"] - 1e-9:
                        clocks["pulse"] = 0.0
                        for other in foes:
                            if other is foe or other["health"] <= 0.0:
                                continue
                            if "War_Commander" in m:
                                other["fast_until"] = max(other["fast_until"], elapsed + figures["WarAuraGrantSeconds"])
                            if "War_Drums_of_War" in m:
                                other["drummed_until"] = max(other["drummed_until"],
                                                             elapsed + figures["WarAuraGrantSeconds"])
                # ARTILLERY BARRAGE: every six seconds, shells landing a second and a half later, each an area blow of
                # 1.5 of the carrier's attack damage, never critical, called off if the carrier falls first. How many
                # land on a character standing still is `ARTILLERY_SHELL_HITS`, an estimate.
                if "War_Artillery_Barrage" in m:
                    clocks["artillery"] = clocks.get("artillery", 0.0) + STEP_SECONDS
                    if clocks["artillery"] >= figures["ArtilleryBarrageIntervalSeconds"] - 1e-9:
                        clocks["artillery"] = 0.0
                        volleys.append((elapsed + figures["ArtilleryBarrageWarningSeconds"], foe))
                # 1 ON 1: once in the carrier's life, a second after the character is within 6 m, which is at once
                # here: every other living creature within 8 m dies, and the carrier takes half of their maximum
                # health, to its maximum and its health, and half of their attack damage.
                if "War_1_On_1" in m and not foe["dueled"] and foe["health"] > 0.0:
                    clocks["duel"] = clocks.get("duel", 0.0) + STEP_SECONDS
                    if clocks["duel"] >= figures["OneOnOneWarningSeconds"] - 1e-9:
                        foe["dueled"] = True
                        eaten = [o for o in foes if o is not foe and o["health"] > 0.0 and o["out_until"] <= elapsed]
                        share = figures["OneOnOneSharePercent"] / 100.0
                        gained = share * sum(o["max"] for o in eaten)
                        foe["max"] += gained
                        foe["health"] += gained
                        foe["damage"] += share * sum(o["damage"] for o in eaten)
                        for o in eaten:
                            o["health"] = 0.0
                            o["eaten"] = True
                # HELLFIRE AURA: a burn of 9% of the carrier's attack damage a tick, one stack, the strongest wins,
                # renewed each pulse while the character stands within 6 m and lasting four seconds after.
                if "Demonic_Hellfire_Aura" in m:
                    burn = foe["damage"] * figures["HellfireAuraBurnShareOfWeaponDamage"]
                    if burn > hellfire_now:
                        hellfire_now = burn
                        hellfire_leech = foe if "Generic_Bloodthirsty" in m else None
            if hellfire_now > 0.0:
                hellfire = hellfire_now
                hellfire_until = elapsed + 4.0
            settle_deaths()

        if "hold" not in rules:
            since_basic += STEP_SECONDS
            if since_basic >= swing_gap:
                since_basic -= swing_gap
                blow("Basic", skills["Basic"]["damage"])
                mana = min(max_mana, mana + skills["Basic"]["mana_on_hit"])

            if use_skills:
                for slot in ROTATION:
                    spec = skills.get(slot)
                    if spec and elapsed >= ready[slot] and mana >= spec["mana"]:
                        curse(slot)
                        for _ in range(spec["hits"]):
                            blow(slot, spec["damage"])
                        mana -= spec["mana"]
                        ready[slot] = elapsed + seconds_until_ready(spec, swing_gap)
                        break
        else:
            # A SPIN'S SWINGS FALL DUE while it keeps every other action waiting.
            while spinning and spinning[0][0] <= elapsed + 1e-9:
                _, slot, percent = spinning.pop(0)
                blow(slot, percent)
            if elapsed >= busy - 1e-9:
                used = False
                if use_skills:
                    for slot in HELD_ROTATION:
                        spec = skills.get(slot)
                        if spec and elapsed >= ready[slot] and mana >= spec["mana"]:
                            mana -= spec["mana"]
                            ready[slot] = elapsed + seconds_until_ready(spec, swing_gap)
                            curse(slot)
                            run = spec["use_time"] * swing_gap
                            if spec["spin"]:
                                duration, interval, final = spec["spin"]
                                swings = int(round(duration / interval)) + 1
                                spinning.extend((elapsed + i * interval, slot, spec["damage"]) for i in range(swings))
                                if final > 0.0:
                                    spinning.append((elapsed + duration, slot, final))
                                spinning.sort(key=lambda due: due[0])
                                run = max(run, duration)
                            else:
                                for _ in range(spec["hits"]):
                                    blow(slot, spec["damage"])
                            # A MOVEMENT SKILL KEEPS NOTHING WAITING (`UCataclysmSkillTemplate`, the owner 2026-12-12).
                            if slot != "Movement":
                                busy = elapsed + run
                            used = True
                            break
                if not used:
                    blow("Basic", skills["Basic"]["damage"])
                    mana = min(max_mana, mana + skills["Basic"]["mana_on_hit"])
                    busy = elapsed + swing_gap

        if "aura" in rules and "Aura" in skills:
            since_aura += STEP_SECONDS
            interval = float(skills["Aura"]["shape"].get("Interval", 1.0) or 1.0)
            if since_aura >= interval:
                since_aura -= interval
                blow("Aura", skills["Aura"]["damage"])
        # A DEATH IS SETTLED WHENEVER SOMETHING ANSWERS IT: a modifier, a squad's leader (whose fall pauses the squad
        # whether or not anyone drew a modifier) and, under "sequence", the potion charges every kill adds.
        if modded or sequence or led:
            settle_deaths()

        # EVERY CREATURE STANDING AT THE STEP'S START SWINGS ON ITS OWN CLOCK, so one killed in this step still swings.
        incoming = 0.0
        swung = 0
        hitters: list[tuple[dict, float]] = []
        dominions = sum(1 for foe in living if foe.get("dominion"))
        if "ranks" in rules:
            standing = tuple(id(foe) for foe in living)
            if standing != front_of:
                front_of = standing
                front = {id(foe) for foe in melee_front(living, player_body)}
        for foe in living:
            if foe["silent_until"] > elapsed:
                continue
            # A CREATURE WAITING BEHIND THE RANKS STARTS ITS CLOCK WHEN IT STEPS IN.
            if "ranks" in rules and id(foe) not in front:
                continue
            foe["since"] += STEP_SECONDS
            gap = gap_of(foe) if modded else foe["interval"]
            if foe["since"] >= gap:
                foe["since"] -= gap
                incoming += swing(foe)
                swung += 1
                if foe["m"]:
                    hitters.append((foe, swing(foe)))
        # INFERNO CHARGE: 150% of the carrier's hit through the character's defences, and its burning path, a quarter
        # of its attack damage a second for four seconds, which a character who stands still stands in.
        for foe in charges:
            hit = swing(foe) * figures["InfernoChargeDamagePercent"] / 100.0
            self_hit += hit * through
            hitters.append((foe, hit))
            paths.append([foe["damage"] * figures["InfernoPathPercent"] / 100.0,
                          elapsed + figures["InfernoPathSeconds"]])
        for landed in [volley for volley in volleys if volley[0] <= elapsed + 1e-9]:
            volleys.remove(landed)
            if landed[1]["health"] > 0.0:
                self_hit += (figures["ArtilleryBarrageShells"] * ARTILLERY_SHELL_HITS * figures["ArtilleryBarrageShellHits"]
                             * landed[1]["damage"] * through)
        remind = False
        for foe, hit in hitters:
            m = foe["m"]
            taken = hit * through
            # INFERNAL BRAND: a stack a hit, shared by every carrier, gone eight seconds after the last; the fifth
            # explodes for five of the carrier's hits, through the character's defences and never critical.
            if "Demonic_Infernal_Brand" in m:
                if elapsed >= brand_until:
                    brand = 0
                brand += 1
                brand_until = elapsed + figures["InfernalBrandWindowSeconds"]
                if brand >= figures["InfernalBrandCap"]:
                    brand = 0
                    self_hit += figures["InfernalBrandExplosionHits"] * foe["damage"] * through
            if "Death_Mortal_Reminder" in m:
                remind = True
            # BLOODTHIRSTY: a tenth of what it dealt, after the character's defences, paid over three seconds.
            if "Generic_Bloodthirsty" in m:
                owed = figures["BloodthirstyLeechPercent"] / 100.0 * taken
                foe["leech"].append([owed, owed / figures["PayoutSeconds"]])
        if swung:
            # ONE PRODUCT FOR A PACK THAT IS ALL ONE CREATURE, so ten Imps take the arithmetic they took before "kinds".
            same = all(swing(foe) == swing(living[0]) for foe in living)
            # (Grouped as it was, count by damage then by critical strikes, so the arithmetic is the same to the bit.)
            first = living[0]
            incoming = (swung * first["damage"] * first["crit"] * raised(first) if same else incoming) * through
        incoming += self_hit + reflected * through
        reflected = 0.0
        if incoming > 0.0:
            absorbed = min(shield, incoming)
            shield -= absorbed
            health -= incoming - absorbed
        # MORTAL REMINDER: no healing above the health just after the carrier's hit, for four seconds.
        if remind:
            ceiling = health
            ceiling_until = elapsed + figures["MortalReminderSeconds"]

        if tick > 0.0:
            since_tick += STEP_SECONDS
            if since_tick >= 1.0:
                since_tick -= 1.0
                absorbed = min(shield, tick)
                shield -= absorbed
                health -= tick - absorbed

        # THE MODIFIERS' DAMAGE OVER TIME, a tick a second through the character's flat reduction: Hellfire Aura's
        # burn, Inferno Charge's path and Soul Tether.
        if modded:
            since_mod_tick += STEP_SECONDS
            if since_mod_tick >= 1.0:
                since_mod_tick -= 1.0
                ticked = hellfire if elapsed < hellfire_until else 0.0
                paths = [path for path in paths if path[1] > elapsed]
                ticked += sum(path[0] for path in paths)
                if tether_left > 0.0:
                    paid = min(tether_left, tether_per_tick)
                    tether_left -= paid
                    ticked += paid
                ticked *= tick_share
                if ticked > 0.0:
                    absorbed = min(shield, ticked)
                    shield -= absorbed
                    health -= ticked - absorbed
                    if hellfire_leech is not None and elapsed < hellfire_until and hellfire_leech["health"] > 0.0:
                        owed = figures["BloodthirstyLeechPercent"] / 100.0 * hellfire * tick_share
                        hellfire_leech["leech"].append([owed, owed / figures["PayoutSeconds"]])

        heal(line("health_regen") * STEP_SECONDS)
        shield = min(max_shield, shield + line("energy_shield_regen") * STEP_SECONDS)
        mana = min(max_mana, mana + line("mana_regen") * STEP_SECONDS)

        # ONE POTION A FIGHT, drunk below `POTION_BELOW_SHARE` of health: `UCataclysmPotions` heals its share of maximum
        # health spread over its seconds.
        if "potion" in rules and sequence:
            full = next((index for index, held in enumerate(potion_charges) if held >= per_drink - 1e-9), None)
            if potion_left <= 0.0 and full is not None and 0.0 < health < POTION_BELOW_SHARE * max_health:
                potion_charges[full] -= per_drink
                potion_left = float(constants["potion_heal_share"]) * max_health
                potion_rate = potion_left / float(constants["potion_heal_seconds"])
        elif "potion" in rules and not drunk and 0.0 < health < POTION_BELOW_SHARE * max_health:
            drunk = True
            potion_left = float(constants["potion_heal_share"]) * max_health
            potion_rate = potion_left / float(constants["potion_heal_seconds"])
        if potion_left > 0.0 and health > 0.0:
            gained = min(potion_left, potion_rate * STEP_SECONDS)
            potion_left -= gained
            heal(gained)

        lowest = min(lowest, max(0.0, health) / max_health)
        if health <= 0.0:
            if watch is not None:
                watch.extend(foes)
            return {"won": False, "seconds": round(elapsed, 2),
                    "imps_left": alive, "max_health": max_health, "lowest": 0.0}
        elapsed += STEP_SECONDS

    if watch is not None:
        watch.extend(foes)
    return {"won": None, "seconds": FIGHT_LIMIT_SECONDS,
            "imps_left": sum(1 for foe in foes if foe["health"] > 0.0),
            "max_health": max_health, "lowest": lowest}


def test_every_constant_this_measurement_needs_was_found(constants) -> None:
    """Nothing below means anything if the parsing silently returned nothing."""
    assert set(constants) == set(CONSTANTS), (
        f"missing {sorted(set(CONSTANTS) - set(constants))}")
    for name, value in constants.items():
        assert value, f"{name} parsed as empty"


def test_the_starting_class_is_a_real_class_and_not_the_shared_line(
        constants, class_lines) -> None:
    """The whole of what issue #806 turned out to be.

    `UCataclysmClassStats::DefaultClassName` is the line a class inherits a stat
    from when it names none of its own. It is not a class anybody should play:
    it states no armour, no resistance, no block, no flat damage reduction and
    no leech. `StartingClassName` is what a character with no choice made sits
    on, and the two were the same string until 2026-08-24.
    """
    starting, shared = constants["starting_class"], constants["shared_line"]
    assert starting != shared, (
        f"the class a character starts on is {starting!r}, which is the same "
        f"shared line every class inherits stats from. That line has no "
        f"defensive layer of its own, and a character on it loses the fight "
        f"below. Point UCataclysmPlayerClassStats::StartingClassName at one of "
        f"{sorted(set(class_lines) - {shared})}. Issue #806.")
    assert starting in class_lines, (
        f"the class a character starts on is {starting!r} and "
        f"game/Data/ClassStats.csv has no such row, so every stat would fall "
        f"back to the shared line and the character would have no defences.")


def test_the_mana_a_skill_costs_rides_the_level(constants, class_lines, slots) -> None:
    """ISSUE #2749. A level 1 character pays a small share of the level 100 cost, and the level 100 character pays the
    whole of it; free stays free. The share is the shared line's maximum mana at the level over the same at 100."""
    at_one = slots_at_level(slots, class_lines, constants, 1)
    at_hundred = slots_at_level(slots, class_lines, constants, int(constants["mana_cost_reference_level"]))
    for name, spec in slots.items():
        assert at_hundred[name]["mana"] == pytest.approx(spec["mana"]), name
        assert at_one[name]["mana"] <= spec["mana"] * 0.1, name
    assert at_one["Basic"]["mana"] == 0.0
    # 12 SINCE 2026-12-16, when the Heavy lost its cooldown and was priced per use (it was 15).
    assert at_one["Heavy"]["mana"] == pytest.approx(12.0 * 50.0 / 644.0), "a 12 cost at level 1, on the 50 + 6 line"


def test_the_starting_weapon_is_slashing_and_its_bonus_counts(constants, weapon) -> None:
    """The coordinating session, 2026-11-19 (slice 2 of issue #2749): the starting weapon's Slashing sub-type counts
    in any time-to-kill sum. A greataxe that stopped being Slashing would make this file's fights wrong, so it says."""
    assert weapon["subtype"] == HEALTH_SUBTYPE
    assert weapon_against_health(weapon, constants)["damage"] == pytest.approx(weapon["damage"] * 1.10)


def test_the_starting_character_survives_a_pack_of_imps(
        constants, class_lines, slots, weapon) -> None:
    """The regression guard. This is the fight that opened issue #806."""
    class_name = constants["starting_class"]
    level = int(constants["default_level"])
    result = fight(class_name, level=level, lines=class_lines,
                   constants=constants, slots=slots, weapon=weapon)

    assert result["won"] is True, (
        f"a {class_name} at level {level} -- which is what pressing Play gives "
        f"a character nothing made or loaded -- loses to the pack of "
        f"{constants['imp_count']} Imps the sandbox places. It "
        f"{'ran out of time' if result['won'] is None else 'died'} after "
        f"{result['seconds']}s with {result.get('imps_left')} Imps still up, "
        f"starting from {result['max_health']:.0f} health.\n"
        f"Either a class stat was re-tuned, or the Imp constants in "
        f"CataclysmGameMode.h moved, or the starting weapon changed. Issue "
        f"#806 is the fight this describes.")


#: Where the shared line and the starting class still come apart.
#:
#: MOVED FROM 20 TO 10 ON 2026-09-03. The control below used to run at the
#: default level of 20, where the shared "Default" line lost and the starting
#: class won. Issue #1179 eased both affix ladders, which made every early
#: character stronger, and at level 20 the shared line now wins too -- so the
#: control stopped discriminating and started passing for the wrong reason.
#:
#: 10 WAS MEASURED RATHER THAN CHOSEN. At levels 1 and 5 both lines lost; at 15
#: and 20 both won; at 10 the shared line lost and the starting class won.
#:
#: MOVED FROM 10 TO 6 ON 2026-11-19, MEASURED AGAIN AS THIS SAYS TO. Issue #2749
#: made the fight charge a skill's mana at the character's level rather than the
#: level 100 figure, and count the Greataxe's Slashing 10% against the Imps'
#: health, so both lines win more: at 10 the shared line won with 47 health left.
#: Every level from 1 to 20 was fought. Levels 1 to 3 both lose, 8 to 20 both
#: win, and 4 to 7 come apart -- the shared line losing with 3 Imps up, the
#: starting class winning with 22 to 87 health left. 6 is that band's upper
#: middle. Re-measure it rather than nudging it if this ever fails again.
#:
#: MOVED FROM 6 TO 4 ON 2026-12-16, MEASURED AGAIN. The Heavy lost its cooldown
#: and is used again once its use time, 1.5 swings, has passed (`seconds_until_ready`),
#: so on the fight's Greataxe it is used more often than its old 1.5 seconds and
#: both lines win sooner. Every level from 1 to 20 was fought: 1 both lose, 6 to
#: 20 both win, and 2 to 5 come apart -- at 4 the shared line loses with 3 Imps
#: up and the starting class wins with 47.4 health left. 4 is that band's upper
#: middle, as 6 was of 4 to 7 before.
CONTROL_LEVEL = 4


def test_the_shared_line_still_loses_a_fight_the_starting_class_wins(
        constants, class_lines, slots, weapon) -> None:
    """Proves the measurement can tell the two apart.

    Without this, a bug making every fight winnable would leave the test above
    passing and saying nothing. The shared line losing is the reason the
    starting class was changed, so it is the control.

    BOTH HALVES ARE ASSERTED AT THE SAME LEVEL, which the earlier version did
    not do -- it only checked that the shared line lost, at a different level
    from the test it was controlling for. Checking the pair at one level is what
    actually demonstrates the fight discriminates, rather than demonstrating
    that some character loses somewhere.
    """
    shared, starting = constants["shared_line"], constants["starting_class"]

    lost = fight(shared, level=CONTROL_LEVEL, lines=class_lines,
                 constants=constants, slots=slots, weapon=weapon)
    won = fight(starting, level=CONTROL_LEVEL, lines=class_lines,
                constants=constants, slots=slots, weapon=weapon)

    assert lost["won"] is False, (
        f"the shared {shared!r} line now WINS the pack fight at level "
        f"{CONTROL_LEVEL}, so this control no longer tells a survivable "
        f"starting class from an unsurvivable one. That is not necessarily a "
        f"failure -- characters getting stronger is what moved it from level 20 "
        f"to level 10 on 2026-09-03 -- but the level has to be re-measured "
        f"rather than nudged. Try each level and find the one where these two "
        f"lines still come apart. Issue #806.")

    assert won["won"] is True, (
        f"the {starting!r} starting class now LOSES the pack fight at level "
        f"{CONTROL_LEVEL}, where it used to win. Either a class stat was "
        f"re-tuned or the fight got harder; this control needs both halves to "
        f"hold to mean anything.")


def test_no_class_survives_that_fight_at_level_one(
        constants, class_lines, slots, weapon) -> None:
    """No class survives the SANDBOX's fixed pack at level 1, and that is recorded rather than fixed.

    The sandbox places ten Imps of 87 health hitting for 9 (`CataclysmGameMode.h`), a pack no dungeon floor builds:
    a tier 1 floor builds its creatures from the enemy score, with damage scaled by the tier, and the guard at the
    bottom of this file walks a level 1 character through those. This said "Levelling does not exist" until issue
    #2749; a character starts at level 1 and levels as it kills since issue #2744. If a class ever survives the
    sandbox pack at level 1, this fails and says so.
    """
    level_one_losers = [
        name for name in sorted(class_lines)
        if fight(name, level=1, lines=class_lines, constants=constants,
                 slots=slots, weapon=weapon)["won"] is not True
    ]
    assert level_one_losers == sorted(class_lines), (
        f"these classes now survive the sandbox pack at level 1: "
        f"{sorted(set(class_lines) - set(level_one_losers))}. On 2026-08-24 "
        f"none of them did. Issue #806 records that, so if it changed, update "
        f"the issue and this test.")


# ---------------------------------------------------------------------------
# THE CORRECTED FIGHT, since 2026-12-16 (`CORRECTIONS`). The guards below still fight the parallel one; these hold that
# each correction does what it says, so the measurement made with it can be trusted.

def a_long_fight(constants, *, imp_count: int = 1, imp_health: float = 1.0e9, imp_damage: float = 0.0) -> dict:
    """The sandbox's constants with a pack that cannot be killed and does not hit, so a fight runs its whole length."""
    return dict(constants, imp_count=str(imp_count), imp_health=str(imp_health), imp_damage=str(imp_damage))


def test_the_imps_stand_in_the_ranks_the_imp_class_states(constants) -> None:
    """`ACataclysmImpCharacter::DesignedMeleeReachCm` states 7 in the first rank at 0.72 m and 13 at 1.32 m."""
    ranks = imp_ranks(constants, 20)
    assert [(round(distance, 2), fit) for distance, fit in ranks] == [(0.72, 7), (1.32, 13)]


def test_a_blow_reaches_the_imps_its_shape_covers(constants, weapon) -> None:
    """The area rule on the starting character's shapes, a full pack of ten: the basic attack's MaxTargets=1 holds it
    to one, Molten Cleave's 4 m, 120 degree cone reaches 3 of the first rank and 1 of the second, and a 3.5 m circle,
    Emberhurl's 1.5 m axe thrown from the character's centre and a 5 m leap reach all ten."""
    ranks, body = imp_ranks(constants, 10), float(constants["imp_body_radius_cm"]) / 100.0
    skills = read_starting_skills(constants)
    reached = {slot: imps_reached(10, skills[slot]["params"], ranks, body) for slot in ROTATION}
    assert imps_reached(10, weapon["basic_shape"], ranks, body) == 1
    assert reached == {"Heavy": 4, "Special": 10, "Ultimate": 10, "Movement": 10}
    assert imps_reached(10, {}, ranks, body) == 1, "a shape with no radius strikes one"
    assert imps_reached(10, {"Radius": 3.5, "MaxTargets": 2.0}, ranks, body) == 2
    assert imps_reached(2, skills["Ultimate"]["params"], ranks, body) == 2, "never more than are alive"


def test_the_starting_skills_are_the_default_pairs_own_rows(constants) -> None:
    """The corrected fight reads Greataxe and Demonic's rows: Molten Cleave states 209% at 1.8 swings, its hits are
    area damage and Emberhurl's, a projectile's, are not. 209 SINCE 2026-12-18, when its slag became a line across its
    arc (`apply_molten_cleave_line_across_arc_2026_12_18`); it was 186."""
    skills = read_starting_skills(constants)
    assert skills["Heavy"]["skill"] == "Molten Cleave"
    assert skills["Heavy"]["damage"] == pytest.approx(2.09) and skills["Heavy"]["use_time"] == pytest.approx(1.8)
    assert skills["Heavy"]["area_damage"] is True and skills["Special"]["area_damage"] is False
    assert skills["Aura"]["skill"] == "Conflagration"


def test_under_the_hold_the_character_takes_one_action_at_a_time(constants, class_lines, slots, weapon) -> None:
    """In a 180 s fight against one Imp that cannot die, the parallel fight lands more blows than the swings that fit
    in it, because its skills come on top of the basic swings; with "hold" every blow is the basic swing or a skill's,
    one at a time, so no more land than fit (a movement skill takes no time, so it may add one blow at each use)."""
    def blows(rules) -> dict:
        counted: dict = {}
        fight(constants["starting_class"], level=10, lines=class_lines, slots=slots, weapon=weapon,
              constants=a_long_fight(constants), fight_model=rules, counted=counted)
        return counted

    fit = int(FIGHT_LIMIT_SECONDS * weapon["speed"]) + 1
    parallel, held = blows(PARALLEL_MODEL), blows({"hold"})
    assert sum(parallel.values()) > fit, parallel
    assert sum(held.values()) - held.get("Movement", 0) <= fit, held


def test_a_spin_strikes_seven_times_and_then_its_final_hit(constants, class_lines, slots, weapon) -> None:
    """Pyroclasm, 3 s at 0.5 s and a final hit, under "rows": every use is eight blows (`UCataclysmStrikeSkill::Finish`,
    issue #3019)."""
    counted: dict = {}
    fight(constants["starting_class"], level=10, lines=class_lines, slots=slots, weapon=weapon,
          constants=a_long_fight(constants), fight_model={"hold", "rows"}, counted=counted)
    assert counted.get("Ultimate", 0) > 0 and counted["Ultimate"] % 8 == 0, counted


def test_evasion_takes_a_share_of_the_blows_an_imp_may_evade_and_none_of_the_area_ones(
        constants, class_lines, slots, weapon) -> None:
    """With "evasion" the basic swing, which an Imp may evade, deals 75% of what it dealt; Molten Cleave's area damage,
    which it may not (`FCataclysmHitDelivery::bIsArea`), deals the same."""
    def dealt(rules) -> dict:
        out: dict = {}
        fight(constants["starting_class"], level=10, lines=class_lines, slots=slots, weapon=weapon,
              constants=a_long_fight(constants), fight_model=rules, dealt=out)
        return out

    without, with_it = dealt({"hold", "rows"}), dealt({"hold", "rows", "evasion"})
    assert with_it["Basic"] == pytest.approx(without["Basic"] * (1.0 - read_imp_evasion() / 100.0))
    assert with_it["Heavy"] == pytest.approx(without["Heavy"])


def test_a_potion_is_drunk_once_below_half_health_and_heals(constants, class_lines, slots, weapon) -> None:
    """A pack that wears the character down without killing it quickly: with "potion" the character ends with more
    health than without, by no more than one drink's share of its maximum."""
    pack = a_long_fight(constants, imp_count=10, imp_health=float(constants["imp_health"]) * 9.0,
                        imp_damage=float(constants["imp_damage"]))

    def health_left(rules) -> float:
        result = fight(constants["starting_class"], level=10, lines=class_lines, slots=slots, weapon=weapon,
                       constants=pack, fight_model=rules)
        assert result["won"] is True, result
        return result["health_left"] / result["max_health"]

    without, with_it = health_left({"hold", "area", "rows"}), health_left({"hold", "area", "rows", "potion"})
    assert without < POTION_BELOW_SHARE, "the pack must take the character below half for a potion to be drunk"
    assert without < with_it <= without + float(constants["potion_heal_share"]) + 1e-9


def test_the_guards_still_fight_the_parallel_fight() -> None:
    """THE GAME'S TIER 1 FIGURES WERE SET UNDER THE PARALLEL FIGHT, so the guards keep it until a pull request of its
    own re-sets them against the corrected one (the coordinating session, 2026-12-16)."""
    assert FIGHT_MODEL == PARALLEL_MODEL
    assert CORRECTED_MODEL == frozenset(CORRECTIONS) and "potion" not in CORRECTED_WITHOUT_POTION


def one_creature(**figures) -> dict:
    """A creature for a hand-built pack: a Common one with no defences, striking for nothing, unless told otherwise."""
    creature = {"kind": "Test", "rarity": "Common", "health": 1.0e9, "shield": 0.0, "damage": 0.0, "interval": 1.0,
                "crit": 1.0, "evasion": 0.0, "mitigation": 1.0, "body": 0.48}
    creature.update(figures)
    return creature


def test_a_floor_draws_the_groups_the_game_places(constants) -> None:
    """`FCataclysmFloorPopulator::PackKinds` read: one group a kind, every kind a creature the simulation knows, the
    Imps ten as the design's pack is, Death's groups the same but for the Wraith where the others have the Hellhound,
    the Void's but for the Rift Duelist there and three Voidlings more, as often as any other kind, and War's the
    stand-in, which a War floor fights without "squads"."""
    from cataclysm_sim import enemy_stats as es

    groups = read_pack_kinds()
    demonic = {name: count for name, count, _ in groups["Demonic"]}
    assert demonic["Imp"] == int(constants["imp_count"]) and len(demonic) == len(groups["Demonic"]) >= 5
    assert all(weight > 0.0 for _, _, weight in groups["Demonic"])
    for name in demonic:
        es.archetype(name)
    for cataclysm, own, more in (("Death", "Wraith", []), ("Void", "Rift Duelist", [("Voidling", 3, 1.0)])):
        theirs = {name: count for name, count, _ in groups[cataclysm]}
        for name in (own, *(name for name, _, _ in more)):
            es.archetype(name)
        assert set(theirs) - set(demonic) == {own, *(name for name, _, _ in more)}
        assert set(demonic) - set(theirs) == {"Hellhound"} and theirs[own] == demonic["Hellhound"]
        assert groups[cataclysm][len(demonic):] == more
    assert {weight for _, _, weight in groups["Void"]} == {1.0}, "the Void's sixth kind is not as likely as the others"
    assert groups["War"] == groups[WAR_STAND_IN]


def test_a_drawn_pack_is_one_kind_and_each_creature_draws_its_own_rarity() -> None:
    """`draw_pack`: one kind at its group's count, the kinds at their weights, each creature's rarity at the spawn
    weights on its own, and the same key drawing the same pack."""
    groups = {name: count for name, count, _ in read_pack_kinds()["Demonic"]}
    weights = dict(rarity_draw())
    kinds, rarities, creatures = {}, {}, 0
    draws = 2000
    for n in range(draws):
        pack = draw_pack(f"test/{n}", "Demonic", floors=8, floor=4)
        assert len({creature["kind"] for creature in pack}) == 1
        kind = pack[0]["kind"]
        assert len(pack) == groups[kind]
        kinds[kind] = kinds.get(kind, 0) + 1
        for creature in pack:
            rarities[creature["rarity"]] = rarities.get(creature["rarity"], 0) + 1
            creatures += 1
    for kind in groups:
        assert abs(kinds[kind] / draws - 1.0 / len(groups)) < 0.03, (kind, kinds[kind] / draws)
    total = sum(weights.values())
    for rarity, weight in weights.items():
        assert abs(rarities[rarity] / creatures - weight / total) < 0.02, (rarity, rarities[rarity] / creatures)
    assert draw_pack("same", "Death", floors=8, floor=4) == draw_pack("same", "Death", floors=8, floor=4)


def test_a_creatures_armour_and_resistance_cut_the_characters_blows(constants, class_lines, slots, weapon) -> None:
    """A creature whose defences let half of a blow through takes about twice as long to kill by basic swings; and a
    Brute's armour lets less through than an Imp's none."""
    def seconds(mitigation: float) -> float:
        pack = [one_creature(health=3000.0, mitigation=mitigation)]
        return fight(constants["starting_class"], 5, lines=class_lines, constants=constants, slots=slots,
                     weapon=weapon, fight_model=CORRECTED_MODEL, pack=pack, use_skills=False)["seconds"]

    assert 1.9 * seconds(1.0) < seconds(0.5) < 2.1 * seconds(1.0)
    brute = [c for n in range(200) for c in draw_pack(f"brute/{n}", "Demonic", floors=8, floor=4)
             if c["kind"] == "Brute"]
    imps = [c for n in range(200) for c in draw_pack(f"imp/{n}", "Demonic", floors=8, floor=4) if c["kind"] == "Imp"]
    assert brute and imps
    assert max(c["mitigation"] for c in brute) < 1.0 == min(c["mitigation"] for c in imps)


def test_each_creature_swings_on_its_own_clock(constants, class_lines, slots, weapon) -> None:
    """Two creatures striking every second kill the character sooner than one striking every second and one every
    two, and two every two seconds later still."""
    def seconds(first_interval: float, second_interval: float) -> float:
        pack = [one_creature(damage=20.0, interval=first_interval), one_creature(damage=20.0, interval=second_interval)]
        result = fight(constants["starting_class"], 5, lines=class_lines, constants=constants, slots=slots,
                       weapon=weapon, fight_model=CORRECTED_MODEL, pack=pack, use_skills=False)
        assert result["won"] is False and result["lowest"] == 0.0
        return result["seconds"]

    assert seconds(1.0, 1.0) < seconds(1.0, 2.0) < seconds(2.0, 2.0)


def test_an_energy_shield_takes_the_blow_before_the_sub_type_bonus(constants, class_lines, slots, weapon) -> None:
    """A creature's energy shield absorbs a Slashing blow before the bonus against health (`damage.resolve`): a shield
    of S in front of health H dies exactly when health of H + S x the bonus would."""
    bonus = 1.0 + float(constants["subtype_bonus"]) / 100.0
    assert weapon.get("subtype") == HEALTH_SUBTYPE and bonus > 1.0

    def seconds(health: float, shield: float) -> float:
        return fight(constants["starting_class"], 5, lines=class_lines, constants=constants, slots=slots,
                     weapon=weapon, fight_model=CORRECTED_MODEL, pack=[one_creature(health=health, shield=shield)],
                     use_skills=False)["seconds"]

    assert seconds(300.0, 3000.0) == seconds(300.0 + 3000.0 * bonus, 0.0)
    assert seconds(300.0, 3000.0) > seconds(3300.0, 0.0)


def test_with_no_pack_given_a_fight_is_against_the_imps_it_always_was(constants, class_lines, slots,
                                                                         weapon) -> None:
    """The ten Imps `imp_pack` builds are the fight every caller had before "kinds"."""
    for rules in (PARALLEL_MODEL, CORRECTED_AGAINST_IMPS):
        for level in (1, 6):
            given = fight(constants["starting_class"], level, lines=class_lines, constants=constants, slots=slots,
                          weapon=weapon, fight_model=rules, pack=imp_pack(constants, rules))
            assert given == fight(constants["starting_class"], level, lines=class_lines, constants=constants,
                                  slots=slots, weapon=weapon, fight_model=rules)


# ---------------------------------------------------------------------------
# STEP A2: A CREATURE'S MODIFIERS (the coordinating session's ruling of 2026-12-16). Each test hands the fight a
# creature carrying one modifier and asks what the game's code says it does.

#: A creature that never swings, for a test where only its modifier may hurt the character.
NEVER = 1.0e9
#: A Death dungeon's floor, for a creature a test builds with `make_creature`.
TEST_CONTEXT = (1, "Basic", "None", 8, 3, 0.0, "Outpost", None, "Death")


def against(pack, constants, class_lines, slots, weapon, *, rules=CORRECTED_WITHOUT_POTION, level=5,
            use_skills=False, gear=None) -> tuple[dict, list]:
    """One fight of the starting character against `pack`, and the creatures as it left them. No potion unless the
    rules say, so a test reads one modifier's arithmetic."""
    watch: list = []
    result = fight(constants["starting_class"], level, lines=class_lines, constants=constants, slots=slots,
                   weapon=weapon, fight_model=rules, pack=pack, use_skills=use_skills, gear=gear, watch=watch)
    return result, watch


def hit_taken(constants, class_lines) -> float:
    """What of a creature's hit the level 5 starting character takes."""
    return share_of_a_hit_taken(class_lines, constants, constants["starting_class"], 5, 1)


def most_health(constants, class_lines) -> float:
    return stat(class_lines, constants, constants["starting_class"], "max_health", 5)


def test_a_creature_draws_its_rarity_steps_count_of_modifiers_from_its_cataclysm_and_the_generic_rows() -> None:
    """`modifier_pool` and `draw_modifiers`: a Death creature draws from the Death and Generic rows, a War one from the
    War and Generic rows; a rarity draws its step's count, never one twice, each row about as often; and drawing them leaves
    a floor's kinds and rarities as they were."""
    from cataclysm_sim import enemy_stats as es

    with ENEMY_MODIFIERS.open(encoding="utf-8-sig", newline="") as handle:
        rows = {row["Name"]: row["CataclysmType"] for row in csv.DictReader(handle)}
    for cataclysm in ("Death", "Demonic", "War"):
        assert set(modifier_pool(cataclysm)) == {name for name, of in rows.items() if of in (cataclysm, "Generic")}
    assert MODELLED_MODIFIERS <= set(modifier_pool("Death")) | set(modifier_pool("Demonic")) | set(modifier_pool("War"))
    rng = random.Random("draws")
    for rarity, count in (("Common", 0), ("Elite", 1), ("Legendary", 2), ("Herald", 3)):
        for _ in range(50):
            drawn = draw_modifiers(rng, "Death", rarity)
            assert len(drawn) == len(set(drawn)) == count
    tally: dict[str, int] = {}
    for _ in range(4000):
        for row in draw_modifiers(rng, "Death", "Herald"):
            tally[row] = tally.get(row, 0) + 1
    pool = modifier_pool("Death")
    assert set(tally) == set(pool)
    assert all(abs(times / (4000 * 3 / len(pool)) - 1.0) < 0.15 for times in tally.values()), tally
    for n in range(100):
        plain = draw_pack(f"same/{n}", "Death", floors=8, floor=4)
        drawn = draw_pack(f"same/{n}", "Death", floors=8, floor=4, modifiers=True)
        assert [(c["kind"], c["rarity"]) for c in plain] == [(c["kind"], c["rarity"]) for c in drawn]
        assert all(len(c["mods"]) == es.rarity_step(c["rarity"]) for c in drawn)
        assert not any(c["mods"] for c in plain)


def test_titanic_resolve_shielder_and_overpowered_are_built_at_spawn() -> None:
    """Titanic Resolve: half again of maximum health, the kind's shield share kept. Shielder: half of maximum health
    more energy shield. Overpowered: every hit critical, at the kind's own multiplier."""
    from cataclysm_sim import enemy_stats as es

    figures = modifier_figures()
    plain = make_creature("Corrupted Sentinel", "Elite", TEST_CONTEXT, [])
    assert plain["shield"] > 0.0
    titanic = make_creature("Corrupted Sentinel", "Elite", TEST_CONTEXT, ["Generic_Titanic_Resolve"])
    assert figures["TitanicResolveHealthMultiplier"] == 1.5
    assert titanic["health"] == pytest.approx(1.5 * plain["health"])
    assert titanic["shield"] == pytest.approx(1.5 * plain["shield"])
    shielder = make_creature("Corrupted Sentinel", "Elite", TEST_CONTEXT, ["Generic_Shielder"])
    assert shielder["shield"] == pytest.approx(plain["shield"] + 0.5 * plain["health"])
    over = make_creature("Corrupted Sentinel", "Elite", TEST_CONTEXT, ["Generic_Overpowered"])
    stats = es.strength_on_floor("Elite", 1, "Basic", "None", 8, 3, 0.0, kind="Corrupted Sentinel", ring="Outpost")
    assert plain["crit"] < over["crit"] == pytest.approx(stats.crit_multiplier / 100.0)


def test_a_creatures_energy_shield_refills_once_three_seconds_pass_without_damage(
        constants, class_lines, slots, weapon) -> None:
    """Unstruck, an empty shield refills to full; without "refill" it stays empty; and struck every swing, it never
    starts refilling."""
    empty = [one_creature(shield=0.0, max_shield=1000.0, interval=NEVER)]
    _, left = against(empty, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[0]["shield"] == pytest.approx(1000.0)
    _, left = against(empty, constants, class_lines, slots, weapon, gear=(1.0, 0.0),
                      rules=CORRECTED_WITHOUT_POTION - {"refill"})
    assert left[0]["shield"] == 0.0
    _, left = against([one_creature(shield=500.0, max_shield=1000.0, interval=NEVER)], constants, class_lines, slots,
                      weapon)
    assert left[0]["shield"] == 0.0


def test_relentless_heals_half_a_percent_of_maximum_health_a_second(constants, class_lines, slots, weapon) -> None:
    """The project owner's 0.5% a second, never paused by damage."""
    pack = [one_creature(health=1.0e4, max=1.0e6, interval=NEVER, mods=("Generic_Relentless",))]
    _, left = against(pack, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[0]["health"] - 1.0e4 == pytest.approx(0.005 * 1.0e6 * FIGHT_LIMIT_SECONDS, rel=0.01)
    _, left = against([dict(pack[0], mods=())], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[0]["health"] == 1.0e4


def test_the_melee_creatures_stand_in_the_ranks_their_reach_reaches() -> None:
    """`melee_front`: 7 Imps at 0.72 m and 13 at 1.32 m strike, which is the Imp class's own count; 5 creatures of
    0.48 m, whose reach of 0.9 m or 1.2 m stops short of a second rank at 1.86 m; every creature with no melee reach;
    and the one behind steps in when one in front dies."""
    reach = melee_reach()
    assert reach["Imp"] == 1.32 and reach["Brute"] == 0.9 and reach["Legionary"] == 1.2
    assert not {"Corrupted Sentinel", "Succubus", "Lich", "Archer", "Gunner"} & set(reach), "those strike from range"
    imps = [one_creature(body=0.30, reach=1.32) for _ in range(30)]
    brutes = [one_creature(reach=0.9) for _ in range(10)]
    legionaries = [one_creature(reach=1.2) for _ in range(10)]
    archers = [one_creature(reach=None) for _ in range(10)]
    assert len(melee_front(imps, 0.42)) == 20
    assert len(melee_front(brutes, 0.42)) == 5 and len(melee_front(legionaries, 0.42)) == 5
    assert len(melee_front(archers, 0.42)) == 10
    assert len(melee_front(brutes[:6] + archers[:3], 0.42)) == 8
    front = [id(foe) for foe in melee_front(brutes[1:], 0.42)]
    assert id(brutes[5]) in front and id(brutes[6]) not in front, "the sixth steps in when the first dies"


def test_only_the_creatures_in_front_strike_under_ranks(constants, class_lines, slots, weapon) -> None:
    """Ten melee creatures of 0.48 m strike as five do, since five fit round the character; ten that strike from range
    strike as ten. The character deals nothing, so no creature dies."""
    damage = most_health(constants, class_lines) / (6.0 * hit_taken(constants, class_lines))
    ranked = CORRECTED_WITHOUT_POTION
    assert "ranks" in ranked

    def time_to_fall(count: int, reach, rules) -> float:
        pack = [one_creature(damage=damage, interval=1.8, reach=reach) for _ in range(count)]
        result, _ = against(pack, constants, class_lines, slots, weapon, rules=rules, gear=(1.0, 0.0))
        assert result["won"] is False
        return result["seconds"]

    five = time_to_fall(5, 0.9, ranked - {"ranks"})
    assert time_to_fall(10, 0.9, ranked) == five
    assert time_to_fall(10, 0.9, ranked - {"ranks"}) < 0.6 * five
    assert time_to_fall(10, None, ranked) == time_to_fall(10, None, ranked - {"ranks"})


def test_one_group_in_four_is_escorted_by_its_cataclysms_escort() -> None:
    """`draw_pack` with `escorts`: about a quarter of 800 Demonic groups end with a Succubus and a quarter of Death's
    with a Lich, each at a rarity of its own; a War floor's squad never; and the group is the same with or without."""
    floor = {"floors": 8, "floor": 3, "modifiers": True}
    for cataclysm, escort in (("Demonic", "Succubus"), ("Death", "Lich")):
        escorted = 0
        rarities = set()
        for index in range(800):
            plain = draw_pack(f"e/{index}", cataclysm, **floor)
            joined = draw_pack(f"e/{index}", cataclysm, escorts=True, **floor)
            assert [(c["kind"], c["rarity"], c["mods"]) for c in joined[:len(plain)]] == \
                [(c["kind"], c["rarity"], c["mods"]) for c in plain]
            if len(joined) > len(plain):
                assert len(joined) == len(plain) + 1 and joined[-1]["kind"] == escort
                escorted += 1
                rarities.add(joined[-1]["rarity"])
        assert 0.20 < escorted / 800 < 0.30, (cataclysm, escorted)
        assert len(rarities) > 1
    for index in range(100):
        squad = draw_pack(f"e/{index}", "War", squads=True, escorts=True, **floor)
        assert not any(c["kind"] in ("Succubus", "Lich") for c in squad)


def test_a_succubus_dominion_hastens_the_others_as_commander_does(constants, class_lines, slots, weapon) -> None:
    """An ally that hits every 1.8 seconds kills the character in about 1/1.2 of the time beside a Succubus, as under
    Commander; a Succubus that hits is not hastened by its own Dominion."""
    damage = most_health(constants, class_lines) / (6.0 * hit_taken(constants, class_lines))

    def time_to_fall(pack) -> float:
        result, _ = against(pack, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
        assert result["won"] is False
        return result["seconds"]

    plain = time_to_fall([one_creature(interval=NEVER), one_creature(damage=damage, interval=1.8)])
    beside = time_to_fall([one_creature(interval=NEVER, dominion=True), one_creature(damage=damage, interval=1.8)])
    assert 0.80 < beside / plain < 0.87
    assert time_to_fall([one_creature(damage=damage, interval=1.8, dominion=True)]) == plain


def rested(health: float, *, charges=(0.0, 0.0, 0.0, 0.0), rest: float = 0.0, potion_left: float = 0.0,
           ready: dict | None = None) -> dict:
    """What an earlier fight of the sequence left the character, for `fight`'s `carry`."""
    return {"health": health, "shield": 0.0, "mana": 1.0, "ready": dict(ready or {}), "charges": list(charges),
            "potion_left": potion_left, "rest": rest}


def test_the_sequence_drinks_from_the_potion_slots_and_kills_fill_them(constants, class_lines, slots, weapon) -> None:
    """Under "sequence" the character drinks whenever a slot holds a drink's charges and no heal runs, so each drink
    held lasts it longer, and a slot short of a drink gives none; a kill adds its rung's charges to every slot
    (`ChargesForKillOf`: 1 for a Common, 11 for a Herald), up to the most a slot holds."""
    assert potion_charges_by_rung()[:4] == (1.0, 3.5, 6.0, 11.0)
    damage = most_health(constants, class_lines) / (10.0 * hit_taken(constants, class_lines))
    rules = CORRECTED_MODEL - {"area", "aura"}

    def time_to_fall(charges) -> float:
        result = fight(constants["starting_class"], 5, lines=class_lines, constants=constants, slots=slots,
                       weapon=weapon, fight_model=rules, pack=[one_creature(damage=damage, interval=1.0)],
                       use_skills=False, gear=(1.0, 0.0), carry=rested(1.0, charges=charges))
        assert result["won"] is False
        return result["seconds"]

    none = time_to_fall((0.0, 0.0, 0.0, 0.0))
    assert time_to_fall((9.9, 9.9, 9.9, 9.9)) == none
    one = time_to_fall((10.0, 0.0, 0.0, 0.0))
    two = time_to_fall((10.0, 10.0, 0.0, 0.0))
    assert none < one < two
    assert two - one > 0.8 * (one - none), "a second drink waits for the first heal to finish, so it is not wasted"

    def charges_after(pack) -> list:
        result = fight(constants["starting_class"], 5, lines=class_lines, constants=constants, slots=slots,
                       weapon=weapon, fight_model=rules, pack=pack, use_skills=False, carry=rested(1.0))
        assert result["won"] is True
        return result["carry"]["charges"]

    assert charges_after([one_creature(health=1.0), one_creature(health=1.0, rarity="Herald")]) == [12.0] * 4
    assert charges_after([one_creature(health=1.0) for _ in range(40)]) == [30.0] * 4


def test_a_fight_of_the_sequence_starts_from_what_the_last_left_after_its_rest(constants, class_lines, slots,
                                                                              weapon) -> None:
    """`carry`: half health, ten seconds of rest at the class line's regeneration, a potion's heal still paying out,
    and an Ultimate's cooldown ten seconds further run."""
    level = 5
    most = stat(class_lines, constants, constants["starting_class"], "max_health", level)
    regen = stat(class_lines, constants, constants["starting_class"], "health_regen", level)
    rules = CORRECTED_MODEL - {"area", "aura"}

    def after(carry) -> dict:
        result = fight(constants["starting_class"], level, lines=class_lines, constants=constants, slots=slots,
                       weapon=weapon, fight_model=rules, pack=[one_creature(health=1.0)], use_skills=False,
                       carry=carry)
        assert result["won"] is True
        return result

    # THE SAME FIGHT WITH NO REST IS THE MEASURE, since the fight's own regeneration and leech add the same to both.
    unrested = after(rested(0.3))["carry"]["health"] * most
    result = after(rested(0.3, rest=10.0, ready={"Ultimate": 30.0}))
    assert result["carry"]["health"] * most - unrested == pytest.approx(regen * 10.0, rel=1e-6)
    assert result["carry"]["ready"]["Ultimate"] == pytest.approx(20.0 - result["seconds"])
    healed = after(rested(0.3, rest=10.0, potion_left=0.2))
    assert healed["carry"]["health"] * most - unrested == pytest.approx(regen * 10.0 + 0.2 * most, rel=1e-6)
    assert healed["carry"]["potion_left"] == 0.0


def test_a_floor_of_the_sequence_fights_groups_until_its_kill_share_is_killed(model, constants, class_lines, slots,
                                                                              weapon, monkeypatch) -> None:
    """`walk` under "sequence": each floor fights groups until the character has killed `KILL_SHARE` of the floor's
    population, the first being the group the floor drew before "sequence"; the first fight of the dungeon starts
    full, a later one of the floor after `STRETCH_GAP_SECONDS` and the first of the next floor after
    `FLOOR_GAP_SECONDS`. With `logged_stretches` each fight holds the logs' count for the character's level."""
    import sys
    import types

    real_fight = fight
    dungeon = types.SimpleNamespace(did=0, floors=2, subtype="None", modifier_score=0.0, source="Demonic",
                                    pack_key="sequence-test")
    assert band_figure(LOGGED_STRETCH_CREATURES, 1) == 15 and band_figure(LOGGED_STRETCH_CREATURES, 6) == 35
    assert band_figure(LOGGED_STRETCH_CREATURES, 40) == 35
    for logged in (False, True):
        fights: list[tuple[int, list, dict | None]] = []
        floor_of = {"floor": 0}

        def spy(*args, fights=fights, **kwargs):
            fights.append((kwargs["level"], kwargs["pack"], kwargs["carry"]))
            return real_fight(*args, **kwargs)

        monkeypatch.setattr(sys.modules[__name__], "fight", spy)
        result = walk(dungeon, model=model, lines=class_lines, constants=constants, slots=slots, weapon=weapon,
                      fight_model=CORRECTED_MODEL, gear=(1000.0, 1000.0), logged_stretches=logged)
        monkeypatch.undo()
        assert result["won"] is True and len(result["lows"]) == 2
        target = KILL_SHARE * model["POPULATION"]
        floors: dict[int, list] = {1: [], 2: []}
        for _, pack, carry in fights:
            if carry is not None and carry["rest"] != STRETCH_GAP_SECONDS:
                floor_of["floor"] += 1
                assert carry["rest"] == band_figure(FLOOR_GAP_SECONDS, fights[-1][0])
            floors[floor_of["floor"] + 1].append(len(pack))
        assert fights[0][2] is None
        for floor, sizes in floors.items():
            assert sum(sizes) >= target > sum(sizes[:-1])
            if not logged:
                first = draw_pack(f"sequence-test/{floor}", "Demonic", floors=2, floor=floor, modifiers=True,
                                  escorts=True)
                assert sizes[0] == len(first)
            else:
                assert all(size >= band_figure(LOGGED_STRETCH_CREATURES, fights[0][0]) for size in sizes)


def test_the_rules_as_played_leave_out_the_tier_one_herald_and_legendary_cut() -> None:
    """Under "played", a Herald or Legendary has the health, energy shield and damage it had before #3388, the tier 2
    curve of 2026-12-19 and the tiers scaled from tier 2 on 2026-12-21 halved them, at tiers 1, 2 and 3 alike, since
    the owner's logs were written before all three; every other rarity is the same under both."""
    from cataclysm_sim import enemy_stats as es

    for tier in (1, 2, 3):
        context = (tier,) + TEST_CONTEXT[1:]
        for rarity in es.HERALD_AND_LEGENDARY_CUT_RARITIES:
            cut = es.herald_and_legendary_cut(rarity, tier)
            assert cut == 0.5
            now = make_creature("Corrupted Sentinel", rarity, context, [])
            then = make_creature("Corrupted Sentinel", rarity, context, [], played=True)
            for key in ("health", "shield", "damage"):
                assert now[key] == pytest.approx(then[key] * cut), (tier, rarity, key)
            assert then["health"] > now["health"]
    tier_three = (3,) + TEST_CONTEXT[1:]
    for kind, rarity, context in (("Corrupted Sentinel", "Elite", tier_three), ("Corrupted Sentinel", "Elite", TEST_CONTEXT)):
        assert make_creature(kind, rarity, context, []) == make_creature(kind, rarity, context, [], played=True)
    key = next(f"played/{n}" for n in range(500)
               if any(c["rarity"] in ("Herald", "Legendary") for c in draw_pack(f"played/{n}", "Demonic", floors=8, floor=4)))
    now = draw_pack(key, "Demonic", floors=8, floor=4)
    then = draw_pack(key, "Demonic", floors=8, floor=4, played=True)
    assert [c["health"] for c in then] == pytest.approx([c["health"] / es.herald_and_legendary_cut(c["rarity"], 1)
                                                         for c in now])


def test_the_rules_as_the_logs_were_played(constants, class_lines, slots, weapon) -> None:
    """Under "played" only: Thorns of Glass answers the aura's blows, Relentless heals 2% of maximum health a second,
    and Molten Cleave has its old figures and cooldown."""
    played = CORRECTED_WITHOUT_POTION | {"played"}
    thorns = one_creature(damage=20.0, interval=NEVER, evasion=100.0, mods=("Generic_Thorns_of_Glass",))
    assert against([thorns], constants, class_lines, slots, weapon)[0]["lowest"] == 1.0
    assert against([thorns], constants, class_lines, slots, weapon, rules=played)[0]["lowest"] < 1.0
    killer = one_creature(damage=10.0 * most_health(constants, class_lines) / hit_taken(constants, class_lines),
                          interval=10.0)
    relentless = one_creature(health=1.0e4, max=1.0e6, interval=NEVER, mods=("Generic_Relentless",))
    for rules, share in ((CORRECTED_WITHOUT_POTION, 0.005), (played, 0.02)):
        result, left = against([relentless, killer], constants, class_lines, slots, weapon, rules=rules,
                               gear=(1.0, 0.0))
        assert result["won"] is False
        assert left[0]["health"] - 1.0e4 == pytest.approx(share * 1.0e6 * result["seconds"], rel=0.05), rules
    assert modifier_figures()["RelentlessHealthPerSecondShare"] == 0.005
    now = skills_for_the_fight(slots, constants, weapon, CORRECTED_MODEL)["Heavy"]
    then = skills_for_the_fight(slots, constants, weapon, CORRECTED_MODEL | {"played"})["Heavy"]
    # 2.09 SINCE MOLTEN CLEAVE'S LINE ACROSS ITS ARC (2026-12-18), the row's figure; it was 1.86. "played" is not.
    assert now["cooldown"] == 0.0 and now["damage"] == pytest.approx(2.09)
    assert {key: then[key] for key in PLAYED_HEAVY} == PLAYED_HEAVY
    assert seconds_until_ready(then, 1.0) == 1.8


def test_bloodthirsty_heals_a_tenth_of_what_it_dealt(constants, class_lines, slots, weapon) -> None:
    """Healed and still owed together come to a tenth of the hits the character took, after its defences: one hit a
    second, the first at the end of the first second, until the character fell."""
    pack = [one_creature(health=1.0e5, max=1.0e6, damage=10.0, mods=("Generic_Bloodthirsty",))]
    result, left = against(pack, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert result["won"] is False
    owed = left[0]["health"] - 1.0e5 + sum(owing for owing, _ in left[0]["leech"])
    swings = int(result["seconds"] - (1.0 - STEP_SECONDS) + 1e-6) + 1
    assert owed == pytest.approx(0.1 * 10.0 * hit_taken(constants, class_lines) * swings), (owed, swings)
    _, left = against([dict(pack[0], mods=())], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[0]["health"] == 1.0e5


def test_horde_leaders_death_hastens_the_others_for_five_seconds(constants, class_lines, slots, weapon) -> None:
    """The rage from the leader's death, and a fifth off the others' seconds between attacks while it lasts."""
    leader = one_creature(health=1.0e-9, interval=NEVER, mods=("Generic_Horde_Leader",))
    other = one_creature(interval=NEVER)
    _, left = against([leader, other], constants, class_lines, slots, weapon)
    assert 5.0 <= left[1]["fast_until"] <= 6.0
    _, left = against([dict(leader, mods=()), other], constants, class_lines, slots, weapon)
    assert left[1]["fast_until"] < 0.0
    assert modifier_figures()["CommanderIncreasePercent"] == 20.0


def test_thorns_of_glass_answers_hits_and_not_the_aura(constants, class_lines, slots, weapon) -> None:
    """Once per its attack interval for a fifth of its attack damage: a creature that never swings answers once. A creature
    that evades every blow but the aura's answers nothing, under the owner's ruling that auras do not set it off."""
    thorns = one_creature(damage=100.0, interval=NEVER, mods=("Generic_Thorns_of_Glass",))
    result, _ = against([thorns], constants, class_lines, slots, weapon)
    assert result["lowest"] == pytest.approx(1.0 - 0.2 * 100.0 * hit_taken(constants, class_lines)
                                             / most_health(constants, class_lines), abs=0.01)
    assert result["lowest"] < 1.0
    result, left = against([dict(thorns, evasion=100.0)], constants, class_lines, slots, weapon)
    assert left[0]["health"] < 1.0e9 and result["lowest"] == 1.0
    result, _ = against([dict(thorns, mods=())], constants, class_lines, slots, weapon)
    assert result["lowest"] == 1.0


def test_hellfire_aura_burns_the_character_a_tick_a_second(constants, class_lines, slots, weapon) -> None:
    """Nine percent of the carrier's attack damage a tick: a carrier hitting for ten times the character's health
    loses 90% of its health a tick, before its flat reduction, so it falls on the second tick, at about two seconds
    and not one; with no aura it never hurts the character."""
    carrier = one_creature(damage=10.0 * most_health(constants, class_lines), interval=NEVER,
                           mods=("Demonic_Hellfire_Aura",))
    assert modifier_figures()["HellfireAuraBurnShareOfWeaponDamage"] == 0.09
    result, _ = against([carrier], constants, class_lines, slots, weapon)
    assert result["won"] is False and 1.5 < result["seconds"] < 2.5
    result, _ = against([dict(carrier, mods=())], constants, class_lines, slots, weapon)
    assert result["lowest"] == 1.0


def test_infernal_brand_explodes_on_the_fifth_hit_for_five_hits(constants, class_lines, slots, weapon) -> None:
    """Every fifth hit brings five more: the character falls in about half the hits."""
    damage = most_health(constants, class_lines) / (20.5 * hit_taken(constants, class_lines))
    branded = one_creature(damage=damage, mods=("Demonic_Infernal_Brand",))
    with_brand, _ = against([branded], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    without, _ = against([dict(branded, mods=())], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert 0.4 < with_brand["seconds"] / without["seconds"] < 0.65, (with_brand["seconds"], without["seconds"])


def test_grave_touch_hits_half_again_below_half_health(constants, class_lines, slots, weapon) -> None:
    """The second half of the character's health goes in two thirds of the hits."""
    damage = most_health(constants, class_lines) / (20.5 * hit_taken(constants, class_lines))
    touch = one_creature(damage=damage, mods=("Death_Grave_Touch",))
    with_touch, _ = against([touch], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    without, _ = against([dict(touch, mods=())], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert 0.75 * without["seconds"] < with_touch["seconds"] < without["seconds"] - 2.0


def test_undying_will_rises_once_at_half_health_with_half_again_the_damage(constants, class_lines, slots,
                                                                          weapon) -> None:
    """A Common Imp that falls rises as a new one at half its maximum health and 50% increased damage, carrying no
    modifier, so it does not rise again."""
    imp = dict(make_creature("Imp", "Common", TEST_CONTEXT, ["Death_Undying_Will"]), health=1.0e-9, interval=NEVER)
    _, left = against([imp], constants, class_lines, slots, weapon, gear=(1.0, 1.0e-9))
    assert len(left) == 2 and left[1]["risen"] is True and left[1]["kind"] == "Imp"
    assert left[1]["health"] == pytest.approx(0.5 * left[1]["max"], rel=1e-3)
    assert left[1]["increased"] == 1.5
    _, left = against([dict(imp, mods=())], constants, class_lines, slots, weapon, gear=(1.0, 1.0e-9))
    assert len(left) == 1


def test_haunting_leaves_a_common_copy_at_half_health(constants, class_lines, slots, weapon) -> None:
    """An Elite Imp that falls leaves a Common Imp with no modifiers, at half the Common's maximum health."""
    imp = dict(make_creature("Imp", "Elite", TEST_CONTEXT, ["Death_Haunting"]), health=1.0e-9, interval=NEVER)
    _, left = against([imp], constants, class_lines, slots, weapon, gear=(1.0, 1.0e-9))
    assert len(left) == 2 and left[1]["copy"] is True
    assert left[1]["rarity"] == "Common" and not left[1]["m"]
    assert left[1]["health"] == pytest.approx(0.5 * left[1]["max"], rel=1e-3)
    assert left[1]["max"] == pytest.approx(make_creature("Imp", "Common", TEST_CONTEXT, [])["health"])


def test_inferno_charge_lands_at_twelve_seconds_and_leaves_a_burning_path(constants, class_lines, slots,
                                                                          weapon) -> None:
    """A charge of 150% that kills lands at twelve seconds. One that takes 40%, from a carrier the character kills at
    about twenty seconds, before a second charge, leaves a path that burns about a quarter more over its four
    seconds."""
    most, taken = most_health(constants, class_lines), hit_taken(constants, class_lines)
    charger = one_creature(damage=2.0 * most / (1.5 * taken), interval=NEVER, mods=("Demonic_Inferno_Charge",))
    result, _ = against([charger], constants, class_lines, slots, weapon)
    assert result["won"] is False and 11.5 < result["seconds"] < 12.5
    pace = 1000.0 / seconds_to_kill(1000.0, (), constants, class_lines, slots, weapon, rules=CORRECTED_WITHOUT_POTION)
    result, _ = against([dict(charger, damage=0.4 * most / (1.5 * taken), health=20.0 * pace)], constants,
                        class_lines, slots, weapon)
    assert result["won"] is True and result["lowest"] < 0.5
    result, _ = against([dict(charger, mods=())], constants, class_lines, slots, weapon)
    assert result["lowest"] == 1.0


def test_soul_tether_sends_back_a_tenth_of_the_health_lost(constants, class_lines, slots, weapon) -> None:
    """A tethered creature that never swings still hurts the character the character hits it."""
    tethered = one_creature(interval=NEVER, mods=("Death_Soul_Tether",))
    result, _ = against([tethered], constants, class_lines, slots, weapon)
    assert result["lowest"] < 0.9
    result, _ = against([dict(tethered, mods=())], constants, class_lines, slots, weapon)
    assert result["lowest"] == 1.0


def test_final_curse_costs_health_for_each_skill_used_for_five_seconds(constants, class_lines, slots,
                                                                       weapon) -> None:
    """The cursed carrier falls to the first blow; each skill the character uses in the next five seconds costs it 5%
    of its maximum health, and nothing else hurts it."""
    cursed = one_creature(health=1.0e-9, interval=NEVER, mods=("Death_Final_Curse",))
    result, _ = against([cursed, one_creature(interval=NEVER)], constants, class_lines, slots, weapon,
                        use_skills=True)
    share = 0.05 * hit_taken(constants, class_lines)
    assert 1.0 - 10 * share < result["lowest"] < 1.0 - 0.9 * share
    result, _ = against([dict(cursed, mods=()), one_creature(interval=NEVER)], constants, class_lines, slots, weapon,
                        use_skills=True)
    assert result["lowest"] == 1.0


def test_sacrificial_bond_shares_the_carriers_damage_with_its_ally(constants, class_lines, slots, weapon) -> None:
    """Every blow strikes the carrier alone; the ally loses as much as the carrier keeps."""
    rules = CORRECTED_WITHOUT_POTION - {"area", "aura"}
    carrier = one_creature(health=1.0e6, interval=NEVER, mods=("Demonic_Sacrificial_Bond",))
    ally = one_creature(health=1.0e6, interval=NEVER)
    _, left = against([carrier, ally], constants, class_lines, slots, weapon, rules=rules)
    assert 1.0e6 - left[0]["health"] > 0.0
    assert 1.0e6 - left[1]["health"] == pytest.approx(1.0e6 - left[0]["health"])
    _, left = against([dict(carrier, mods=()), ally], constants, class_lines, slots, weapon, rules=rules)
    assert left[1]["health"] == 1.0e6


def test_infernal_sacrifice_eats_an_ally_at_six_seconds(constants, class_lines, slots, weapon) -> None:
    """The ally dies, the carrier heals a quarter of its own maximum health and is hastened for eight seconds."""
    carrier = one_creature(health=100.0, max=1000.0, interval=NEVER, mods=("Demonic_Infernal_Sacrifice",))
    ally = one_creature(interval=NEVER)
    _, left = against([carrier, ally], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[1]["health"] == 0.0
    assert left[0]["health"] == pytest.approx(100.0 + 0.25 * 1000.0)
    assert 13.5 < left[0]["fast_until"] < 14.5
    _, left = against([dict(carrier, mods=()), ally], constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[1]["health"] > 0.0


def seconds_to_kill(health: float, pack_mods: tuple, constants, class_lines, slots, weapon, *, rules,
                    second: dict | None = None) -> float:
    """How long the character takes to kill a creature of `health` carrying `pack_mods`, by basic swings."""
    pack = [one_creature(health=health, interval=NEVER, mods=pack_mods)] + ([second] if second else [])
    result, _ = against(pack, constants, class_lines, slots, weapon, rules=rules)
    assert result["won"] is True
    return result["seconds"]


def test_spectral_shift_empties_every_blow_from_fifteen_to_twenty_seconds(constants, class_lines, slots,
                                                                          weapon) -> None:
    """A creature that takes 22 seconds to kill takes about five more when it shifts out at fifteen."""
    rules = CORRECTED_WITHOUT_POTION
    pace = 1000.0 / seconds_to_kill(1000.0, (), constants, class_lines, slots, weapon, rules=rules)
    plain = seconds_to_kill(22.0 * pace, (), constants, class_lines, slots, weapon, rules=rules)
    shifting = seconds_to_kill(22.0 * pace, ("Death_Spectral_Shift",), constants, class_lines, slots, weapon,
                               rules=rules)
    assert 4.0 < shifting - plain < 6.5, (plain, shifting)


def test_beguiling_stops_the_characters_direct_blows_two_seconds_in_ten(constants, class_lines, slots,
                                                                         weapon) -> None:
    """Basic swings are direct; a creature that charms whoever strikes it takes longer to kill by them."""
    rules = CORRECTED_WITHOUT_POTION - {"aura"}
    pace = 1000.0 / seconds_to_kill(1000.0, (), constants, class_lines, slots, weapon, rules=rules)
    plain = seconds_to_kill(30.0 * pace, (), constants, class_lines, slots, weapon, rules=rules)
    charming = seconds_to_kill(30.0 * pace, ("Demonic_Beguiling",), constants, class_lines, slots, weapon,
                               rules=rules)
    assert 1.15 * plain < charming < 1.35 * plain, (plain, charming)


def test_unholy_sigils_hold_an_ally_at_one_health_from_twenty_to_twenty_eight_seconds(
        constants, class_lines, slots, weapon) -> None:
    """The ally that would fall at 24 seconds stands until the sigil ends at 28; the caster's own does not cover it."""
    rules = CORRECTED_WITHOUT_POTION - {"area", "aura"}
    pace = 1000.0 / seconds_to_kill(1000.0, (), constants, class_lines, slots, weapon, rules=rules)
    caster = one_creature(health=2.0 * pace, interval=NEVER, mods=("Demonic_Unholy_Sigils",))
    plain = seconds_to_kill(24.0 * pace, (), constants, class_lines, slots, weapon, rules=rules,
                            second=dict(caster, mods=()))
    held = seconds_to_kill(24.0 * pace, (), constants, class_lines, slots, weapon, rules=rules, second=caster)
    assert 2.5 < held - plain < 5.0, (plain, held)


def test_mortal_reminder_stops_the_characters_healing_after_each_hit(constants, class_lines, slots, weapon) -> None:
    """Hit every two seconds, a character that cannot heal for four after each hit falls sooner, its potion
    included."""
    damage = most_health(constants, class_lines) / (12.0 * hit_taken(constants, class_lines))
    reminder = one_creature(damage=damage, interval=2.0, mods=("Death_Mortal_Reminder",))
    held, _ = against([reminder], constants, class_lines, slots, weapon, rules=CORRECTED_MODEL, gear=(1.0, 0.0))
    healed, _ = against([dict(reminder, mods=())], constants, class_lines, slots, weapon, rules=CORRECTED_MODEL,
                        gear=(1.0, 0.0))
    assert held["won"] is False and held["seconds"] < healed["seconds"] - 4.0, (held["seconds"], healed["seconds"])


WAR_CONTEXT = (1, "Basic", "None", 8, 3, 0.0, "Outpost", None, "War")


def test_a_war_floor_fights_one_squad_drawn_as_the_game_draws_it() -> None:
    """`draw_squad`: one rung for the whole squad at the spawn weights, held below the bosses; the Centurion first, one
    rung up and held there too; the rest in `WarSquadShapeFor`'s counts and order; each member drawing its own rung's
    count of War's and the Generic rows. Without "squads" a War floor fights the stand-in's groups."""
    from cataclysm_sim import enemy_stats as es

    kinds, shapes, highest = read_war_squads()
    assert kinds == ("Shieldbearer", "Archer", "Gunner", "Legionary", "Diver") and highest == 3
    assert shapes == {0: (3, 2, 1, 2, 1), 1: (2, 2, 1, 1, 0), 2: (2, 1, 1, 1, 0), 3: (1, 1, 1, 1, 0)}
    pool = set(modifier_pool("War"))
    with ENEMY_MODIFIERS.open(encoding="utf-8-sig", newline="") as handle:
        assert pool == {row["Name"] for row in csv.DictReader(handle) if row["CataclysmType"] in ("War", "Generic")}
    tally = {rung: 0 for rung in range(highest + 1)}
    for n in range(4000):
        squad = draw_pack(f"squad/{n}", "War", floors=8, floor=3, modifiers=True, squads=True)
        rung = es.rarity_step(squad[1]["rarity"])
        tally[rung] += 1
        assert squad[0]["kind"] == "Centurion" and squad[0]["leader"] is True
        assert es.rarity_step(squad[0]["rarity"]) == min(rung + 1, highest)
        assert [c["kind"] for c in squad[1:]] == [kind for kind, count in zip(kinds, shapes[rung], strict=True)
                                                  for _ in range(count)]
        assert all(es.rarity_step(c["rarity"]) == rung and not c["leader"] for c in squad[1:])
        assert all(len(c["mods"]) == es.rarity_step(c["rarity"]) and set(c["mods"]) <= pool for c in squad)
    weights = dict(rarity_draw())
    for rarity, weight in weights.items():
        assert abs(tally[es.rarity_step(rarity)] / 4000 - weight / sum(weights.values())) < 0.025, tally
    stand_in = {name for name, _, _ in read_pack_kinds()[WAR_STAND_IN]}
    drawn: set[str] = set()
    for n in range(300):
        pack = draw_pack(f"squad/{n}", "War", floors=8, floor=3, modifiers=True)
        assert {c["kind"] for c in pack} <= stand_in
        drawn.update(row for c in pack for row in c["mods"])
    assert drawn and drawn <= set(modifier_pool(WAR_STAND_IN)), drawn - set(modifier_pool(WAR_STAND_IN))


def test_a_gunners_basic_attack_is_three_pellets_of_forty_percent(constants, class_lines, slots, weapon) -> None:
    """`make_creature` gives the Gunner its volley, 1.2 of its hit; the fight strikes for it."""
    assert make_creature("Gunner", "Common", WAR_CONTEXT, [])["volley"] == pytest.approx(1.2)
    assert make_creature("Archer", "Common", WAR_CONTEXT, [])["volley"] == 1.0
    lost = []
    for volley in (1.0, 1.2):
        result, _ = against([one_creature(damage=20.0, interval=100.0, volley=volley)], constants, class_lines,
                            slots, weapon, gear=(1.0, 0.0))
        lost.append(1.0 - result["lowest"])
    # Not exact: the character regenerates within the step the hit lands in.
    assert lost[1] == pytest.approx(1.2 * lost[0], rel=5e-3) and lost[0] > 0.0


def test_armored_juggernaut_and_battle_scarred_are_built_at_spawn() -> None:
    """Armored Juggernaut: half again of armour. Battle Scarred: twice the critical strike chance and 30 resistance
    more."""
    from cataclysm_sim import damage as dm
    from cataclysm_sim import enemy_stats as es

    stats = es.strength_on_floor("Elite", 1, "Basic", "None", 8, 3, 0.0, kind="Shieldbearer", ring="Outpost")
    resisted = (1.0 - dm.effective_resistance(stats.archetype.resistance, 0.0) / 100.0)
    plain = make_creature("Shieldbearer", "Elite", WAR_CONTEXT, [])
    assert plain["mitigation"] == pytest.approx((1.0 - dm.armor_reduction(stats.armor, 1) / 100.0) * resisted)
    armoured = make_creature("Shieldbearer", "Elite", WAR_CONTEXT, ["War_Armored_Juggernaut"])
    assert armoured["mitigation"] == pytest.approx((1.0 - dm.armor_reduction(1.5 * stats.armor, 1) / 100.0)
                                                   * resisted)
    scarred = make_creature("Shieldbearer", "Elite", WAR_CONTEXT, ["War_Battle_Scarred"])
    tougher = 1.0 - dm.effective_resistance(stats.archetype.resistance + 30.0, 0.0) / 100.0
    assert scarred["mitigation"] == pytest.approx(plain["mitigation"] / resisted * tougher)
    assert scarred["mitigation"] < plain["mitigation"]
    extra = stats.crit_multiplier / 100.0 - 1.0
    assert plain["crit"] == pytest.approx(1.0 + stats.crit_chance / 100.0 * extra)
    assert scarred["crit"] == pytest.approx(1.0 + min(100.0, 2.0 * stats.crit_chance) / 100.0 * extra)


def test_commander_and_drums_of_war_hasten_the_others_and_multiply(constants, class_lines, slots, weapon) -> None:
    """An ally that hits every 1.8 seconds kills the character in 1/1.2 of the time under Commander, 1/1.5 under Drums
    of War and 1/1.8 under both; the carrier is not hastened by its own. Six hits kill, so that the character's
    regeneration, which faster hits leave less time for, moves the ratios little."""
    damage = most_health(constants, class_lines) / (6.0 * hit_taken(constants, class_lines))
    ally = one_creature(damage=damage, interval=1.8)

    def time_to_fall(mods: tuple) -> float:
        result, left = against([one_creature(interval=NEVER, mods=mods), ally], constants, class_lines, slots, weapon,
                               gear=(1.0, 0.0))
        assert result["won"] is False and left[0]["fast_until"] < 0.0 and left[0]["drummed_until"] < 0.0
        return result["seconds"]

    plain = time_to_fall(())
    assert 0.80 < time_to_fall(("War_Commander",)) / plain < 0.87
    assert 0.63 < time_to_fall(("War_Drums_of_War",)) / plain < 0.70
    assert 0.52 < time_to_fall(("War_Commander", "War_Drums_of_War")) / plain < 0.59


def test_phalanx_cuts_the_carriers_damage_by_a_tenth_an_ally_to_the_cap(constants, class_lines, slots,
                                                                        weapon) -> None:
    """Every blow strikes the carrier alone: with three allies it keeps seven tenths of what it takes, with nine a
    quarter, the cap."""
    rules = CORRECTED_WITHOUT_POTION - {"area", "aura"}

    def lost(mods: tuple, allies: int) -> float:
        pack = [one_creature(health=1.0e6, interval=NEVER, mods=mods)]
        pack += [one_creature(health=1.0e6, interval=NEVER) for _ in range(allies)]
        _, left = against(pack, constants, class_lines, slots, weapon, rules=rules)
        return 1.0e6 - left[0]["health"]

    for allies, kept in ((3, 0.7), (9, 0.25)):
        plain = lost((), allies)
        assert plain > 0.0
        assert lost(("War_Phalanx",), allies) == pytest.approx(kept * plain, rel=1e-6)


def test_shield_wall_takes_a_quarter_of_a_projectile_and_all_of_a_swing(constants, class_lines, slots,
                                                                        weapon) -> None:
    """Basic swings strike it in full; with the skills, Emberhurl's blows are cut to a quarter."""
    rules = CORRECTED_WITHOUT_POTION - {"aura"}

    def lost(mods: tuple, use_skills: bool) -> float:
        _, left = against([one_creature(health=1.0e6, interval=NEVER, mods=mods)], constants, class_lines, slots,
                          weapon, rules=rules, use_skills=use_skills)
        return 1.0e6 - left[0]["health"]

    assert lost(("War_Shield_Wall",), False) == pytest.approx(lost((), False), rel=1e-9)
    plain, walled = lost((), True), lost(("War_Shield_Wall",), True)
    assert 0.25 * plain < walled < 0.99 * plain, (plain, walled)


def test_artillery_barrage_lands_its_shells_a_second_and_a_half_after_each_call(constants, class_lines, slots,
                                                                                 weapon) -> None:
    """The first shells land at 7.5 seconds: three, each 1.5 of the carrier's hit, at the estimated share that
    lands; a carrier killed at nine seconds lands that volley only. One killed at seven seconds, between the call and
    the landing, lands nothing, while a creature that never falls keeps the fight going past the landing."""
    assert ARTILLERY_SHELL_HITS == 0.86
    rules = CORRECTED_WITHOUT_POTION
    pace = 1000.0 / seconds_to_kill(1000.0, (), constants, class_lines, slots, weapon, rules=rules)
    barrage = one_creature(damage=10.0, interval=NEVER, mods=("War_Artillery_Barrage",))
    result, _ = against([dict(barrage, health=9.0 * pace)], constants, class_lines, slots, weapon, rules=rules)
    assert result["won"] is True and 7.5 < result["seconds"] < 12.0
    assert result["lowest"] == pytest.approx(1.0 - 3 * 0.86 * 1.5 * 10.0 * hit_taken(constants, class_lines)
                                             / most_health(constants, class_lines), abs=0.01)
    assert result["lowest"] < 0.99
    result, _ = against([dict(barrage, health=7.0 * pace)], constants, class_lines, slots, weapon, rules=rules)
    assert result["won"] is True and 6.0 < result["seconds"] < 7.5
    result, left = against([dict(barrage, health=7.0 * pace), one_creature(interval=NEVER)], constants, class_lines,
                           slots, weapon, rules=rules)
    assert left[0]["health"] <= 0.0 and result["seconds"] > 7.5 and result["lowest"] == 1.0


def test_one_on_one_eats_every_ally_a_second_in(constants, class_lines, slots, weapon) -> None:
    """The allies die; the carrier gains half their maximum health, to its maximum and its health, and half their
    attack damage."""
    carrier = one_creature(health=500.0, max=1000.0, interval=NEVER, mods=("War_1_On_1",))
    allies = [one_creature(health=50.0, max=100.0, damage=4.0, interval=NEVER),
              one_creature(health=300.0, damage=6.0, interval=NEVER)]
    _, left = against([carrier] + allies, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[1]["health"] == 0.0 and left[2]["health"] == 0.0
    assert left[0]["max"] == pytest.approx(1000.0 + 0.5 * 400.0)
    assert left[0]["health"] == pytest.approx(500.0 + 0.5 * 400.0)
    assert left[0]["damage"] == pytest.approx(0.5 * 10.0)
    _, left = against([dict(carrier, mods=())] + allies, constants, class_lines, slots, weapon, gear=(1.0, 0.0))
    assert left[1]["health"] > 0.0 and left[0]["max"] == 1000.0


def test_a_squad_starts_no_attack_for_two_seconds_after_its_leader_falls(constants, class_lines, slots,
                                                                         weapon) -> None:
    """A creature that kills the character with its first hit, at one second, kills it about two seconds later when
    the squad's leader has fallen at once."""
    killer = one_creature(damage=10.0 * most_health(constants, class_lines) / hit_taken(constants, class_lines))
    times = []
    for leader in (False, True):
        result, _ = against([one_creature(health=1.0e-9, interval=NEVER, leader=leader), killer], constants,
                            class_lines, slots, weapon)
        assert result["won"] is False
        times.append(result["seconds"])
    assert 1.75 <= times[1] - times[0] <= 2.5, times


# ---------------------------------------------------------------------------
# THE GUARD ON TIER 1'S CREATURE DAMAGE, since issue #2749.
#
# The owner ruled on 2026-11-18 to "make the first levels much cheaper ... Then re-set tier 1 enemy damage so a
# character levelling at that pace survives". The coordinating session set the target on 2026-11-19: the starting
# character, starting at level 1 and levelling as it kills half of each floor's creatures, beats a full pack of 10
# Common Imps, as the game builds them, on every floor of every Outpost ordinary dungeon the first surge makes, with at
# least 10% of its health left on the last floor. Until then the target was a level 20 character (`DefaultLevel`) on a
# 12-floor Basic dungeon with no sub-type (issue #1569), which a new character never is and which a surge never makes.

#: The share of each floor's creatures the character kills, for the experience it banks. A judgement (issue #925:
#: nobody has measured what share a player kills); the opening's cost was fitted at the same share.
KILL_SHARE = 0.5

#: The least share of its health the character ends the last floor with.
LEAST_HEALTH_LEFT = 0.10

#: The simulation's seeds whose first surge's dungeons are walked: every one of them, every sub-type a surge rolls and
#: modifier scores from 5 to 50. The damage scale was fitted on the same seeds, when they made 3,057 Outpost ordinary
#: dungeons; since Demonic follows the front line (2026-11-19, issue #2749) they make 3,171, because a Demonic first
#: wave, which put 134 of its 396 dungeons on a Bulwark or a Sanctuary, now lands all of them on Outposts.
FIRST_SURGE_SEEDS = range(300)

#: The damage scale tier 1 had until issue #2749, which the control below must lose with.
FORMER_FIRST_TIER_SCALE = 0.20


def experience_model() -> dict:
    """`sim/analyse_experience_curve.py`'s globals, its printed report thrown away. Its `whole_level_cost` is the
    game's curve: `tools/tests/test_experience_curve_port.py` holds the two equal at every level."""
    with contextlib.redirect_stdout(io.StringIO()):
        return runpy.run_path(str(EXPERIENCE_MODEL))


def first_surge_dungeons(seeds=FIRST_SURGE_SEEDS) -> list:
    """The Outpost ordinary dungeons the simulation's first surge makes, for each seed: the opening wave a new
    character walks into. `Simulation.trigger_surge` is what the engine calls on day 0."""
    from cataclysm_sim.config import CityTier, DungeonType, TuningConfig
    from cataclysm_sim.engine import Simulation

    out = []
    for seed in seeds:
        sim = Simulation(TuningConfig(), seed)
        sim.trigger_surge()
        found = [d for d in sim.dungeons.values()
                 if d.dtype is DungeonType.BASIC and d.city_tier is CityTier.OUTPOST]
        # WHICH RUN IT CAME FROM, for `walk`'s draw of each floor's group: a dungeon's identifier is only unique within
        # its own run.
        for dungeon in found:
            dungeon.pack_key = f"surge/{seed}/{dungeon.did}"
        out += found
    return out


def floor_experience(model: dict, subtype: str, floors: int, floor: int, modifier_score: float,
                     dungeon_type: str = "Basic", tier: int = 1) -> float:
    """What killing every creature on one floor pays, at tier 1 unless told otherwise: each rarity's design score,
    which IS its experience, at the floor's spawn weights and population, the dungeon's boss added on its last floor.
    The same arithmetic as `analyse_experience_curve.dungeon_experience`, on the dungeon's own type, sub-type and
    modifiers."""
    from cataclysm_sim import scoring

    scores = scoring.enemy_scores(tier, dungeon_type, subtype, floors, floor, modifier_score)
    paid = model["POPULATION"] * sum(max(0, scores[rarity]) * weight
                                     for rarity, weight in model["WEIGHTS"].items())
    if floor == floors:
        paid += max(0, scoring.final_boss_score(tier, dungeon_type, subtype, floors, modifier_score))
    return model["SHORT_DUNGEON_PAY"] * paid  # A third more a kill since 2027-01-01.


def level_for(total: float, model: dict) -> int:
    """The level a total amount of experience reaches from level 1, on the game's curve."""
    level, paid = 1, 0
    while level < model["MAX_LEVEL"] and paid + model["whole_level_cost"](level + 1) <= total:
        paid += model["whole_level_cost"](level + 1)
        level += 1
    return level


def level_after(dungeon, model, kill_share=KILL_SHARE) -> int:
    """The level a new character ends a dungeon at from its experience alone, every floor's share banked: no fight,
    so the curve's target is checked apart from the damage scale's."""
    banked = sum(kill_share * floor_experience(model, dungeon.subtype, dungeon.floors, floor, dungeon.modifier_score)
                 for floor in range(1, dungeon.floors + 1))
    return level_for(banked, model)


def band_figure(table: dict[int, float], level: int) -> float:
    """The figure of the first band whose highest level is at or above `level`, the last band's above them all."""
    for highest in sorted(table):
        if level <= highest:
            return table[highest]
    return table[max(table)]


def draw_stretch(key: str, cataclysm: str, *, size: int, rules, **floor) -> list[dict]:
    """The creatures one fight of a floor's sequence is against: one group (`draw_pack`), with its escort under
    "escorts", or, when `size` is above nought, groups drawn one after another until the fight holds `size` creatures.
    The first group is drawn from `key` itself; the next from `key`/1, `key`/2 and on."""
    stretch: list[dict] = []
    group = 0
    while not stretch or len(stretch) < size:
        stretch += draw_pack(key if group == 0 else f"{key}/{group}", cataclysm, modifiers="modifiers" in rules,
                             squads="squads" in rules, escorts="escorts" in rules, played="played" in rules,
                             **floor)
        group += 1
    return stretch


def walk(dungeon, *, model, lines, constants, slots, weapon, kill_share=KILL_SHARE, first_tier_scale=None,
         dungeon_type="Basic", ring="Outpost", banked=0.0, fight_model=None, gear=None, tier: int = 1,
         sender_weights: dict[str, float] | None = None, logged_stretches: bool = False) -> dict:
    """A character through one dungeon, floor by floor: it fights the floor's pack at the level it held when the floor
    began, then banks `kill_share` of the floor's experience. A new character by default: an Outpost's Basic dungeon
    and nothing banked; a campaign's clear passes its own type, ring and the experience banked before it.
    `first_tier_scale` replaces the damage scale of `tier` on that ring when given, for the controls and the tier
    curve's fit. `tier` IS THE DIFFICULTY TIER THE DUNGEON IS WALKED AT, 1 unless told: every creature is built at it,
    the armour that cuts the character's blows reads it, and the experience banked is paid at it. Returns whether every
    floor was won, the first floor lost, the share of health left on the last floor, the level at the end, and each
    floor's lowest share of health with the level it was fought at (`lows`).

    UNDER "kinds" each floor fights the group `draw_pack` draws for it, from the groups of the Cataclysm that sent the
    dungeon (`source`, which the simulation draws as the game does: one of the run's living Cataclysms, evenly,
    `UCataclysmEmpireRun`), seeded by the dungeon's `pack_key`. `sender_weights`, when given, draws the sender instead,
    at those weights, for a sensitivity measurement. Otherwise each floor fights ten Common Imps. `gear` passes to
    `fight`; when it is callable it is asked for the floor's level's, since a played character's gear grows with it.

    UNDER "sequence" (with "kinds") A FLOOR IS A SEQUENCE OF FIGHTS, the coordinating session's ruling of 2026-12-16:
    one group a fight, its escort with it when one is drawn (`draw_stretch`), until the character has killed
    `kill_share` of the floor's population (`POPULATION`, the creatures a floor places), the share its experience is
    banked at. The character carries its health, mana, cooldowns and potion charges from each fight to the next
    (`fight`'s `carry`), resting `STRETCH_GAP_SECONDS` between two fights and `FLOOR_GAP_SECONDS` between floors, and
    enters the dungeon full. A floor's low is the lowest of its fights'. The first fight of a floor is the group the
    floor drew before "sequence", so the two can be compared.

    `logged_stretches` MAKES EACH FIGHT AS LARGE AS THE OWNER'S LOGS SHOW, for the rows that check the model against
    those logs and for a sensitivity row: groups are added to a fight, each with its own chance of an escort, until it
    holds `LOGGED_STRETCH_CREATURES` for the character's level."""
    from cataclysm_sim import enemy_stats as es

    rules = FIGHT_MODEL if fight_model is None else frozenset(fight_model)
    class_name = constants["starting_class"]
    key = getattr(dungeon, "pack_key", f"{getattr(dungeon, 'did', 0)}/{dungeon.floors}/{dungeon.subtype}")
    sender = getattr(dungeon, "source", "") or "Demonic"
    if sender_weights:
        rng = random.Random(f"{key}/sender")
        sender = rng.choices(list(sender_weights), weights=list(sender_weights.values()))[0]
    left = 0.0
    lows: list[tuple[int, float]] = []
    carry: dict | None = None
    for floor in range(1, dungeon.floors + 1):
        level = level_for(banked, model)
        if "kinds" in rules and "sequence" in rules:
            size = band_figure(LOGGED_STRETCH_CREATURES, level) if logged_stretches else 0
            killed, low, index = 0, 1.0, 0
            while killed < kill_share * model["POPULATION"]:
                stretch = draw_stretch(f"{key}/{floor}" if index == 0 else f"{key}/{floor}/{index}", sender,
                                       size=size, floors=dungeon.floors, floor=floor, dungeon_type=dungeon_type,
                                       subtype=dungeon.subtype, modifier_score=dungeon.modifier_score, ring=ring,
                                       first_tier_scale=first_tier_scale, rules=rules, tier=tier)
                result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, fight_model=rules,
                               constants=constants, pack=stretch, gear=gear(level) if callable(gear) else gear,
                               carry=carry, tier=tier)
                low = min(low, result["lowest"])
                if result["won"] is not True:
                    lows.append((level, low))
                    return {"won": False, "lost_on": floor, "left": 0.0, "level": level, "lows": lows}
                carry = dict(result["carry"], rest=STRETCH_GAP_SECONDS)
                killed += len(stretch)
                index += 1
            lows.append((level, low))
            left = carry["health"]
            banked += kill_share * floor_experience(model, dungeon.subtype, dungeon.floors, floor,
                                                    dungeon.modifier_score, dungeon_type, tier)
            carry["rest"] = band_figure(FLOOR_GAP_SECONDS, level_for(banked, model))
            continue
        if "kinds" in rules:
            pack = draw_pack(f"{key}/{floor}", sender, floors=dungeon.floors, floor=floor, dungeon_type=dungeon_type,
                             subtype=dungeon.subtype, modifier_score=dungeon.modifier_score, ring=ring,
                             first_tier_scale=first_tier_scale, modifiers="modifiers" in rules,
                             squads="squads" in rules, played="played" in rules, tier=tier)
            result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, fight_model=rules,
                           constants=constants, pack=pack, gear=gear(level) if callable(gear) else gear, tier=tier)
        else:
            imp = es.strength_on_floor("Common", tier, dungeon_type, dungeon.subtype, dungeon.floors, floor,
                                       dungeon.modifier_score, kind="Imp", ring=ring)
            damage = imp.damage_per_hit
            if first_tier_scale is not None:
                damage = damage / es.damage_scale(tier, ring) * first_tier_scale
            result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, fight_model=fight_model,
                           constants=dict(constants, imp_health=str(imp.health), imp_damage=str(damage)),
                           gear=gear(level) if callable(gear) else gear, tier=tier)
        lows.append((level, result["lowest"]))
        if result["won"] is not True:
            return {"won": False, "lost_on": floor, "left": 0.0, "level": level, "lows": lows}
        left = result["health_left"] / result["max_health"]
        banked += kill_share * floor_experience(model, dungeon.subtype, dungeon.floors, floor,
                                                dungeon.modifier_score, dungeon_type, tier)
    return {"won": True, "lost_on": None, "left": left, "level": level_for(banked, model), "lows": lows}


@pytest.fixture(scope="module")
def model() -> dict:
    return experience_model()


@pytest.fixture(scope="module")
def surge_dungeons() -> list:
    dungeons = first_surge_dungeons()
    assert len(dungeons) > 2000, (f"only {len(dungeons)} first-surge Outpost dungeons; the set this was fitted on had "
                                  "3,057, and 3,171 since Demonic follows the front line")
    return dungeons


def test_a_new_character_beats_the_pack_on_every_floor_of_every_first_surge_dungeon(
        model, surge_dungeons, constants, class_lines, slots, weapon) -> None:
    """THE GUARD ON TIER 1'S DAMAGE SCALE ON AN OUTPOST (`UCataclysmEnemyScore::DamageScaleAtFirstTier`, 0.05 since
    issue #2749). The other rings' are guarded at the end of this file."""
    failed = []
    for dungeon in surge_dungeons:
        result = walk(dungeon, model=model, lines=class_lines, constants=constants, slots=slots, weapon=weapon)
        if not result["won"] or result["left"] < LEAST_HEALTH_LEFT:
            failed.append((dungeon.did, dungeon.subtype, dungeon.floors, dungeon.modifier_score,
                           result["lost_on"], round(result["left"], 3)))
    assert not failed, (
        f"{len(failed)} of {len(surge_dungeons)} first-surge Outpost dungeons are lost, or won with under "
        f"{LEAST_HEALTH_LEFT:.0%} of the character's health left on the last floor, by a new {constants['starting_class']} "
        f"levelling at {KILL_SHARE:.0%} of each floor's kills. (id, sub-type, floors, modifier score, floor lost, "
        f"health left), the first ten: {failed[:10]}. The tier 1 damage scale was fitted so none is. Issue #2749.")


def test_control_the_former_tier_one_scale_loses_those_dungeons(
        model, surge_dungeons, constants, class_lines, slots, weapon) -> None:
    """THE CONTROL: the walk tells a survivable scale from one that is not. At 0.20, tier 1's figure until issue #2749
    and fitted to a level 20 character, the same new character loses most of the same dungeons."""
    lost = sum(1 for dungeon in surge_dungeons
               if not walk(dungeon, model=model, lines=class_lines, constants=constants, slots=slots, weapon=weapon,
                           first_tier_scale=FORMER_FIRST_TIER_SCALE)["won"])
    assert lost > len(surge_dungeons) // 2, (
        f"at the former scale of {FORMER_FIRST_TIER_SCALE} the new character loses only {lost} of "
        f"{len(surge_dungeons)} dungeons, so this walk no longer tells the two scales apart")


def test_a_new_character_gains_at_least_three_levels_over_a_first_dungeon_of_four_or_five_floors(
        model, surge_dungeons) -> None:
    """ISSUE #2749, B4: "a new character gains at least three levels (level 1 to level 4 or higher) over a first
    dungeon of the typical Outpost depth" -- the coordinating session's reading of the owner's "several", a judgement --
    at the kill share the opening's cost was fitted at. From the experience alone, so a changed damage scale cannot fail
    it; the guard above is the fight's. THE TYPICAL DEPTH IS 4 OR 5 FLOORS SINCE 2027-01-01, where a kill pays a third
    more; 7 or 8 until then. At the least depth, 3 floors, about half of them end at level 3 instead."""
    typical = [dungeon for dungeon in surge_dungeons if dungeon.floors in (4, 5)]
    # A floor on the sample's size, so the assertion below is about enough dungeons to mean something; it says nothing
    # about the levels.
    assert len(typical) > 400, f"only {len(typical)} first-surge Outpost dungeons of 4 or 5 floors"
    short = [(dungeon.did, dungeon.subtype, dungeon.floors, level)
             for dungeon in typical if (level := level_after(dungeon, model)) < 4]
    assert not short, f"{len(short)} of {len(typical)} end below level 4; the first ten: {short[:10]}"


# ---------------------------------------------------------------------------
# THE GUARD ON EACH RING'S TIER 1 DAMAGE, since issue #2749's ring slice.
#
# The project owner, 2026-11-19: "Rise by city ring" -- Outpost dungeons stay gentle, Bulwark and Sanctuary dungeons
# hit harder. The coordinating session ruled the figures the same day by the rule that chose the Outpost's 0.05: for
# each ring, the largest step of 0.01 at which every dungeon of that ring a tier 1 campaign clears, walked again from
# the level the character held when it entered, is won on every floor with at least `LEAST_HEALTH_LEFT` of its health
# left on the last. Fitted in `sim/analyse_opening.py` section 5 on 60 seeds of every policy; guarded here on fewer,
# for run time. A subset of a set that passes passes, so this guard can fail only when a figure, the fight, the
# experience model or the campaigns move.
#
# THE CAMPAIGNS RUN WITH DEMONIC FOLLOWING THE FRONT LINE, AS THE GAME'S DOES. The game's surge targets the exposed
# front line for every Cataclysm, ruled for Demonic on 2026-09-14 (issue #1085). The figures were fitted while the
# simulation's Demonic still ignored it, through a helper here, `game_front_line`, that made it follow the line while
# the campaigns ran. Since the next slice of issue #2749 the simulation follows the ruling itself and the helper is
# gone; the clears these campaigns give were compared, seeds 0 to 14, and are the same list.

#: The seeds of each policy's tier 1 campaigns the guard walks. The fit used 0 to 59 and was checked on 60 to 119.
#: 0 TO 16 SINCE ISSUE #2865, FROM 0 TO 14: with the surge rulings of 2026-11-23 and 2026-11-24 campaigns end sooner and
#: seeds 0 to 14 gave the Pillar 19 clears, under the 20 the fixture below asks for; 0 to 16 gives 23, the fewest seeds
#: that give more than 20. The coordinating session's ruling of 2026-11-24.
RING_GUARD_SEEDS = range(17)

#: The simulation's dungeon type -> the name `scoring` and `enemy_stats` take.
SCORING_TYPE = {"Basic": "Basic", "Quest": "Quest", "FallenCity": "Fallen City", "Cataclysm": "Cataclysm"}


class Clear:
    """One dungeon a campaign cleared: what `walk` needs, the ring its depth was rolled on, the ring of the city it
    stood on when cleared (None for the boss dungeon, which stands on no city), and the experience the character had
    banked when it entered, and the tier its campaign was played at."""

    def __init__(self, policy, seed, dungeon, banked, standing_on=None, is_rift=False, tier=1):
        self.policy, self.seed = policy, seed
        self.tier = tier
        self.is_rift = is_rift
        self.dungeon_type = SCORING_TYPE[dungeon.dtype.value]
        self.ring = dungeon.city_tier.value
        self.standing_on = standing_on
        self.subtype, self.floors, self.modifier_score = dungeon.subtype, dungeon.floors, dungeon.modifier_score
        self.banked = banked
        # WHO SENT IT AND WHICH IT IS, for `walk`'s draw of each floor's group under "kinds".
        self.source = dungeon.source
        self.pack_key = f"{policy}/{seed}/{dungeon.did}"


def campaign_clears(model, seeds=RING_GUARD_SEEDS, kill_share=KILL_SHARE, tier=1, banked_at_start=0.0) -> list:
    """Every dungeon every policy's campaign at `tier` clears for `seeds`, in the order cleared, the character starting
    with `banked_at_start` experience and banking `kill_share` of each floor's as it goes."""
    from cataclysm_sim import policies
    from cataclysm_sim.config import TuningConfig
    from cataclysm_sim.engine import Simulation

    class Logged(Simulation):
        def _finish_current(self):
            dungeon, before = self.current, self.cleared
            city = self.empire.cities.get(dungeon.city_id) if dungeon.city_id is not None else None
            rift = self.is_rift(dungeon)
            super()._finish_current()
            if self.cleared > before:
                self.cleared_in_order.append((dungeon, city.tier.value if city is not None else None, rift))

    out = []
    for name, policy in policies.ALL.items():
        for seed in seeds:
            sim = Logged(TuningConfig(tier=tier), seed)
            sim.cleared_in_order = []
            sim.run(policy)
            banked = banked_at_start
            for dungeon, standing_on, rift in sim.cleared_in_order:
                clear = Clear(name, seed, dungeon, banked, standing_on, rift, tier)
                out.append(clear)
                banked += kill_share * sum(
                    floor_experience(model, clear.subtype, clear.floors, floor, clear.modifier_score,
                                     clear.dungeon_type, tier) for floor in range(1, clear.floors + 1))
                clear.banked_after = banked
    return out


def walk_clear(clear, *, model, lines, constants, slots, weapon, first_tier_scale=None, fight_model=None,
               gear=None, sender_weights=None, logged_stretches=False) -> dict:
    """A campaign's clear walked again from the experience banked when it was entered, on its own ring, at the tier its
    campaign was played at."""
    return walk(clear, model=model, lines=lines, constants=constants, slots=slots, weapon=weapon, tier=clear.tier,
                first_tier_scale=first_tier_scale, dungeon_type=clear.dungeon_type, ring=clear.ring,
                banked=clear.banked, fight_model=fight_model, gear=gear, sender_weights=sender_weights,
                logged_stretches=logged_stretches)


@pytest.fixture(scope="module")
def clears(model) -> list:
    found = campaign_clears(model)
    by_ring = {ring: sum(1 for c in found if c.ring == ring) for ring in ("Outpost", "Bulwark", "Sanctuary", "Pillar")}
    # Measured 2026-11-19 on seeds 0 to 14: 3,884 Outpost, 493 Bulwark, 217 Sanctuary and 60 Pillar clears. Measured
    # 2026-11-24 on seeds 0 to 16, with the surge rulings of issue #2865: 2,320 Outpost, 1,032 Bulwark, 1,180 Sanctuary
    # and 23 Pillar. Measured 2026-12-04 on seeds 0 to 16 after issue #3037: 2,677 Outpost, 1,398 Bulwark, 1,266
    # Sanctuary and 39 Pillar. THE PILLAR COUNT IS BOSS CLEARS: all 39 are Cataclysm-type dungeons, 38 of them the boss
    # dungeon standing on no city. The walk below has no Pillar case, because an arena holds its boss and no pack (slice
    # S3 of issue #3037), so this count is what holds that the campaigns reach the boss.
    assert by_ring["Bulwark"] > 200 and by_ring["Sanctuary"] > 100 and by_ring["Pillar"] > 20, by_ring
    return found


#: NO PILLAR CASE, since slice S3 of issue #3037. Every Pillar clear is a Cataclysm-type dungeon, and every floor of one
#: is an arena that holds its boss and no pack (the coordinating session's ruling of 2026-12-04), so there is no Imp pack
#: there for this guard to walk, now or later. S1 skipped the case until S3; the coordinating session ruled on
#: 2026-12-04 to remove it rather than skip it for ever. The `clears` fixture still asserts more than 20 Pillar clears.
@pytest.mark.parametrize("ring", ["Bulwark", "Sanctuary"])
def test_every_dungeon_a_tier_one_campaign_clears_on_this_ring_is_won_with_health_left(
        ring, model, clears, constants, class_lines, slots, weapon) -> None:
    """THE GUARD ON EACH RING'S FIGURE (`UCataclysmEnemyScore::DamageScale(1, Ring)`, issue #2749's ring slice). The
    Outpost is guarded by the first-surge test above, and its later clears pass at 0.05 in the measurement."""
    from cataclysm_sim import enemy_stats as es

    failed = []
    # A RIFT IS LEFT OUT, since issue #51 slice B2: the owner made it harder on purpose (eight dungeon modifiers then, a
    # Sacrificial dungeon's two at tier 1 since issue #3028), so a ring's figure is not fitted to it, or every ordinary
    # dungeon on the ring would be made easier to make it survivable. With eight modifiers, 4 of these campaigns' Bulwark
    # and Sanctuary clears were Rifts lost or won under 10% health (seed 12, levels 8 to 11). RULED BY THE
    # COORDINATING SESSION ON 2026-11-24: "the guard fits ordinary content, and softening Rifts or lowering the rings
    # would undo a ruling or make every ordinary dungeon easier". `test_the_campaigns_clear_rifts_and_the_guard_leaves_
    # them_out` holds that the campaigns clear Rifts, so leaving them out is not a check over nothing.
    for clear in (c for c in clears if c.ring == ring and not c.is_rift):
        result = walk_clear(clear, model=model, lines=class_lines, constants=constants, slots=slots, weapon=weapon)
        if not result["won"] or result["left"] < LEAST_HEALTH_LEFT:
            failed.append((clear.policy, clear.seed, clear.dungeon_type, clear.subtype, clear.floors,
                           level_for(clear.banked, model), result["lost_on"], round(result["left"], 3)))
    assert not failed, (
        f"{len(failed)} of the {ring} dungeons tier 1 campaigns clear are lost, or won with under "
        f"{LEAST_HEALTH_LEFT:.0%} health left, at the {ring}'s damage scale of {es.damage_scale(1, ring)}. (policy, "
        f"seed, type, sub-type, floors, level at entry, floor lost, health left), the first ten: {failed[:10]}")


def test_the_campaigns_clear_rifts_and_the_guard_leaves_them_out(clears) -> None:
    """The ring guard above leaves Rifts out (its comment says why). This holds that the campaigns do clear Rifts on the
    inner rings, so leaving them out is a choice and not a check over nothing, and that what is left out is Rifts
    alone: four floors, Sacrificial, as the owner ruled."""
    rifts = [c for c in clears if c.is_rift]
    inner = [c for c in rifts if c.ring in ("Bulwark", "Sanctuary")]
    assert inner, "no campaign cleared a Rift on a Bulwark or a Sanctuary, so the guard leaves out nothing there"
    assert all((c.dungeon_type, c.subtype, c.floors) == ("Quest", "Sacrificial", 4) for c in rifts), (
        "a clear marked as a Rift is not a four-floor Sacrificial Quest dungeon")


def test_control_the_bulwarks_clears_are_lost_at_four_times_an_outposts_figure(
        model, clears, constants, class_lines, slots, weapon) -> None:
    """THE CONTROL: the walk tells a survivable ring figure from one that is not. At 0.20 -- tier 1's figure until issue
    #2749 -- the 60-seed measurement lost 176 of 2,039 Bulwark clears and left 123 more under 10% health; on this
    guard's 15 seeds, measured 2026-11-19, 52 of 493 fail, against the 24 this asks for."""
    bulwark = [c for c in clears if c.ring == "Bulwark"]
    failed = 0
    for clear in bulwark:
        result = walk_clear(clear, model=model, lines=class_lines, constants=constants, slots=slots, weapon=weapon,
                            first_tier_scale=FORMER_FIRST_TIER_SCALE)
        failed += not result["won"] or result["left"] < LEAST_HEALTH_LEFT
    assert failed > len(bulwark) // 20, (
        f"at {FORMER_FIRST_TIER_SCALE} only {failed} of {len(bulwark)} Bulwark clears fail, so this walk no longer "
        "tells a survivable ring figure from one that is not")


# ---------------------------------------------------------------------------
# THE GUARD ON HELLFIRE AURA'S BURN, since issue #2749's enemy burn slice.
#
# The project owner died on 2026-11-19 on floor 2 of a 5-floor Outpost dungeon at level 2, most of it to Hellfire Aura's
# burn: the status table's flat 25 a tick, which no tier, ring or floor scaled. The coordinating session ruled the same
# day that an enemy-applied damage over time is sized from what applies it, and set the share by the rule that chose tier
# 1's damage scale: a new character, levelling at half the kills, wins every floor of every first-surge Outpost dungeon
# with at least `LEAST_HEALTH_LEFT` of its health left while standing in a Hellfire Aura on every floor, carried by an
# Elite Abyssal Warden, the creature whose hit is the largest. `sim/analyse_enemy_burn_and_thorns.py` is the measurement.

#: The aura's carrier in the guard: the Elite of the kind whose hit is the largest, so the guard is the hardest case.
AURA_CARRIER = ("Elite", "Abyssal Warden")


def table_burn_per_tick() -> float:
    """The status table's burn, `DoT_Burn`'s flat figure a tick: what Hellfire Aura dealt until the enemy burn slice."""
    with (DATA / "StatusEffects.csv").open(encoding="utf-8-sig", newline="") as handle:
        for row in csv.DictReader(handle):
            if row["Name"] == "DoT_Burn":
                return float(row["FlatDamagePerTick"])
    raise AssertionError("no DoT_Burn row in game/Data/StatusEffects.csv")


def walk_in_an_aura(dungeon, *, model, lines, constants, slots, weapon, flat_burn=None,
                    kill_share=KILL_SHARE, fight_model=None) -> dict:
    """`walk`, with a Hellfire Aura burning the character for the whole of every floor's fight: the carrier's hit times
    the aura's share, or `flat_burn` a tick when given, for the control."""
    from cataclysm_sim import enemy_stats as es

    class_name = constants["starting_class"]
    banked, left = 0.0, 0.0
    for floor in range(1, dungeon.floors + 1):
        level = level_for(banked, model)
        imp = es.strength_on_floor("Common", 1, "Basic", dungeon.subtype, dungeon.floors, floor,
                                   dungeon.modifier_score, kind="Imp")
        carrier = es.strength_on_floor(AURA_CARRIER[0], 1, "Basic", dungeon.subtype, dungeon.floors, floor,
                                       dungeon.modifier_score, kind=AURA_CARRIER[1])
        burn = flat_burn if flat_burn is not None else es.hellfire_aura_burn_per_tick(carrier.damage_per_hit)
        result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, burn_per_second=burn,
                       fight_model=fight_model,
                       constants=dict(constants, imp_health=str(imp.health), imp_damage=str(imp.damage_per_hit)))
        if result["won"] is not True:
            return {"won": False, "lost_on": floor, "left": 0.0, "level": level}
        left = result["health_left"] / result["max_health"]
        banked += kill_share * floor_experience(model, dungeon.subtype, dungeon.floors, floor, dungeon.modifier_score)
    return {"won": True, "lost_on": None, "left": left, "level": level_for(banked, model)}


def test_a_new_character_survives_a_hellfire_aura_on_every_floor_of_every_first_surge_dungeon(
        model, surge_dungeons, constants, class_lines, slots, weapon) -> None:
    """THE GUARD ON THE AURA'S SHARE (`UCataclysmEnemyModifiers::HellfireAuraBurnShareOfWeaponDamage`, 0.09)."""
    from cataclysm_sim import enemy_stats as es

    failed = []
    for dungeon in surge_dungeons:
        result = walk_in_an_aura(dungeon, model=model, lines=class_lines, constants=constants, slots=slots,
                                 weapon=weapon)
        if not result["won"] or result["left"] < LEAST_HEALTH_LEFT:
            failed.append((dungeon.did, dungeon.subtype, dungeon.floors, dungeon.modifier_score, result["lost_on"],
                           round(result["left"], 3)))
    assert not failed, (
        f"{len(failed)} of {len(surge_dungeons)} first-surge Outpost dungeons are lost, or won with under "
        f"{LEAST_HEALTH_LEFT:.0%} health left, standing in an {' '.join(AURA_CARRIER)}'s Hellfire Aura at "
        f"{es.HELLFIRE_AURA_BURN_SHARE_OF_WEAPON_DAMAGE} of its hit a tick. The first ten: {failed[:10]}")


def test_control_the_status_tables_flat_burn_kills_most_of_them(
        model, surge_dungeons, constants, class_lines, slots, weapon) -> None:
    """THE CONTROL: the walk tells a survivable aura from one that is not. At the table's flat 25 a tick, the aura's
    figure until the enemy burn slice, measured 2026-11-19: 41 of the 3,057 dungeons are won with 10% health left."""
    flat = table_burn_per_tick()
    assert flat == 25.0, flat
    passed = sum(1 for dungeon in surge_dungeons
                 if (result := walk_in_an_aura(dungeon, model=model, lines=class_lines, constants=constants,
                                               slots=slots, weapon=weapon, flat_burn=flat))["won"]
                 and result["left"] >= LEAST_HEALTH_LEFT)
    assert passed < len(surge_dungeons) // 2, (
        f"at the table's flat {flat} a tick {passed} of {len(surge_dungeons)} pass, so this walk no longer tells a "
        "survivable aura from one that is not")
