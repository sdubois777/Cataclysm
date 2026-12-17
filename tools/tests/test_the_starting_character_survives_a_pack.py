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

WHAT IS MEASURED. Ten Imps against one character, both dealing damage until one
side is gone, at difficulty tier 1. Modelled as a fight rather than compared as
two rates, because incoming damage falls as Imps die -- a rate comparison says
the character loses when they may out-kill the pack.

WHAT IS DELIBERATELY PESSIMISTIC, so that passing means something:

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
CORRECTIONS = ("hold", "area", "rows", "aura", "crit", "evasion", "potion", "kinds")
#: A QUESTION THE CORRECTED FIGHT RAISED, NOT YET RULED (2026-12-16), so in no named model: "ultimate-spent" starts the
#: fight with the Ultimate's cooldown running, as if it were used on an earlier pack of the floor. A walk fights one
#: pack a floor from full mana with every skill ready, and with "area" an Ultimate ready at every pack wins most fights
#: before the Imps swing twice.
OPEN_QUESTIONS = ("ultimate-spent",)
#: The fight every figure was tuned under until 2026-12-16: every skill in parallel with the basic swings, each striking
#: one Imp, on the slots' generic figures. KEPT AS THE GUARDS' FIGHT until the game's tier 1 damage figures are re-set
#: against the corrected one, in a pull request of its own that changes the C++ constants (the coordinating session,
#: 2026-12-16): the guards hold the game's figures, and the game's figures were set under this model.
PARALLEL_MODEL = frozenset()
#: Every correction.
CORRECTED_MODEL = frozenset(CORRECTIONS)
#: The corrected fight with no potion, for a player who cannot lean on one (hardcore).
CORRECTED_WITHOUT_POTION = CORRECTED_MODEL - {"potion"}
#: The corrected fight against ten Common Imps, as it was measured before "kinds" (2026-12-16).
CORRECTED_AGAINST_IMPS = CORRECTED_MODEL - {"kinds"}
#: The fights `sim/analyse_opening.py` and `sim/analyse_enemy_burn_and_thorns.py` can be told to run, by name.
NAMED_MODELS = {"parallel": PARALLEL_MODEL, "corrected": CORRECTED_MODEL,
                "corrected-without-potion": CORRECTED_WITHOUT_POTION,
                "corrected-against-imps": CORRECTED_AGAINST_IMPS}
#: The fight `fight` runs when it is not told: read when it is called, so a script may set it.
FIGHT_MODEL = PARALLEL_MODEL
#: The share of health below which the corrected fight drinks its potion. A judgement (2026-12-16): a player drinks when
#: half their health is gone, and the game decides nothing here.
POTION_BELOW_SHARE = 0.5

#: WHERE THE GAME LISTS THE GROUPS A FLOOR PLACES: `FCataclysmFloorPopulator::PackKinds`, each a kind, how many of it
#: stand together and its weight, and `PackKindsFor`, which gives a Death dungeon a Wraith where the others have a
#: Hellhound and a War dungeon none of them, since War places squads.
FLOOR_POPULATION = SOURCE / "Dungeon" / "CataclysmFloorPopulation.cpp"
#: WHAT A WAR DUNGEON'S FLOOR FIGHTS UNDER "kinds" UNTIL WAR'S SQUADS ARE MODELLED (step A3 of the coordinating
#: session's plan, 2026-12-16): the Demonic groups, which is also what the game places for a dungeon sent by no
#: Cataclysm. A stand-in, and the measurement says so.
WAR_STAND_IN = "Demonic"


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
    "Gear upgrade level multiplies an implicit exactly as it multiplies an
    affix, so the values below are the fully upgraded ones."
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
    gives every Cataclysm but Death and War; "Death" holds it with Death's one swap; "War" holds `WAR_STAND_IN`'s."""
    text = FLOOR_POPULATION.read_text(encoding="utf-8")
    body = re.search(r"FCataclysmFloorPopulator::PackKinds\(\)\s*\{(.*?)\n\}", text, re.S)
    if body is None:
        raise ValueError(f"FCataclysmFloorPopulator::PackKinds was not found in {FLOOR_POPULATION}")
    kinds = [(creature_name(name), int(count), float(weight)) for name, count, weight in re.findall(
        r"\{\s*ECataclysmDungeonCreature::(\w+),\s*(\d+),\s*([\d.]+)f\s*\}", body.group(1))]
    swap = re.search(r"Kind\.Creature == ECataclysmDungeonCreature::(\w+)\)\s*\{\s*"
                     r"Kind\.Creature = ECataclysmDungeonCreature::(\w+);", text)
    if not kinds or swap is None:
        raise ValueError(f"the floor's groups or Death's swap could not be read from {FLOOR_POPULATION}")
    was, now = creature_name(swap.group(1)), creature_name(swap.group(2))
    death = [(now if name == was else name, count, weight) for name, count, weight in kinds]
    return {"Demonic": kinds, "Death": death, "War": kinds if WAR_STAND_IN == "Demonic" else death}


def rarity_draw() -> list[tuple[str, float]]:
    """The rarities a creature a floor places may draw, with their spawn weights (`game/Data/EnemyRarities.csv`, read
    by the simulation): every rung whose weight is above nought, which leaves the boss rungs out, as
    `UCataclysmEnemyRarity::RollRarityStep` does."""
    from cataclysm_sim import enemy_stats as es

    return [(rarity, es.spawn_weight(rarity)) for rarity in es.RARITY_ORDER if es.spawn_weight(rarity) > 0.0]


def draw_pack(key: str, cataclysm: str, *, floors: int, floor: int, dungeon_type: str = "Basic",
              subtype: str = "None", modifier_score: float = 0.0, ring: str = "Outpost", tier: int = 1,
              first_tier_scale: float | None = None) -> list[dict]:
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
    every one of them stands in contact, the Sentinel too."""
    from cataclysm_sim import damage as dm
    from cataclysm_sim import enemy_stats as es

    rng = random.Random(key)
    groups = read_pack_kinds()[cataclysm if cataclysm in ("Death", "War") else "Demonic"]
    kind, count, _ = rng.choices(groups, weights=[weight for _, _, weight in groups])[0]
    rarities = rarity_draw()
    pack = []
    for _ in range(count):
        rarity = rng.choices([name for name, _ in rarities], weights=[weight for _, weight in rarities])[0]
        stats = es.strength_on_floor(rarity, tier, dungeon_type, subtype, floors, floor, modifier_score, kind=kind,
                                     ring=ring)
        damage = stats.damage_per_hit
        if first_tier_scale is not None:
            damage = damage / es.damage_scale(tier, ring) * first_tier_scale
        resisted = dm.effective_resistance(stats.archetype.resistance, 0.0)
        pack.append({
            "kind": kind, "rarity": rarity, "health": stats.health, "shield": stats.energy_shield,
            "damage": damage, "interval": stats.attack_interval,
            "crit": 1.0 + stats.crit_chance / 100.0 * (stats.crit_multiplier / 100.0 - 1.0),
            "evasion": stats.archetype.evasion, "body": stats.archetype.body_radius,
            "mitigation": (1.0 - dm.armor_reduction(stats.armor, tier) / 100.0) * (1.0 - resisted / 100.0),
        })
    return pack


def imp_pack(constants, rules) -> list[dict]:
    """The pack a fight is against when it is given none: `imp_count` Common Imps of `imp_health` striking for
    `imp_damage` every `imp_interval`, with no armour, no energy shield and no critical strikes, evading as the Imp's
    row states when the fight models evasion. The fight every caller had before "kinds"."""
    imp = {"kind": "Imp", "rarity": "Common", "health": float(constants["imp_health"]), "shield": 0.0,
           "damage": float(constants["imp_damage"]), "interval": float(constants["imp_interval"]), "crit": 1.0,
           "evasion": read_imp_evasion() if "evasion" in rules else 0.0, "mitigation": 1.0,
           "body": float(constants["imp_body_radius_cm"]) / 100.0}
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
          gear: tuple[float, float] | None = None) -> dict:
    """A pack against one character, ten Imps when no `pack` is given. Returns who won, how long it took and the
    lowest share of health the character fell to (`lowest`).

    `pack` IS THE CREATURES, as `draw_pack` and `imp_pack` build them: each with its own health, energy shield, damage,
    attack interval, critical strikes, evasion, body and the share of the character's blows its defences let through.
    Each swings on its own clock from the fight's start, and one killed in a step does not swing in it.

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
    unknown = set(rules) - set(CORRECTIONS) - set(OPEN_QUESTIONS)
    if unknown:
        raise ValueError(f"unknown corrections {sorted(unknown)}; the known ones are {CORRECTIONS + OPEN_QUESTIONS}")

    def line(name: str) -> float:
        return stat(lines, constants, class_name, name, level)

    skills = slots_at_level(skills_for_the_fight(slots, constants, weapon, rules), lines, constants, level)
    weapon = weapon_against_health(weapon, constants)

    health_gear, damage_gear = gear if gear is not None else (1.0, 1.0)
    max_health, max_shield = line("max_health") * health_gear, line("max_energy_shield")
    max_mana = line("max_mana")
    health, shield, mana = max_health, max_shield, max_mana
    leech = line("life_leech") / 100.0
    through = share_of_a_hit_taken(lines, constants, class_name, level, tier)

    foes = [dict(foe, since=0.0) for foe in (imp_pack(constants, rules) if pack is None else pack)]
    ranks = imp_ranks(constants, len(foes), foes[0]["body"]) if "area" in rules and foes else []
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
    swing_gap = 1.0 / weapon["speed"]
    tick = burn_per_second * share_of_a_tick_taken(lines, constants, class_name, level)

    def strike(amount: float, slot: str = "Basic", targets: int = 1, area: bool = False) -> None:
        nonlocal health
        struck = 0
        for foe in foes:
            if struck >= targets:
                return
            remaining = foe["health"]
            if remaining > 0.0:
                hit = amount * foe["mitigation"]
                if not area:
                    hit *= 1.0 - foe["evasion"] / 100.0
                if foe["shield"] > 0.0:
                    taken = min(foe["shield"], hit / bonus)
                    foe["shield"] -= taken
                    hit = (hit / bonus - taken) * bonus
                if dealt is not None:
                    dealt[slot] = dealt.get(slot, 0.0) + min(remaining, hit)
                if counted is not None:
                    counted[slot] = counted.get(slot, 0) + 1
                foe["health"] = max(0.0, remaining - hit)
                health = min(max_health, health + hit * leech)
                struck += 1

    def blow(slot: str, percent: float) -> None:
        spec = skills[slot]
        amount = weapon["damage"] * percent * crit * damage_gear
        if slot != "Basic":
            amount *= (slot_factor or {}).get(slot, 1.0)
        alive_now = sum(1 for foe in foes if foe["health"] > 0.0)
        targets = imps_reached(alive_now, spec["shape"], ranks, body) if "area" in rules else 1
        strike(amount, slot, targets, spec["area_damage"])

    while elapsed < FIGHT_LIMIT_SECONDS:
        living = [foe for foe in foes if foe["health"] > 0.0]
        alive = len(living)
        if alive == 0:
            return {"won": True, "seconds": round(elapsed, 2),
                    "health_left": round(health, 1), "max_health": max_health, "lowest": lowest}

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

        # EVERY CREATURE STANDING AT THE STEP'S START SWINGS ON ITS OWN CLOCK, so one killed in this step still swings.
        incoming = 0.0
        swung = 0
        for foe in living:
            foe["since"] += STEP_SECONDS
            if foe["since"] >= foe["interval"]:
                foe["since"] -= foe["interval"]
                incoming += foe["damage"] * foe["crit"]
                swung += 1
        if swung:
            # ONE PRODUCT FOR A PACK THAT IS ALL ONE CREATURE, so ten Imps take the arithmetic they took before "kinds".
            same = all(foe["damage"] * foe["crit"] == living[0]["damage"] * living[0]["crit"] for foe in living)
            incoming = (swung * living[0]["damage"] * living[0]["crit"] if same else incoming) * through
            absorbed = min(shield, incoming)
            shield -= absorbed
            health -= incoming - absorbed

        if tick > 0.0:
            since_tick += STEP_SECONDS
            if since_tick >= 1.0:
                since_tick -= 1.0
                absorbed = min(shield, tick)
                shield -= absorbed
                health -= tick - absorbed

        health = min(max_health, health + line("health_regen") * STEP_SECONDS)
        shield = min(max_shield, shield + line("energy_shield_regen") * STEP_SECONDS)
        mana = min(max_mana, mana + line("mana_regen") * STEP_SECONDS)

        # ONE POTION A FIGHT, drunk below `POTION_BELOW_SHARE` of health: `UCataclysmPotions` heals its share of maximum
        # health spread over its seconds.
        if "potion" in rules and not drunk and 0.0 < health < POTION_BELOW_SHARE * max_health:
            drunk = True
            potion_left = float(constants["potion_heal_share"]) * max_health
            potion_rate = potion_left / float(constants["potion_heal_seconds"])
        if potion_left > 0.0 and health > 0.0:
            gained = min(potion_left, potion_rate * STEP_SECONDS)
            potion_left -= gained
            health = min(max_health, health + gained)

        lowest = min(lowest, max(0.0, health) / max_health)
        if health <= 0.0:
            return {"won": False, "seconds": round(elapsed, 2),
                    "imps_left": alive, "max_health": max_health, "lowest": 0.0}
        elapsed += STEP_SECONDS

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
    """The corrected fight reads Greataxe and Demonic's rows: Molten Cleave states 186% at 1.8 swings, its hits are
    area damage and Emberhurl's, a projectile's, are not."""
    skills = read_starting_skills(constants)
    assert skills["Heavy"]["skill"] == "Molten Cleave"
    assert skills["Heavy"]["damage"] == pytest.approx(1.86) and skills["Heavy"]["use_time"] == pytest.approx(1.8)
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
    pack = a_long_fight(constants, imp_count=10, imp_health=float(constants["imp_health"]) * 6.0,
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
    and War's the stand-in until its squads are modelled."""
    from cataclysm_sim import enemy_stats as es

    groups = read_pack_kinds()
    demonic = {name: count for name, count, _ in groups["Demonic"]}
    assert demonic["Imp"] == int(constants["imp_count"]) and len(demonic) == len(groups["Demonic"]) >= 5
    assert all(weight > 0.0 for _, _, weight in groups["Demonic"])
    for name in demonic:
        es.archetype(name)
    death = {name: count for name, count, _ in groups["Death"]}
    assert set(death) - set(demonic) == {"Wraith"} and set(demonic) - set(death) == {"Hellhound"}
    assert death["Wraith"] == demonic["Hellhound"]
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
    return paid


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


def walk(dungeon, *, model, lines, constants, slots, weapon, kill_share=KILL_SHARE, first_tier_scale=None,
         dungeon_type="Basic", ring="Outpost", banked=0.0, fight_model=None, gear=None,
         sender_weights: dict[str, float] | None = None) -> dict:
    """A character through one dungeon, floor by floor: it fights the floor's pack at the level it held when the floor
    began, then banks `kill_share` of the floor's experience. A new character by default: an Outpost's Basic dungeon
    and nothing banked; a campaign's clear passes its own type, ring and the experience banked before it.
    `first_tier_scale` replaces tier 1's damage scale on that ring when given, for the controls. Returns whether every
    floor was won, the first floor lost, the share of health left on the last floor, the level at the end, and each
    floor's lowest share of health with the level it was fought at (`lows`).

    UNDER "kinds" each floor fights the group `draw_pack` draws for it, from the groups of the Cataclysm that sent the
    dungeon (`source`, which the simulation draws as the game does: one of the run's living Cataclysms, evenly,
    `UCataclysmEmpireRun`), seeded by the dungeon's `pack_key`. `sender_weights`, when given, draws the sender instead,
    at those weights, for a sensitivity measurement. Otherwise each floor fights ten Common Imps. `gear` passes to
    `fight`."""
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
    for floor in range(1, dungeon.floors + 1):
        level = level_for(banked, model)
        if "kinds" in rules:
            pack = draw_pack(f"{key}/{floor}", sender, floors=dungeon.floors, floor=floor, dungeon_type=dungeon_type,
                             subtype=dungeon.subtype, modifier_score=dungeon.modifier_score, ring=ring,
                             first_tier_scale=first_tier_scale)
            result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, fight_model=rules,
                           constants=constants, pack=pack, gear=gear)
        else:
            imp = es.strength_on_floor("Common", 1, dungeon_type, dungeon.subtype, dungeon.floors, floor,
                                       dungeon.modifier_score, kind="Imp", ring=ring)
            damage = imp.damage_per_hit
            if first_tier_scale is not None:
                damage = damage / es.damage_scale(1, ring) * first_tier_scale
            result = fight(class_name, level=level, lines=lines, slots=slots, weapon=weapon, fight_model=fight_model,
                           constants=dict(constants, imp_health=str(imp.health), imp_damage=str(damage)), gear=gear)
        lows.append((level, result["lowest"]))
        if result["won"] is not True:
            return {"won": False, "lost_on": floor, "left": 0.0, "level": level, "lows": lows}
        left = result["health_left"] / result["max_health"]
        banked += kill_share * floor_experience(model, dungeon.subtype, dungeon.floors, floor,
                                                dungeon.modifier_score, dungeon_type)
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


def test_a_new_character_gains_at_least_three_levels_over_a_first_dungeon_of_seven_or_eight_floors(
        model, surge_dungeons) -> None:
    """ISSUE #2749, B4: "a new character gains at least three levels (level 1 to level 4 or higher) over a first
    dungeon of the typical Outpost depth, 7 or 8 floors" -- the coordinating session's reading of the owner's
    "several", a judgement -- at the kill share the opening's cost was fitted at. From the experience alone, so a
    changed damage scale cannot fail it; the guard above is the fight's."""
    typical = [dungeon for dungeon in surge_dungeons if dungeon.floors in (7, 8)]
    # MORE THAN 400 SINCE WAR LEFT THE BUILT CATACLYSMS (2026-11-26), FROM 500: the first surges now come from Demonic
    # and Death alone, and the same campaigns give 445 dungeons of 7 or 8 floors. A floor on the sample's size, so the
    # assertion below is about enough dungeons to mean something; it says nothing about the levels.
    assert len(typical) > 400, f"only {len(typical)} first-surge Outpost dungeons of 7 or 8 floors"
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
    banked when it entered."""

    def __init__(self, policy, seed, dungeon, banked, standing_on=None, is_rift=False):
        self.policy, self.seed = policy, seed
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
                clear = Clear(name, seed, dungeon, banked, standing_on, rift)
                out.append(clear)
                banked += kill_share * sum(
                    floor_experience(model, clear.subtype, clear.floors, floor, clear.modifier_score,
                                     clear.dungeon_type, tier) for floor in range(1, clear.floors + 1))
                clear.banked_after = banked
    return out


def walk_clear(clear, *, model, lines, constants, slots, weapon, first_tier_scale=None, fight_model=None,
               gear=None, sender_weights=None) -> dict:
    """A campaign's clear walked again from the experience banked when it was entered, on its own ring."""
    return walk(clear, model=model, lines=lines, constants=constants, slots=slots, weapon=weapon,
                first_tier_scale=first_tier_scale, dungeon_type=clear.dungeon_type, ring=clear.ring,
                banked=clear.banked, fight_model=fight_model, gear=gear, sender_weights=sender_weights)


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
    # A RIFT IS LEFT OUT, since issue #51 slice B2: the owner made it harder on purpose ("Keep it spicy", eight dungeon
    # modifiers, "(b) 8 modifiers only (Recommended)"), so a ring's figure is not fitted to it, or every ordinary dungeon
    # on the ring would be made easier to make it survivable. With the model's Rifts on, 4 of these campaigns' Bulwark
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
    alone: four floors, Elite, as the owner ruled."""
    rifts = [c for c in clears if c.is_rift]
    inner = [c for c in rifts if c.ring in ("Bulwark", "Sanctuary")]
    assert inner, "no campaign cleared a Rift on a Bulwark or a Sanctuary, so the guard leaves out nothing there"
    assert all((c.dungeon_type, c.subtype, c.floors) == ("Quest", "Elite", 4) for c in rifts), (
        "a clear marked as a Rift is not a four-floor Elite Quest dungeon")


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
