"""Write batch 2 of the data-only skill enchantments of 2026-12-09 into the design workbook.

    python tools/apply_skill_enchantments_batch2_2026_12_09.py
    python tools/apply_skill_enchantments_batch2_2026_12_09.py --check

BATCH 2 OF THE DATA-ONLY SKILL ENCHANTMENTS, issue #2882: sixteen proposals from the design pool in
`docs/Skill_Enchantments.md` marked "EXISTS (data rows only)", from all three Cataclysms, each read against the code that
would read it and approved by the coordinating session on 2026-12-09. Every sentence is the pool's own except Mercy
Stroke's, which names the two rarities an execute refuses. Each is one new benefit on the Enchantments sheet and one or
more rows on the Enchantment Effects sheet, written as `tools/apply_war_skill_enchantments_batch1_2026_12_09.py` writes
War's batch 1, with the same helpers.

LEFT OUT, the coordinating session's ruling of 2026-12-09: Bladestorm's critical strikes removing all armour
(WAR-SW-U-5). Bladestorm already removes 20% a strike up to 100%, so the row would only reach that sooner.

EVERY SCOPE NAMES ONE SKILL: "Item.Weapon.<Type>, Element.<Cataclysm>, Slot.<Slot>", which
`tools/tests/test_weapon_skill_tags_name_one_skill.py` holds to exactly one skill each. Conflagration is an aura of
every weapon, so its scope is "Element.Demonic, Slot.Aura", as its burn-count row's is.

THE FIRST ENCHANTMENTS THAT ADD TO AN AILMENT CHANCE. Seven of the sixteen are flat rows on `cripple_chance`,
`madness_chance`, `shred_chance`, `weaken_chance`, `bleed_chance`, `necrosis_chance` and `poison_chance`. Passive rows
have always added to them; an enchantment had only removed one (`Negative_Can_t_inflict_bleeding`). The chance is asked
per skill (`UCataclysmAilments`, `StatForSkill` with the blow's tags), and a total above 100 becomes the ailment's
strength (`UCataclysmAilments::Application`: chance `Min(Total, 100)`, magnitude `Max(1, Total / 100)`), which is what
Impaler's "+200% ... twice its strength or more" states.

TRIGGER COOLDOWNS. An action row on `hit_dealt` or `critical_strike` with the cell empty waits 0.25 seconds across every
target (`DEFAULT_TRIGGER_COOLDOWN` in `tools/generate_datatables.py`). Pyroclasm's stagger, Nightshade's and Severing
Rush's Fervour state 0, because each strikes several enemies at once and the sentence speaks of each. Coffin Nail's
Fervour states 0 too: with Coffin Nail's pierce enchantment one bolt can land several critical strikes inside a quarter
second, and each gives its Fervour. Mercy Stroke's execute keeps the cell empty, which for `execute_target` means no
wait (`generate_datatables.py`, the execute exception).

ACTION THRESHOLDS DO NOT ROLL. Searing Hook's 35% and Mercy Stroke's 20% are written as one figure each: an action row's
Condition Value is copied as written (`UCataclysmItemModifiers`, the action branch).

IDEMPOTENT AND REFUSING, as the earlier scripts are: a cell already holding the new value is left alone, an empty one
is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and
plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would be
written. It changes no existing row.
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


def _scope(weapon: str, element: str, slot: str) -> str:
    return f"Item.Weapon.{weapon}, Element.{element}, Slot.{slot}"


CONFLAGRATION = "Element.Demonic, Slot.Aura"
SEARING_HOOK = _scope("Fist", "Demonic", "Heavy")
PYROCLASM = _scope("Greataxe", "Demonic", "Ultimate")
THE_WHOLE_WEIGHT = _scope("Greatsword", "Demonic", "Ultimate")
IMPALE = _scope("Spear", "Demonic", "Heavy")
QUENCH = _scope("Sword", "Demonic", "Heavy")
MALEFICE = _scope("Wand", "Demonic", "Heavy")
SEARING_LASH = _scope("Whip", "Demonic", "Heavy")
IMPALER = _scope("Spear", "War", "Heavy")
COFFIN_NAIL = _scope("Crossbow", "Death", "Heavy")
NONE_SPARED = _scope("Crossbow", "Death", "Ultimate")
GRAVETOUCH = _scope("Fist", "Death", "Heavy")
NIGHTSHADE = _scope("Fist", "Death", "Special")
SEVERING_RUSH = _scope("Fist", "Death", "Movement")
QUIETUS = _scope("Fist", "Death", "Ultimate")
MERCY_STROKE = _scope("Sword", "Death", "Heavy")


def _flat(stat: str, low: float, high: float | None = None) -> tuple[tuple[str, object], ...]:
    return (("Stat", stat), ("Value Kind", "flat"), ("Value Low", low), ("Value High", low if high is None else high))


def _less_damage(percent: float) -> tuple[tuple[tuple[str, object], ...], ...]:
    return tuple((("Stat", stat), ("Value Kind", "more"), ("Value Low", -percent), ("Value High", -percent))
                 for stat in ("attack_damage", "spell_damage"))


def _action(action: str, event: str, low: float, high: float | None = None,
            **more: object) -> tuple[tuple[str, object], ...]:
    cells: list[tuple[str, object]] = [("Value Low", low), ("Value High", low if high is None else high),
                                       ("Action", action), ("Action Event", event)]
    names = {"trigger_cooldown": "Trigger Cooldown", "ailment": "Ailment", "condition": "Condition",
             "condition_value": "Condition Value", "fraction_of": "Fraction Of"}
    cells.extend((names[name], value) for name, value in more.items())
    return tuple(cells)


SKILL_ENCHANTMENTS = (
    # The aura's pulse is a real blow through `HitTargets`, so the chance is asked with the aura's tags.
    SkillEnchantment(
        "DEM-ALL-A-6", "Your Conflagration has 100% Cripple chance against every enemy it burns", 3, CONFLAGRATION,
        (_flat("cripple_chance", 100),)),
    # `use_hits_all_nearby` strikes every enemy within a fixed 3 m (`UseHitsAllMetres`) with the skill's own blow, so
    # each takes Searing Hook's knockback. The threshold is fixed, as every action row's is.
    SkillEnchantment(
        "DEM-FST-H-5", "While you are below 35% health, Searing Hook strikes every enemy within 3 meters and knocks "
        "each one back", 2, SEARING_HOOK,
        (_action("use_hits_all_nearby", "skill_use", 100, condition="health_below", condition_value=35),)),
    # A stagger is the marker every other row reads ("hitting a staggered enemy ..."); it does not interrupt. Kept as
    # worded by the coordinating session's ruling of 2026-12-09. NO WAIT: each spin tick strikes every enemy around.
    SkillEnchantment(
        "DEM-GAX-U-7", "Pyroclasm's hits have a 15%-25% chance to stagger", 4, PYROCLASM,
        (_action("apply_status", "hit_dealt", 15, 25, ailment="Stagger", trigger_cooldown=0),)),
    # Any least arc lifts the strike's target limit.
    SkillEnchantment(
        "DEM-GS-U-5", "The Whole Weight strikes a full circle", 3, THE_WHOLE_WEIGHT,
        (_flat("strike_arc_at_least_degrees", 360),)),
    SkillEnchantment(
        "DEM-SPR-H-5", "Impale has a 25%-40% chance to lay Madness on its target: held in place, it attacks whatever "
        "stands beside it", 3, IMPALE,
        (_flat("madness_chance", 25, 40),)),
    # Quench is a melee skill, so `melee_arc_full_circle` turns its swing all round. Its repeat row ("Quench cuts
    # twice") repeats the whole skill, which then also swings all round.
    SkillEnchantment(
        "DEM-SW-H-5", "Quench cuts a full circle around you, but deals 20% less damage", 4, QUENCH,
        (_flat("melee_arc_full_circle", 1), *_less_damage(20))),
    # Shred is rolled when the bolt lands, before the curses are copied, and it is a debuff the copy takes.
    SkillEnchantment(
        "DEM-WND-H-3", "Malefice has 100% Shred chance, so it always has a curse to copy", 3, MALEFICE,
        (_flat("shred_chance", 100),)),
    SkillEnchantment(
        "DEM-WHP-H-6", "Searing Lash has 100% Weaken chance", 4, SEARING_LASH,
        (_flat("weaken_chance", 100),)),
    # The spike trap's eruption is the player's own blow with Impaler's tags (a skill trap casts the row's skill).
    # Impaler states no bleed of its own, so the total is 200 or more, a magnitude of 2 or more.
    SkillEnchantment(
        "WAR-SPR-H-7", "Your Impaler has +200% bleed chance, so its bleed lands at twice its strength or more", 4,
        IMPALER,
        (_flat("bleed_chance", 200),)),
    # "points" pays the value itself, on the class resource only. No wait: with the pierce enchantment one bolt can
    # strike critically several times inside a quarter second.
    SkillEnchantment(
        "DTH-XB-H-7", "Your Coffin Nail's critical strikes give you 2-3 Fervour", 4, COFFIN_NAIL,
        (_action("class_resource", "critical_strike", 2, 3, fraction_of="points", trigger_cooldown=0),)),
    SkillEnchantment(
        "DTH-XB-U-6", "Every bolt of None Spared has 100% Necrosis chance", 4, NONE_SPARED,
        (_flat("necrosis_chance", 100),)),
    # Gravetouch's own ailment is Bleed; Necrosis is rolled beside it, so "also".
    SkillEnchantment(
        "DTH-FST-H-6", "Gravetouch also has 100% Necrosis chance", 4, GRAVETOUCH,
        (_flat("necrosis_chance", 100),)),
    SkillEnchantment(
        "DTH-FST-S-7", "Every enemy Nightshade strikes gives you 1 Fervour", 4, NIGHTSHADE,
        (_action("class_resource", "hit_dealt", 1, fraction_of="points", trigger_cooldown=0),)),
    SkillEnchantment(
        "DTH-FST-M-7", "Every enemy Severing Rush passes through gives you 1 Fervour", 4, SEVERING_RUSH,
        (_action("class_resource", "hit_dealt", 1, fraction_of="points", trigger_cooldown=0),)),
    # QUIETUS CASHES THEM IN AT ONCE: its cash-in runs after its blow in the same swing, so the three ailments the
    # blow lays deal all they had and end; none stays on the target. Kept by the coordinating session, 2026-12-09.
    SkillEnchantment(
        "DTH-FST-U-5", "Quietus has 100% Poison, Bleed and Necrosis chance", 3, QUIETUS,
        (_flat("poison_chance", 100), _flat("bleed_chance", 100), _flat("necrosis_chance", 100))),
    # `CanBeExecuted` refuses the Boss and Cataclysm Boss rarities (`IsBoss`, rung 4 and above), and so every floor's
    # Gatekeeper, which stands at the Boss rung. It also refuses a creature that cannot be hurt at that moment, which
    # Mercy Stroke's own hit does nothing to. The threshold is judged on the health the hit leaves.
    SkillEnchantment(
        "DTH-SW-H-2", "Your Mercy Stroke kills outright any enemy it leaves below 20% health, except a Boss or a "
        "Cataclysm Boss", 2, MERCY_STROKE,
        (_action("execute_target", "hit_dealt", 100, condition="target_health_below", condition_value=20),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the sixteen; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before the sixteen, for tests. A copy missing any of them is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take batch 2 out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take batch 2 out")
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
