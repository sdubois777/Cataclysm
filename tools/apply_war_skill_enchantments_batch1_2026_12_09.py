"""Write War's first batch of data-only skill enchantments of 2026-12-09 into the design workbook.

    python tools/apply_war_skill_enchantments_batch1_2026_12_09.py
    python tools/apply_war_skill_enchantments_batch1_2026_12_09.py --check

BATCH 1 OF THE DATA-ONLY SKILL ENCHANTMENTS, issue #2882, chosen by the owner on 2026-12-09: sixteen War proposals from
the design pool in `docs/Skill_Enchantments.md` marked "EXISTS (data rows only)", each checked against the code that
would read it, and approved by the coordinating session with the before-and-after wording of each reworded row. Each is
one new benefit on the Enchantments sheet and one or more rows on the Enchantment Effects sheet, written as
`tools/apply_death_skill_enchantments_slice1_2026_12_05.py` writes Death's, whose helpers this script uses.

THE REWORDING RULE, the coordinating session's of 2026-12-09: a reword may change a number or a detail the player will
hardly notice, and may not take away the change to how the skill is delivered that the proposal is about. WAR-SW-H-1
(Rending Strike's line thrust) failed it and is not here; WAR-GS-M-2 (Leaping Cleave's blade wave) takes its place.

EVERY SCOPE NAMES ONE SKILL: "Item.Weapon.<Type>, Element.War, Slot.<Slot>", which
`tools/tests/test_weapon_skill_tags_name_one_skill.py` holds to exactly one skill each.

A WEIGHT IS THE POOL'S "Wt" COLUMN. A LESS-DAMAGE ROW IS TWO ROWS, `attack_damage` and `spell_damage`, as every shipped
"deal N% less damage" row is.

TRIGGER COOLDOWNS. An action row on `hit_dealt` or `critical_strike` with the cell empty waits 0.25 seconds across
every target (`DEFAULT_TRIGGER_COOLDOWN` in `tools/generate_datatables.py`). Shield Charge's throw states 0, because
its sentence says each enemy. The two blade waves state 0.5, one wave a swing, as Reaping Arc's line does. Flaying
Lash's cash-out keeps the default: the lash strikes one enemy. Whirlwind of Steel's smite keeps the default too, which
makes it one smite a spin tick (the coordinating session's ruling of 2026-12-09, below).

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
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402, F401 (POSITIVES: its test reads them through this module)
    POSITIVES,
    WEIGHT,
    RulingError,
    _Plan,
    take_out_rows,
)


def _war(weapon: str, slot: str) -> str:
    return f"Item.Weapon.{weapon}, Element.War, Slot.{slot}"


SIEGE_BOLT = _war("2HCrossbow", "Heavy")
BOLT_TRAP = _war("2HCrossbow", "Special")
RECOIL_DASH = _war("2HCrossbow", "Movement")
SKULL_SPLITTER = _war("Axe", "Ultimate")
SMOKE_BOMB = _war("Dagger", "Support")
GUT_WIRE = _war("Dagger", "Heavy")
WAR_SHOUT = _war("Greatsword", "Support")
EXECUTIONERS_ARC = _war("Greatsword", "Heavy")
LEAPING_CLEAVE = _war("Greatsword", "Movement")
SHIELD_CHARGE = _war("Shield", "Movement")
COMBAT_STANCE = _war("Sword", "Support")
FLAYING_LASH = _war("Whip", "Heavy")
WHIRLWIND_OF_STEEL = _war("Whip", "Ultimate")


def _flat(stat: str, low: float, high: float | None = None) -> tuple[tuple[str, object], ...]:
    return (("Stat", stat), ("Value Kind", "flat"), ("Value Low", low), ("Value High", low if high is None else high))


def _less_damage(percent: float) -> tuple[tuple[tuple[str, object], ...], ...]:
    return tuple((("Stat", stat), ("Value Kind", "more"), ("Value Low", -percent), ("Value High", -percent))
                 for stat in ("attack_damage", "spell_damage"))


def _action(action: str, event: str, low: float, high: float | None = None,
            **more: object) -> tuple[tuple[str, object], ...]:
    cells: list[tuple[str, object]] = [("Value Low", low), ("Value High", low if high is None else high),
                                       ("Action", action), ("Action Event", event)]
    names = {"event_value": "Event Value", "trigger_cooldown": "Trigger Cooldown", "ailment": "Ailment"}
    cells.extend((names[name], value) for name, value in more.items())
    return tuple(cells)


SKILL_ENCHANTMENTS = (
    # Siege Bolt already pierces (`Pierce` in its ShapeParams); this makes it pierce all. The later-hit share is flat,
    # not compounding: every contact after the first reads the same 85 (`ACataclysmProjectile::HitOne`).
    SkillEnchantment(
        "WAR-2HXB-H-1", "Your Siege Bolt pierces every enemy in its path, and each enemy after the first takes 15% "
        "less damage", 3, SIEGE_BOLT,
        (_flat("projectile_pierce_all", 1), (("Stat", "projectile_later_hit_damage"), ("Value Kind", "more"),
                                             ("Value Low", -15), ("Value High", -15)))),
    # A skill trap casts the player's own skill with its tags, so the two added bolts are asked with Bolt Trap's.
    SkillEnchantment(
        "WAR-2HXB-S-1", "Your Bolt Trap fires 3 bolts in a fan at the enemy that sets it off, each bolt pinning the "
        "enemy it hits", 3, BOLT_TRAP,
        (_flat("projectile_count", 2),)),
    SkillEnchantment(
        "WAR-2HXB-S-3", "Your Bolt Trap's bolt pierces every enemy in a 14 meter line", 4, BOLT_TRAP,
        (_flat("projectile_pierce_all", 1),)),
    # REWORDED 2026-12-16, when Heavy skills lost their cooldowns (the owner's "No cooldown, slower swing"): it was
    # "Using Recoil Dash resets your heavy attack's cooldown", `cooldown_reset_heavy` on `skill_use`. Written here as
    # Shield Bash's reword of 2026-12-10 was written into its own script, so that this script's check on the
    # repository's workbook still holds; `apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py` made the change.
    # The speed is Heavy skills' (its Required Tags) and only Recoil Dash's use grants it (its Event Tags).
    SkillEnchantment(
        "WAR-2HXB-M-6", "Using Recoil Dash grants your heavy attack 30% increased attack speed for 3 seconds", 3,
        RECOIL_DASH,
        ((("Stat", "attack_speed"), ("Value Kind", "increased"), ("Value Low", 30), ("Value High", 30),
          ("Required Tags", "Slot.Heavy"), ("Scale", "own_stacks"), ("Scale Step", 1), ("Scale Max Steps", 1),
          ("Stack Seconds", 3), ("Action Event", "skill_use"), ("Event Tags", RECOIL_DASH)),)),
    # THE GORE IS SKULL SPLITTER'S OWN: its `OnDeath=Gore` bursts every enemy whose killing blow was the skill's
    # (`UCataclysmWoundBurst::GoreFromDying`), so the widened strike needs no row for it, and the sentence says so.
    SkillEnchantment(
        "WAR-AXE-U-5", "Skull Splitter hits every enemy within 2.5 meters in a 90 degree arc, but deals 30% less "
        "damage, and each one it kills bursts in gore, as its kills already do", 2, SKULL_SPLITTER,
        (_flat("strike_arc_at_least_degrees", 90), *_less_damage(30))),
    SkillEnchantment(
        "WAR-DAG-P-6", "Using Smoke Bomb resets your movement ability's cooldown", 3, SMOKE_BOMB,
        (_action("cooldown_reset_movement", "skill_use", 100),)),
    # The wire is a trap that casts from the enemy that sets it off; a full circle lifts the one-target limit.
    SkillEnchantment(
        "WAR-DAG-H-7", "Your Gut Wire cuts every enemy within 1 meter of the enemy that sets it off, not only that "
        "one", 3, GUT_WIRE,
        (_flat("strike_arc_at_least_degrees", 360),)),
    SkillEnchantment(
        "WAR-GS-P-1", "Using War Shout resets the cooldowns of your other skills, and War Shout's cooldown is 50%-80% "
        "longer", 1, WAR_SHOUT,
        (_action("cooldown_reset_others", "skill_use", 100), _flat("cooldown_lengthening", 50, 80))),
    SkillEnchantment(
        "WAR-GS-P-5", "When War Shout ends, it echoes, dealing 150%-250% weapon damage to every enemy within 5 meters "
        "of you", 3, WAR_SHOUT,
        (_action("smite_nearby", "skill_end", 150, 250),)),
    # WORDED AS REAPING ARC'S LINE (DTH-SPR-H-1): from the wearer along its facing, 2 metres wide, sized by what the
    # first hit took from health. ONE WAVE A SWING BY ITS EVENT since 2026-12-18, `first_hit_of_an_attack`; until then
    # `hit_dealt` with a half-second wait (`tools/apply_first_hit_of_an_attack_rows_2026_12_18.py` moved it).
    SkillEnchantment(
        "WAR-GS-H-4", "Your Executioner's Arc also sends a blade wave 8 meters straight ahead of you, 2 meters wide, "
        "dealing every enemy on it 40%-60% of the damage the swing's first hit dealt", 2, EXECUTIONERS_ARC,
        (_action("smite_line_by_hit", "first_hit_of_an_attack", 40, 60, event_value=8),)),
    # The leap turns the wearer to its aim at the press and strikes on landing, so "ahead" is the way it leapt. One wave
    # a slam by its event, as Executioner's Arc's.
    SkillEnchantment(
        "WAR-GS-M-2", "Your Leaping Cleave's slam also sends a blade wave 8 meters straight ahead of you, 2 meters "
        "wide, dealing every enemy on it 50%-80% of the damage the slam's first hit dealt", 3, LEAPING_CLEAVE,
        (_action("smite_line_by_hit", "first_hit_of_an_attack", 50, 80, event_value=8),)),
    # NO WAIT: a charge strikes every enemy on its line, and each is thrown.
    SkillEnchantment(
        "WAR-SHD-M-4", "Your Shield Charge throws each enemy it strikes 3-5 meters away", 4, SHIELD_CHARGE,
        (_action("knock_back_target", "hit_dealt", 3, 5, trigger_cooldown=0),)),
    SkillEnchantment(
        "WAR-SW-P-4", "When Combat Stance ends, you sweep your sword around you, dealing 150%-250% weapon damage to "
        "every enemy within 5 meters", 3, COMBAT_STANCE,
        (_action("smite_nearby", "skill_end", 150, 250),)),
    # The lash already reaches 6 metres; any least arc lifts its one-target limit.
    SkillEnchantment(
        "WAR-WHP-H-2", "Your Flaying Lash cracks through every enemy in a 6 meter, 60 degree fan", 3, FLAYING_LASH,
        (_flat("strike_arc_at_least_degrees", 60),)),
    # The critical strike's event comes before the same lash lays its own bleed, so it cashes the bleeds already there.
    SkillEnchantment(
        "WAR-WHP-H-3", "Critical strikes with your Flaying Lash deal at once all the damage your bleeds on the target "
        "have left to deal", 2, FLAYING_LASH,
        (_action("dot_remaining_target", "critical_strike", 100, ailment="Bleed"),)),
    # ONE SMITE A SPIN TICK, the coordinating session's ruling of 2026-12-09: a tick strikes every enemy within 7 m at
    # once, so with no wait a tick striking N enemies with k critical strikes would send k smites, each striking every
    # enemy within 12 m, and the damage would grow with k x N. The default quarter-second wait spans the whole tick
    # (ticks are half a second apart), so a tick sends at most one, as the sentence says.
    SkillEnchantment(
        "WAR-WHP-U-4", "Once each time your Whirlwind of Steel strikes, a critical strike from it also strikes every "
        "enemy within 12 meters of you for 30%-50% of the damage that critical strike dealt", 3, WHIRLWIND_OF_STEEL,
        (_action("smite_nearby_by_hit", "critical_strike", 30, 50, event_value=12),)),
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
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "the sixteen")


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
