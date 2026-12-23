"""Which gear slots each enchantment rolls on, derived when the tables are generated.

WHY THIS EXISTS. The project owner, 2026-12-17: "it seems like affixes/enchantments should be more specific to gear
slots. To give gearing some more meaning instead of, well I can just put whatever wherever so it doesn't matter."
Until this module, 732 of the 736 enchantment rows carried no `Item.Slot.*` tag (counted on development at
3fbe067b5), and `UCataclysmDropRoll::EnchantmentSuitsSlot` lets a row with none roll on every slot. Here each row is given the slots of the affix that
changes the same thing, so an enchantment rolls where its affix does. `docs/DECISIONS.md`, the 2026-12-17 entry on
slot-specific enchantments, has the rulings and the sources.

THE TAGS ARE DERIVED, NOT AUTHORED. The workbook's Tags cells are left as written, and `generate_datatables.py` appends
the derived `Item.Slot.*` tags to the generated `EnchantmentsPositive.csv` and `EnchantmentsNegative.csv`. A row is
placed by the first rule below that reaches it:

  R1  a skill or aura row (one element, one skill slot, and a weapon tag or `Slot.Aura`): no tag is added, because the
      game already holds it to weapons and rings (`EnchantmentRowWeightOn`, the owner's ruling of 2026-12-03).
  R2  a row whose workbook tags already name `Item.Slot.*` slots keeps them, and nothing is added.
  R2b a row for the movement skill (`Slot.Movement`, and not a movement speed row): MOVEMENT_SKILL.
  R3  its first effect changes a stat some affix has: every slot any affix on that stat rolls on.
  R4  its first effect changes a stat in a family below (STAT_FAMILY).
  R4a it fires on the wearer's block or dodge: BLOCK or EVASION, whatever it does. A judgement, accepted by the
      coordinating session on 2026-12-17: such a row never fires without that defence.
  R4b its first effect is an action with no stat, in ACTION_FAMILY.
  R5  its tags: the first family in TAG_ORDER it carries.

  Then FLOOR_SLOTS adds slots to a few named drawbacks, so every slot holds at least four weight 1 drawbacks, as many
  as a piece holds pairs, except Weapon, which holds three (the coordinating session, 2026-12-17). A benefit is offered
  only while a drawback at or below its weight is left ("A NEGATIVE IS NEVER MILDER THAN THE POSITIVE IT IS PAIRED
  WITH", the owner, 2026-09-07), so a slot with fewer could not offer a fourth weight 1 benefit. Each addition is a
  drawback that hurts what the slot does; only three of the table's eight hurt what a weapon does.

A set row is left alone: a set's pair rolls where its set is offered (ruled 2026-12-17, "sets stay as they are").

A ROW NO RULE PLACES IS REFUSED. Before this module such a row rolled on every slot without anyone deciding it should;
now the generator stops and names it, so a new row is placed on purpose. Pure standard library, like the generator's
own checks.
"""

from __future__ import annotations

import re
from dataclasses import dataclass

#: The eleven gear slots, in the order the derived tags are written. `place_enchantment_slots` refuses to run if the
#: item bases occupy any other set of slots, so a slot added to the design cannot be skipped here in silence.
GEAR_SLOTS = ("Weapon", "Head", "Chest", "Shoulders", "Gloves", "Pants", "Boots", "Belt", "Ring", "Necklace", "Relic")

SLOT_TAG_PREFIX = "Item.Slot."

#: Groups named by what they hold. Each of the first sixteen is the slots of an affix group in `Affixes.csv`; the last
#: four have no affix to copy and are judgements, recorded as such in `docs/DECISIONS.md`.
GROUPS: dict[str, tuple[str, ...]] = {
    "OFFENSE": ("Weapon", "Gloves", "Ring", "Necklace", "Relic"),
    "AILMENT": ("Weapon", "Ring", "Necklace", "Relic"),
    "WEAPON": ("Weapon",),
    "LIFE_ARMOR": ("Head", "Chest", "Shoulders", "Pants", "Boots", "Belt", "Ring"),
    "EVASION": ("Head", "Chest", "Shoulders", "Gloves", "Pants", "Boots", "Ring"),
    "ENERGY_SHIELD": ("Head", "Chest", "Shoulders", "Ring", "Relic"),
    "RESIST": tuple(s for s in GEAR_SLOTS if s != "Weapon"),
    "MANA": ("Head", "Chest", "Belt", "Ring", "Necklace", "Relic"),
    "REGEN": ("Chest", "Boots", "Belt", "Ring", "Necklace"),
    "BLOCK": ("Shoulders", "Belt"),
    "RETALIATION": ("Head", "Shoulders"),
    "MOVE_SPEED": ("Boots",),
    "UTILITY": ("Boots", "Belt", "Ring", "Necklace", "Relic"),
    "CLASS_RESOURCE": ("Necklace", "Relic"),
    "CC_RESIST": ("Boots", "Belt"),
    "DAMAGE_REDUCTION": ("Pants",),
    # Judgements: no affix changes these.
    "SKILL": ("Weapon", "Gloves", "Ring", "Necklace", "Relic"),
    "MOVEMENT_SKILL": ("Boots", "Necklace"),
    "DEFENSE": ("Head", "Chest", "Shoulders", "Pants", "Boots", "Belt"),
    "ANY": GEAR_SLOTS,
}

#: R4: an effect stat no affix has, by family. Matched against the stat name in this order; the first match wins.
STAT_FAMILY: tuple[tuple[str, str], ...] = (
    (r"energy_shield|^shield_recharge|^shield_absorbed", "ENERGY_SHIELD"),
    (r"^ailment_immunity$|^damage_type_immunity_on_hit|^damage_done_to_nearby_allies_taken", "DEFENSE"),
    # Being immune to crowd control rolls where resisting it does, as it did while the row was 100 of that resistance.
    (r"^immune_to_crowd_control$", "CC_RESIST"),
    (r"^cooldown_lengthening$", "UTILITY"),
    (r"^skill_cost_paid_from_health", "MANA"),
    (r"^resistance_|^resistance_cap$", "RESIST"),
    (r"^(bleed|burn|poison|necrosis|madness|cripple|weaken|shred)_chance$|^bleed_on_crit_chance$", "AILMENT"),
    (r"^armor_penetration$|^critical_armor_penetration$|^leech_payout_rate$", "WEAPON"),
    (r"^mana_|_mana_|^mana_on_hit$", "MANA"),
    (r"^class_resource_generation$|^class_points_granted$|^fervour_decay", "CLASS_RESOURCE"),
    (r"^movement_", "MOVEMENT_SKILL"),
    (r"^(damage_taken|damage_over_time_taken|energy_shield_damage_taken|debuff_duration_taken|healing_|overheal_|"
     r"health_reserved|added_health_cost|lethal_hit_reprieve|damage_taken_delayed|hit_taken_cancels|block_damage)",
     "DEFENSE"),
    (r"^(block_negation_chance|spell_absorb|melee_reflect)", "DEFENSE"),
    (r"^retaliation_", "RETALIATION"),
    (r"^(socket_fits_any_gem|socketed_gem_effect|experience_gain)$", "ANY"),
    (r"^(projectile_|strike_|zone_|shape_|skill_|trap_|deployable_|gadget|machine_|ground_|terrain_|time_lock_|"
     r"warhound_|taunt_|minion_|summon_|buried_weapon|flicker_|rack_|snare_|pull_|leap_|cast_delay|blow_delay|"
     r"melee_|can_shotgun|throw_|tyrants_|ultimate_|persistent_area|only_one_persistent|aura_|buff_|debuff_|"
     r"nearby_allies|self_buff|support_buff|suffering_aura|void_aura|damage_types_carried|"
     r"non_critical_damage|max_crit_chance|stagger_|knockdown_|crowd_control_health|dot_|cull_|necrosis_kill|"
     r"burn_passes|bleed_drains|enemies_immune|immune_to_debuffs|damage_type_immunity|cannot_walk|"
     r"debuffed_enemies|aoe_skill_damage|ally_buffs_refused|hit_evasion_suppressed|"
     r"spell_absorbed|minions_|gadgets_)", "SKILL"),
)

#: R4b: an effect row's Action, on a row with no Stat, by what the action does to whom. "By what they hurt" for a
#: drawback: a status put on the wearer is a defence matter, whatever triggers it.
ACTION_FAMILY: dict[str, str] = {
    "enemy_armor_removed": "WEAPON",  # lowering an enemy's armour is penetration, a weapon affix
    "execute_target": "OFFENSE",
    "apply_status_to_self": "DEFENSE",
    "apply_status_to_self_seconds": "DEFENSE",
    "apply_status_to_self_sized": "DEFENSE",
    "nth_hit_taken_damage": "DEFENSE",
    "gadgets_cast_now": "SKILL",
    "trigger_traps_nearby": "SKILL",
    "dot_remaining_nearby": "AILMENT",
    "cooldown_reduce_all": "UTILITY",
    "cooldown_reset_all": "UTILITY",
    "cooldown_use_increased_damage": "OFFENSE",
    "cooldown_use_no_damage": "OFFENSE",
    "cleanse": "DEFENSE",
    "repeat_skill": "SKILL",
    "end_buffs": "SKILL",
}
ACTION_PREFIX: tuple[tuple[str, str], ...] = (("ailment_", "AILMENT"),)

#: R4a: a row that fires on the wearer's own defence.
DEFENCE_TRIGGERS: tuple[tuple[str, str], ...] = (("Trigger.OnBlock", "BLOCK"), ("Trigger.OnDodge", "EVASION"))

#: R5: tag families, the first the row carries wins. `Keyword.Shield` marks energy shield rows in this data.
TAG_ORDER: tuple[tuple[str, str], ...] = (
    ("Stat.Utility.Movespeed", "MOVE_SPEED"),
    ("Slot.Movement", "MOVEMENT_SKILL"),
    ("Stat.Defense.Evasion", "EVASION"), ("Trigger.OnDodge", "EVASION"),
    ("Stat.Defense.EnergyShield", "ENERGY_SHIELD"), ("Keyword.Shield", "ENERGY_SHIELD"),
    ("Stat.Defense.Block", "BLOCK"), ("Trigger.OnBlock", "BLOCK"),
    ("Stat.Defense.Retaliation", "RETALIATION"),
    ("Stat.Defense.Resist", "RESIST"),
    ("Stat.Recovery.Leech", "WEAPON"), ("Stat.Offense.Penetration", "WEAPON"),
    ("Stat.Recovery.Regen", "REGEN"),
    ("Stat.Resource.Mana", "MANA"), ("Stat.Resource.ClassResource", "CLASS_RESOURCE"),
    ("Stat.Defense.Armor", "LIFE_ARMOR"), ("Stat.Defense.Life", "LIFE_ARMOR"), ("Stat.Resource.HP", "LIFE_ARMOR"),
    ("Trigger.LowLife", "LIFE_ARMOR"),
    ("Stat.Defense.Global", "DEFENSE"), ("Stat.Defense.Melee", "DEFENSE"), ("Stat.Defense.Ranged", "DEFENSE"),
    ("Stat.Defense.Spell", "DEFENSE"), ("Type.Heal", "DEFENSE"),
    ("Keyword.DoT", "AILMENT"),
    ("Stat.Offense", "OFFENSE"), ("Trigger.OnCrit", "OFFENSE"), ("Trigger.OnHit", "OFFENSE"),
    ("Trigger.OnKill", "OFFENSE"),
    ("Slot.", "SKILL"), ("Type.", "SKILL"), ("Keyword.", "SKILL"),
    ("Stat.Progression", "ANY"), ("Trigger.Progression", "ANY"),
)

ENCHANTMENT_TABLES = ("EnchantmentsPositive", "EnchantmentsNegative")

#: Slots added to a weight 1 drawback after its rule places it, so every slot holds four and Weapon three (see the
#: module's docstring).
#: "Your maximum mana is reduced to zero" stops Heavy, Special, Support, Ultimate and movement skills, which all cost
#: mana, so it hurts attacking: Weapon and Gloves.
FLOOR_SLOTS: dict[str, tuple[str, ...]] = {
    "Negative_Your_maximum_mana_is_reduced_to_zero": ("Weapon", "Gloves"),
}


@dataclass(frozen=True)
class Placement:
    """Where one row rolls, and why. `slots` is empty for a row this module leaves alone (`add` False)."""

    slots: tuple[str, ...]
    rule: str
    add: bool


def tags_of(row: dict) -> list[str]:
    return [t.strip() for t in row.get("Tags", "").split(",") if t.strip()]


def scope_of(tags: list[str]) -> str:
    """`UCataclysmDropRoll::EnchantmentScopeOf`: "skill", "aura" or "generic". `Item.Slot.` never counts as a skill
    slot, because it starts with "Item."."""
    weapons = [t for t in tags if t.startswith("Item.Weapon.")]
    elements = [t for t in tags if t.startswith("Element.")]
    slots = [t for t in tags if t.startswith("Slot.")]
    if len(elements) != 1 or len(slots) != 1:
        return "generic"
    aura = slots[0].lower() == "slot.aura"
    if len(weapons) == 1 and not aura:
        return "skill"
    if not weapons and aura:
        return "aura"
    return "generic"


def is_set_row(row: dict) -> bool:
    return str(row.get("SetId", "")).strip() not in ("", "0")


def _group(name: str, rule: str) -> Placement:
    return Placement(GROUPS[name], f"{rule}: {name}", True)


def place(row: dict, effects: list[dict], stat_slots: dict[str, set[str]]) -> Placement | None:
    """The placement of one enchantment row, or None when no rule reaches it.

    `effects` are the row's `EnchantmentEffects` rows in table order; `stat_slots` maps an affix stat to every slot
    any affix on it rolls on.
    """
    tags = tags_of(row)
    if is_set_row(row):
        return Placement((), "a set row: its pair rolls where its set is offered", False)
    scope = scope_of(tags)
    if scope != "generic":
        return Placement((), f"R1 a {scope} row: the game holds it to weapons and rings", False)
    own = [t[len(SLOT_TAG_PREFIX):] for t in tags if t.startswith(SLOT_TAG_PREFIX)]
    if own:
        return Placement(tuple(own), "R2 keeps the slot tags the workbook gives it", False)
    if "Slot.Movement" in tags and "Stat.Utility.Movespeed" not in tags:
        return _group("MOVEMENT_SKILL", "R2b a movement skill row")

    with_stat = [e for e in effects if e.get("Stat")]
    if with_stat:
        stat = with_stat[0]["Stat"]
        if stat in stat_slots:
            slots = tuple(s for s in GEAR_SLOTS if s in stat_slots[stat])
            return Placement(slots, f"R3 changes {stat}, which an affix has", True)
        for pattern, group in STAT_FAMILY:
            if re.search(pattern, stat):
                return _group(group, f"R4 changes {stat}")

    for trigger, group in DEFENCE_TRIGGERS:
        if trigger in tags:
            return _group(group, f"R4a fires on {trigger}")

    action = next((e["Action"] for e in effects if e.get("Action") and not e.get("Stat")), "")
    group = ACTION_FAMILY.get(action) or next((g for p, g in ACTION_PREFIX if action.startswith(p)), None)
    if group:
        return _group(group, f"R4b action {action}")

    for prefix, group in TAG_ORDER:
        hit = next((t for t in tags if t.startswith(prefix)), None)
        if hit:
            return _group(group, f"R5 tag {hit}")
    return None


def placements(tables: dict[str, list[dict]]) -> dict[tuple[str, str], Placement | None]:
    """Every enchantment row's placement, keyed (table, row name). Reads the tables and changes nothing."""
    stat_slots: dict[str, set[str]] = {}
    for affix in tables.get("Affixes") or []:
        if affix.get("Stat"):
            stat_slots.setdefault(affix["Stat"], set()).update(
                s.strip() for s in affix.get("AllowedSlots", "").split(",") if s.strip())
    effects: dict[str, list[dict]] = {}
    for effect in tables.get("EnchantmentEffects") or []:
        effects.setdefault(effect["Enchantment"], []).append(effect)
    return {(table, row["Name"]): with_floor_slots(row["Name"], place(row, effects.get(row["Name"], []), stat_slots))
            for table in ENCHANTMENT_TABLES for row in tables.get(table) or []}


def with_floor_slots(name: str, placement: Placement | None) -> Placement | None:
    """`placement` with the slots FLOOR_SLOTS adds to `name`, in GEAR_SLOTS order. Unchanged for a row no rule places
    with derived tags. `tools/tests/test_enchantment_slots.py` checks every name is a weight 1 drawback that holds its
    added slots, and `tools/tests/test_enchantment_weight_row_counts.py` that every slot holds four, and Weapon three."""
    extra = FLOOR_SLOTS.get(name)
    if not extra or placement is None or not placement.add:
        return placement
    slots = tuple(s for s in GEAR_SLOTS if s in placement.slots or s in extra)
    return Placement(slots, f"{placement.rule}; and {', '.join(extra)} for the weight 1 drawback floor",
                     True)


def place_enchantment_slots(tables: dict[str, list[dict]]) -> list[str]:
    """Append each placed row's `Item.Slot.*` tags, and return a problem for every row no rule places.

    Changes the two enchantment tables in place. Returns problems rather than raising, so the generator reports them
    with its other checks and writes nothing.
    """
    bases = tables.get("ItemBases") or []
    occupied = {row["Slot"] for row in bases}
    if occupied and occupied != set(GEAR_SLOTS):
        return [f"enchantment slots: the item bases occupy {sorted(occupied)}, and tools/enchantment_slots.py places "
                f"rows on {sorted(GEAR_SLOTS)}. Add the new slot to GEAR_SLOTS and to the groups it belongs in."]

    placed = placements(tables)
    problems = []
    for table in ENCHANTMENT_TABLES:
        for row in tables.get(table) or []:
            placement = placed[(table, row["Name"])]
            if placement is None:
                problems.append(
                    f"{table}/{row['Name']}: no slot rule places this enchantment, so it would roll on every gear "
                    f"slot. Give it a tag or an effect tools/enchantment_slots.py reads, or an Item.Slot tag of its "
                    f"own in the workbook.")
                continue
            if placement.add:
                row["Tags"] = ", ".join(tags_of(row) + [SLOT_TAG_PREFIX + s for s in placement.slots])
    return problems
