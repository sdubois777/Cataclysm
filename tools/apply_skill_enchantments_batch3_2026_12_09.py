"""Write batch 3 of the data-only skill enchantments of 2026-12-09 into the design workbook.

    python tools/apply_skill_enchantments_batch3_2026_12_09.py
    python tools/apply_skill_enchantments_batch3_2026_12_09.py --check

BATCH 3 OF THE DATA-ONLY SKILL ENCHANTMENTS, issue #2882: fifteen proposals from the design pool in
`docs/Skill_Enchantments.md`, five Demonic, six War and four Death. Each was read against the code that would read it and
approved by the coordinating session on 2026-12-09. Each is one new benefit on the Enchantments sheet and one or more
rows on the Enchantment Effects sheet, written with the helpers batch 2 uses.

REWORDED WHERE THE CODE DOES A LITTLE LESS, the coordinating session's rulings of 2026-12-09:
  - A repeat (`repeat_skill`) is cast again AT ONCE and at the same aim (`UCataclysmTriggeredSkill::MakePendingRepeat`
    casts it on the next tick at `PendingRepeatAim`). So Earthquake's aftershock and Gravepoint's second stab are "at
    once", not "0.3 seconds later".
  - The ground a row leaves (`zone_at_impact_seconds`) is a fixed 1.5 m radius (`RowZoneRadiusCm`), grown only by the
    area-of-effect stat on a skill with a `Type.AOE*` tag: "3 meters across". A Strike leaves it at the caster's feet
    (`CastOrigin()`), so Grim Swath's is "around you".
  - Thrown Axe's kill burst is the action's fixed 4 m, and its bleed clause is left out: a `bleed_chance` row with the
    skill's tags would raise the axe's own bleed chance as well.
  - Shield Bash's line starts at the player and runs the way the player faces, 2 m wide (`smite_line_by_hit`).
  - Flaying Lash's echo is a share of WEAPON damage (`echo_strike_later`), held by the generator to at most 100%, so
    it is stated as 70%-100% weapon damage, not the 140%-200% the ruling named.
  - A repeat's Damage Share is one figure, not a range, so Earthquake's aftershock is stated at 50%.

TWO FIRSTS IN THE ENCHANTMENT TABLE. Flaying Lash is the first enchantment on `echo_strike_later`, and Fortress the first on
`smite_nearby_of_recent_damage_taken`; both actions were passive-only until now. Parting Shot is the first row on a
`shape_` stat (#3098's skill-shape stats): `shape_max_targets` raises the target count Parting Shot's landing searches
with (Movement is a shape that acts on MaxTargets, `ShapesThatActOn` in `CataclysmShapeParamRows.cpp`). MaxTargets is a
number, so it adds across rows; only Mode and Terrain are limited to one row per skill
(`tools/tests/test_one_value_shape_words_reach_a_skill_once.py`).

LEFT OUT: Searing Lash's repeat (DEM-WHP-H-5; two repeats are kept, ruling 2), The Gathering's Madness (DEM-WHP-U-6; it
would repeat Tether's) and Slipstream's Shred window (DEM-DAG-P-4; `seconds_after_support_skill` reads one time stamp
every support skill sets, so the row cannot be limited to Slipstream's own use).

DURATIONS THE STATUS FIXES, found by the generator's dry run: `apply_status_seconds` may name only Stagger, Cripple and
Stun. So Tether's Madness lasts Madness's own 3 seconds, laid by a `madness_chance` row, and Open Grave's Silence
the 1 second every silence lasts, laid by `apply_status`. The pool's "2-3 seconds" and "2 seconds" are not reachable.

TRIGGER COOLDOWNS. An action row on a hit-fired event with the cell empty waits 0.25 seconds across every target
(`DEFAULT_TRIGGER_COOLDOWN`). Carom's critical strikes and Open Grave's Silence state 0, because each skill strikes
several enemies in one use and the sentence speaks of each. `echo_strike_later` takes no default wait.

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


CAROM = _scope("Axe", "Demonic", "Heavy")
SKEWER = _scope("Spear", "Demonic", "Special")
HELD_FAST = _scope("Spear", "Demonic", "Support")
UPTHRUST = _scope("Warhammer", "Demonic", "Special")
TETHER = _scope("Whip", "Demonic", "Special")
SHIELD_BASH = _scope("Shield", "War", "Heavy")
EARTHQUAKE = _scope("Warhammer", "War", "Heavy")
FLAYING_LASH = _scope("Whip", "War", "Heavy")
FORTRESS = _scope("Shield", "War", "Ultimate")
THROWN_AXE = _scope("Axe", "War", "Special")
SHOCKWAVE_LEAP = _scope("Warhammer", "War", "Movement")
GRAVEPOINT = _scope("Dagger", "Death", "Heavy")
GRIM_SWATH = _scope("Greataxe", "Death", "Heavy")
OPEN_GRAVE = _scope("Greataxe", "Death", "Movement")
PARTING_SHOT = _scope("Crossbow", "Death", "Movement")


def _flat(stat: str, low: float, high: float | None = None) -> tuple[tuple[str, object], ...]:
    return (("Stat", stat), ("Value Kind", "flat"), ("Value Low", low), ("Value High", low if high is None else high))


def _less_damage(percent: float) -> tuple[tuple[tuple[str, object], ...], ...]:
    return tuple((("Stat", stat), ("Value Kind", "more"), ("Value Low", -percent), ("Value High", -percent))
                 for stat in ("attack_damage", "spell_damage"))


def _action(action: str, event: str, low: float, high: float | None = None,
            **more: object) -> tuple[tuple[str, object], ...]:
    cells: list[tuple[str, object]] = [("Value Low", low), ("Value High", low if high is None else high),
                                       ("Action", action), ("Action Event", event)]
    names = {"trigger_cooldown": "Trigger Cooldown", "ailment": "Ailment", "event_value": "Event Value",
             "damage_share": "Damage Share"}
    cells.extend((names[name], value) for name, value in more.items())
    return tuple(cells)


SKILL_ENCHANTMENTS = (
    # DEMONIC
    # The share of the target's remaining burn, dealt at once, on each critical strike across Carom's glances. NO WAIT:
    # a glance can crit on the next enemy within a quarter second.
    SkillEnchantment(
        "DEM-AXE-H-7", "Your Carom's critical strikes deal 40%-80% of the target's remaining burn damage at once", 3,
        CAROM,
        (_action("dot_remaining_target", "critical_strike", 40, 80, ailment="Burn", trigger_cooldown=0),)),
    # Skewer pierces and states no ground, so the row's zone is left where its flight ends
    # (`UCataclysmProjectileSkill::LeaveGroundForFlight`): a point, never the line.
    SkillEnchantment(
        "DEM-SPR-S-7", "Skewer leaves a patch of fire 3 meters across for 3-5 seconds where the spear comes to rest", 4,
        SKEWER,
        (_flat("zone_at_impact_seconds", 3, 5),)),
    # `skill_use` is raised for every skill but the basic attack (`ActOnSkillUse`), a self buff included. `smite_nearby`
    # strikes every enemy within the fixed 5 m "nearby" (`NEARBY_ACTIONS`).
    SkillEnchantment(
        "DEM-SPR-P-7", "Using Held Fast strikes every enemy within 5 meters for 60%-100% weapon damage", 4, HELD_FAST,
        (_action("smite_nearby", "skill_use", 60, 100),)),
    # `knockdown_seconds` is read with the skill's tags on every landed blow; Upthrust's blow is the one that throws.
    SkillEnchantment(
        "DEM-HAM-S-6", "Enemies Upthrust throws are knocked down for 1-2 seconds", 4, UPTHRUST,
        (_flat("knockdown_seconds", 1, 2),)),
    # MADNESS AT ITS OWN 3 SECONDS (`Debuff_Madness` in StatusEffects.csv): `apply_status_seconds` may name only
    # Stagger, Cripple and Stun, so the row is the skill's own Madness chance, as batch 2's Impale row is. The chance is
    # asked per skill with the blow's tags (`UCataclysmAilments::ChancesFor`), and the sentence states it as batch 2's
    # "has 100% ... chance" rows do.
    SkillEnchantment(
        "DEM-WHP-S-5", "Tether has 100% Madness chance, so every enemy it strikes goes mad for 3 seconds", 3,
        TETHER,
        (_flat("madness_chance", 100),)),
    # WAR
    # A line from the wearer along the way it faces, 2 m wide, Event Value metres long, of a share of what the bash's
    # hit took from health. Shield Bash strikes one enemy, so the default wait is one line a use.
    SkillEnchantment(
        "WAR-SHD-H-4", "Your Shield Bash sends a shockwave 6 meters on from you the way you face, dealing 60%-80% of "
        "the hit to every enemy in it", 2, SHIELD_BASH,
        (_action("smite_line_by_hit", "hit_dealt", 60, 80, event_value=6),)),
    # A repeat at once, at the same aim, at the row's Damage Share; "twice" states the repeat's 100. Earthquake's own
    # ground is left again by the repeat.
    SkillEnchantment(
        "WAR-HAM-H-2", "Your Earthquake strikes twice at once, the second strike dealing 50% of its damage", 2,
        EARTHQUAKE,
        (_action("repeat_skill", "skill_use", 100, damage_share=50),)),
    # FIRST ENCHANTMENT ON `echo_strike_later`: the hit struck again on the same enemy Event Value seconds later, at the
    # value's per cent of weapon damage. THE GENERATOR HOLDS THAT PER CENT TO AT MOST 100 (`MAX_SIZED_BY_A_STAT_PERCENT`),
    # so the ruled 140%-200% (half the lash's 282%) cannot be written; 70%-100% is a quarter to a third of the lash.
    SkillEnchantment(
        "WAR-WHP-H-4", "Your Flaying Lash cracks again on its target 0.4 seconds later for 70%-100% weapon damage", 3,
        FLAYING_LASH,
        (_action("echo_strike_later", "hit_dealt", 70, 100, event_value=0.4),)),
    # FIRST ENCHANTMENT ON `smite_nearby_of_recent_damage_taken`: a share of all the damage taken in the last 5 seconds,
    # which is Fortress's whole 5 s, on every enemy within Event Value metres, at the buff's end (`skill_end`, raised
    # when the ability ends, as War Shout's and Combat Stance's rows read it).
    SkillEnchantment(
        "WAR-SHD-U-1", "When your Fortress ends, it strikes every enemy within 6 meters for 40%-60% of all the damage "
        "you took during it", 1, FORTRESS,
        (_action("smite_nearby_of_recent_damage_taken", "skill_end", 40, 60, event_value=6),)),
    # A kill by a hit carries the killing skill's tags; the burst is a fixed 4 m around the body.
    SkillEnchantment(
        "WAR-AXE-S-7", "Enemies your Thrown Axe kills burst for 50% of the killing blow to every enemy within 4 meters",
        3, THROWN_AXE,
        (_action("explode_victim_for_killing_blow", "kill", 50),)),
    # Shockwave Leap states no ground, so the row's zone is left where it lands.
    SkillEnchantment(
        "WAR-HAM-M-5", "Your Shockwave Leap leaves broken ground 3 meters across where you land for 4-6 seconds", 4,
        SHOCKWAVE_LEAP,
        (_flat("zone_at_impact_seconds", 4, 6),)),
    # DEATH
    # A repeat at once, at the full share, and both stabs 25% less: the less-damage rows carry the same scope.
    SkillEnchantment(
        "DTH-DAG-H-7", "Gravepoint strikes twice at once, but deals 25% less damage", 2, GRAVEPOINT,
        (_action("repeat_skill", "skill_use", 100), *_less_damage(25))),
    SkillEnchantment(
        "DTH-GAX-H-8", "Grim Swath leaves grave-cold ground 3 meters across around you for 3-5 seconds", 4, GRIM_SWATH,
        (_flat("zone_at_impact_seconds", 3, 5),)),
    # A SILENCE IS ALWAYS 1 SECOND (`UCataclysmSilence::SilenceSeconds`), and `apply_status` alone may lay it, at the
    # row's chance, which "always" states. NO WAIT: the landing strikes every enemy within 5 m.
    SkillEnchantment(
        "DTH-GAX-M-6", "Open Grave's landing always Silences every enemy it strikes for 1 second", 3, OPEN_GRAVE,
        (_action("apply_status", "hit_dealt", 100, ailment="Silence", trigger_cooldown=0),)),
    # THE FIRST `shape_` ROW: Parting Shot states MaxTargets=1, and its landing strikes the nearest enemies within its
    # 10 m Radius up to that count, so +2 to +4 makes it three to five. The sentence states the row's own 2-4, which
    # the generator requires (the ranges a row's words state).
    SkillEnchantment(
        "DTH-XB-M-2", "Parting Shot looses a bolt at 2-4 more of the nearest enemies within 10 meters as you land",
        3,
        PARTING_SHOT,
        (_flat("shape_max_targets", 2, 4),)),
)


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, SKILL_ENCHANTMENTS)
    _effects(book, plan, SKILL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the fifteen; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before the fifteen, for tests. A copy missing any of them is refused."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take batch 3 out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take batch 3 out")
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
