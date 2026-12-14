"""Write ten War skill enchantments that need data rows only into the design workbook, so an item can roll them.

    python tools/apply_data_only_skill_enchantments_2026_12_14.py
    python tools/apply_data_only_skill_enchantments_2026_12_14.py --check

THE DATA-ONLY BATCH OF 2026-12-14. The design pool in `docs/Skill_Enchantments.md` had 23 proposals marked "EXISTS
(data rows only)" with nothing built. Each was checked against the code that would read it. The coordinating session
approved ten of them on 2026-12-14 and left out the other thirteen, with reasons (the 2026-12-14 entry of
`docs/DECISIONS.md`, "The data-only batch").

| Pool ID | Skill | The row |
|---|---|---|
| WAR-2HXB-S-2 | Bolt Trap | `projectile_bounces` 2 |
| WAR-XB-H-2 | Armor Piercing Bolt | `enemy_armor_removed` on `hit_dealt`, 40, for 6 seconds, one stack |
| WAR-GS-H-1 | Executioner's Arc | `execute_target` on `hit_dealt`, 100, Condition `target_health_below` 12 |
| WAR-SHD-H-3 | Shield Bash | `echo_hit_later` on `hit_dealt`, 50-70, after 0.5 seconds |
| WAR-SHD-S-5 | Shield Wall | `smite_nearby` on `skill_end`, 150-200 |
| WAR-SW-H-3 | Rending Strike | `smite_line_by_hit` on `critical_strike`, 60-100, a 6 metre line |
| WAR-SW-M-6 | Lunge | `knock_back_target` on `hit_dealt`, 4-6 metres, no wait |
| WAR-HAM-S-6 | Catapult Stone | `zone_at_impact_seconds` 3-4 |
| WAR-WHP-S-6 | Snare Line | `apply_status_sized` Bleed on `hit_dealt`, 3 times the ordinary size, no wait |
| WAR-WHP-M-6 | Whip Swing | `knock_back_target` on `hit_dealt`, 4-6 metres, no wait |

SEVEN SENTENCES ARE REWORDED TO WHAT THE ROWS DO, approved by the coordinating session:
- **Bolt Trap.** It pins for 2 seconds, not 1: the pin is the skill's own `ForcedMovementDuration=2`, laid at every
  contact the bolt makes, the ricochets included.
- **Executioner's Arc.** One threshold, 12%, because an action's threshold cannot roll. The words are Mercy Stroke's.
- **Shield Bash.** "Of the damage it dealt": `echo_hit_later` repeats a share of what the hit dealt. `echo_strike_later`
  would be a share of weapon damage. The echo is damage only and does not stun again.
- **Shield Wall.** "Ends", not "goes down": `skill_end` is raised when the 8 second buff ends, and not for a cancelled use.
- **Catapult Stone.** "Rubble 3 meters across": a row's ground is a fixed 1.5 metre radius.
- **Snare Line.** "Catches", not "holds": the bleed is laid by the hit.
- **Whip Swing.** "Every enemy it strikes": a blink strikes at its start and at its arrival, and with no wait each enemy
  struck is thrown.

THE WEIGHTS ARE THE POOL'S "Wt" COLUMN. THE SCOPES ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`: weapon,
element and slot.

TRIGGER COOLDOWNS. An action row on `hit_dealt` or `critical_strike` with the cell empty waits 0.25 seconds across
every target (`DEFAULT_TRIGGER_COOLDOWN` in `tools/generate_datatables.py`). Lunge, Snare Line and Whip Swing state 0,
because each enemy struck is meant. Rending Strike keeps the default, one line a thrust. `execute_target` and
`echo_hit_later` take no default. Armor Piercing Bolt's removal never waits.

IDEMPOTENT AND REFUSING, as the earlier scripts are: a cell already holding the new value is left alone, an empty one
is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and
plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would be
written. It changes no existing row and no existing cell.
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
    RulingError,
    _Plan,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _action, _flat, _war  # noqa: E402

BOLT_TRAP = _war("2HCrossbow", "Special")
ARMOR_PIERCING_BOLT = _war("Crossbow", "Heavy")
EXECUTIONERS_ARC = _war("Greatsword", "Heavy")
SHIELD_BASH = _war("Shield", "Heavy")
SHIELD_WALL = _war("Shield", "Special")
RENDING_STRIKE = _war("Sword", "Heavy")
LUNGE = _war("Sword", "Movement")
CATAPULT_STONE = _war("Warhammer", "Special")
SNARE_LINE = _war("Whip", "Special")
WHIP_SWING = _war("Whip", "Movement")

SKILL_ENCHANTMENTS = (
    # Bolt Trap's bolt does not pierce (no `Pierce` in its ShapeParams), so it may ricochet. Every contact lays the
    # skill's own pin.
    SkillEnchantment(
        "WAR-2HXB-S-2", "Your Bolt Trap's bolt ricochets to 2 more enemies, pinning each for 2 seconds", 3,
        BOLT_TRAP, (_flat("projectile_bounces", 2),)),
    # 40 IS WHAT THE BOLT IGNORES (`ArmourIgnored=40`). One stack, so a second bolt refreshes the 6 seconds rather than
    # removing 80%: the shipped gadget row's form.
    SkillEnchantment(
        "WAR-XB-H-2", "The armour your Armor Piercing Bolt ignores is removed from the target for 6 seconds, for every "
        "source", 4, ARMOR_PIERCING_BOLT,
        (_action("enemy_armor_removed", "hit_dealt", 40) + (("Scale Max Steps", 1), ("Stack Seconds", 6)),)),
    # MERCY STROKE'S FORM: chance 100, one threshold judged on the health the hit leaves. `CanBeExecuted` refuses the
    # Boss and Cataclysm Boss rungs.
    SkillEnchantment(
        "WAR-GS-H-1", "Your Executioner's Arc kills outright any enemy it leaves below 12% health, except a Boss or a "
        "Cataclysm Boss", 2, EXECUTIONERS_ARC,
        (_action("execute_target", "hit_dealt", 100) + (("Condition", "target_health_below"),
                                                        ("Condition Value", 12)),)),
    # FLAYING LASH'S SECOND CRACK'S FORM, `echo_hit_later`, with half a second's delay.
    SkillEnchantment(
        "WAR-SHD-H-3", "Your Shield Bash strikes again 0.5 seconds later for 50%-70% of the damage it dealt", 3,
        SHIELD_BASH, (_action("echo_hit_later", "hit_dealt", 50, 70, event_value=0.5),)),
    # WAR SHOUT'S AND COMBAT STANCE'S FORM: `smite_nearby` reaches a fixed 5 metres around the wearer.
    SkillEnchantment(
        "WAR-SHD-S-5", "When your Shield Wall ends, it deals 150%-200% weapon damage to every enemy within 5 meters of "
        "you", 3, SHIELD_WALL, (_action("smite_nearby", "skill_end", 150, 200),)),
    # The line runs from the wearer along its facing, 2 metres wide. The default wait makes it one line a thrust.
    SkillEnchantment(
        "WAR-SW-H-3", "Critical strikes with your Rending Strike drive on, dealing 60%-100% of the hit to every enemy "
        "in a 6 meter line", 2, RENDING_STRIKE,
        (_action("smite_line_by_hit", "critical_strike", 60, 100, event_value=6),)),
    SkillEnchantment(
        "WAR-SW-M-6", "Your Lunge throws its target 4-6 meters back", 4, LUNGE,
        (_action("knock_back_target", "hit_dealt", 4, 6, trigger_cooldown=0),)),
    SkillEnchantment(
        "WAR-HAM-S-6", "Your Catapult Stone leaves rubble 3 meters across where it lands for 3-4 seconds", 4,
        CATAPULT_STONE, (_flat("zone_at_impact_seconds", 3, 4),)),
    # THREE TIMES THE ORDINARY SIZE, always applied. A target carries one bleed and a stronger one is kept.
    SkillEnchantment(
        "WAR-WHP-S-6", "Enemies your Snare Line catches bleed at triple strength", 4, SNARE_LINE,
        (_action("apply_status_sized", "hit_dealt", 3, trigger_cooldown=0, ailment="Bleed"),)),
    SkillEnchantment(
        "WAR-WHP-M-6", "Your Whip Swing throws every enemy it strikes 4-6 meters away from you", 4, WHIP_SWING,
        (_action("knock_back_target", "hit_dealt", 4, 6, trigger_cooldown=0),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the ten; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests: the ten. A copy missing them is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in SKILL_ENCHANTMENTS], "them")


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
