"""Write Death's first skill-specific enchantments of 2026-12-05 into the design workbook.

    python tools/apply_death_skill_enchantments_slice1_2026_12_05.py
    python tools/apply_death_skill_enchantments_slice1_2026_12_05.py --check

DEATH'S SLICE 1, issue #2882, from the design pool in `docs/Skill_Enchantments.md`: the rows of Death's build plan
(the coordinating session, 2026-12-04) that change how a skill delivers and are built from data rows alone. Each is
one new benefit on the Enchantments sheet and one or more rows on the Enchantment Effects sheet, written exactly as
`tools/apply_skill_enchantments_2026_12_04.py` writes the first five, whose helpers this script uses:

  DTH-SPR-H-1  Reaping Arc      also cleaves a line straight ahead (worded to `smite_line_by_hit`)
  DTH-SPR-H-2  Reaping Arc      a full circle within 1 second after your movement skill ends
  DTH-XB-H-3   Coffin Nail      passes through every enemy in its line, 20%-30% less damage (three effect rows)
  DTH-XB-U-4   None Spared      bolts pass through every enemy before their target, 20% less damage (three effect rows;
                                worded to the rack, whose bolts stop at the enemy each is loosed at)
  DTH-XB-P-7   Carrion Crows    the flock strikes every enemy within 5 meters when it ends
  DTH-DAG-P-2  Grave Shroud     your Necrosis within 5 meters deals all its remaining damage when it ends
  DTH-GS-H-6   Gravebell        a patch of grave-cold at your feet (worded to the row zone's fixed size)
  DTH-WHP-U-7  Last Toll        the same
  DTH-DAG-M-4  Veilstep         takes you behind the enemy you aim at, if you can see it

DTH-SPR-M-5 (Pale Vault's fissure) was in the plan's slice and is not here: `smite_line_by_hit` needs a landing hit,
is sized by what that hit took from health rather than by weapon damage, and runs along the way you face.

A LESS-DAMAGE ROW IS TWO ROWS, `attack_damage` and `spell_damage`, as every shipped "deal N% less damage" row is
("Projectiles deal 10%-30% less damage" among them), so it holds whichever the skill deals.

A WEIGHT IS THE POOL'S "Wt" COLUMN, as the first five's are (DEM-SW-H-1 2, WAR-SW-M-1 1).

IDEMPOTENT AND REFUSING, as the first script is: a cell already holding the new value is left alone, an empty one is
written, and one holding anything else is refused and nothing is saved. An enchantment's effect rows are found by
their key; there must be none (they are appended, in order) or exactly as many as it states (each is checked in
order). `--check` writes nothing and exits 1 when anything would be written. It changes no existing row.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
from dataclasses import dataclass

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    BENEFIT_TYPE,
    KIND,
    POSITIVE_SET,
    POSITIVES,
    ROLLS_DOWN,
    TAGS,
    WEIGHT,
    RulingError,
    _headers,
    _Plan,
    _row_after_the_last,
    _rows_where,
    enchantment_key,
)

SPEAR_HEAVY = "Item.Weapon.Spear, Element.Death, Slot.Heavy"
CROSSBOW_HEAVY = "Item.Weapon.Crossbow, Element.Death, Slot.Heavy"
CROSSBOW_ULTIMATE = "Item.Weapon.Crossbow, Element.Death, Slot.Ultimate"
CROSSBOW_SUPPORT = "Item.Weapon.Crossbow, Element.Death, Slot.Support"
DAGGER_SUPPORT = "Item.Weapon.Dagger, Element.Death, Slot.Support"
DAGGER_MOVEMENT = "Item.Weapon.Dagger, Element.Death, Slot.Movement"
GREATSWORD_HEAVY = "Item.Weapon.Greatsword, Element.Death, Slot.Heavy"
WHIP_ULTIMATE = "Item.Weapon.Whip, Element.Death, Slot.Ultimate"


@dataclass(frozen=True)
class SkillEnchantment:
    """One new benefit and its effect rows."""

    pool_id: str
    sentence: str
    weight: int
    #: The skill's three tags: the effect rows' Required Tags and the benefit's Tags.
    skill_tags: str
    #: Each effect row's cells by the sheet's header, besides Enchantment, Effect and Required Tags.
    effects: tuple[tuple[tuple[str, object], ...], ...]

    @property
    def key(self) -> str:
        return enchantment_key("Positive", self.sentence)


SKILL_ENCHANTMENTS = (
    # WORDED TO THE ACTION, the coordinating session's ruling of 2026-12-05: `smite_line_by_hit` searches from the
    # wearer along the way it faces, 2 metres wide, for Event Value metres, and deals each enemy a per cent of what the
    # triggering hit took from health (`UCataclysmAbilitySystemComponent::ActOnNearby`). The pool's crescent thrown from
    # the arc's edge is new code. 17 is the 7 m sweep and the pool's 10 m on. THE HALF-SECOND TRIGGER COOLDOWN MAKES IT
    # ONE LINE A SWING: `hit_dealt` is raised once for every enemy the sweep strikes.
    SkillEnchantment(
        "DTH-SPR-H-1", "Your Reaping Arc also cleaves a line 17 meters straight ahead of you, 2 meters wide, dealing "
        "every enemy on it 50% of the damage the sweep's first hit dealt", 1, SPEAR_HEAVY,
        ((("Value Low", 50), ("Value High", 50), ("Action", "smite_line_by_hit"), ("Action Event", "hit_dealt"),
          ("Event Value", 17), ("Trigger Cooldown", 0.5)),)),
    SkillEnchantment(
        "DTH-SPR-H-2", "Your Reaping Arc sweeps a full circle when you use it within 1 second after your movement "
        "skill ends", 3, SPEAR_HEAVY,
        ((("Stat", "melee_arc_full_circle"), ("Value Kind", "flat"), ("Value Low", 1), ("Value High", 1),
          ("Condition", "seconds_after_movement_skill_ends"), ("Condition Value", 1)),)),
    SkillEnchantment(
        "DTH-XB-H-3", "Your Coffin Nail passes through every enemy in its line and nails each, but deals 20%-30% less "
        "damage", 3, CROSSBOW_HEAVY,
        ((("Stat", "projectile_pierce_all"), ("Value Kind", "flat"), ("Value Low", 1), ("Value High", 1)),
         (("Stat", "attack_damage"), ("Value Kind", "more"), ("Value Low", -20), ("Value High", -30)),
         (("Stat", "spell_damage"), ("Value Kind", "more"), ("Value Low", -20), ("Value High", -30)))),
    # WORDED TO THE RACK: each bolt is fired at its target's position and stops there, so it passes through the enemies
    # between, and none beyond.
    SkillEnchantment(
        "DTH-XB-U-4", "None Spared's bolts pass through every enemy between you and the enemy each is loosed at, but "
        "deal 20% less damage", 2, CROSSBOW_ULTIMATE,
        ((("Stat", "projectile_pierce_all"), ("Value Kind", "flat"), ("Value Low", 1), ("Value High", 1)),
         (("Stat", "attack_damage"), ("Value Kind", "more"), ("Value Low", -20), ("Value High", -20)),
         (("Stat", "spell_damage"), ("Value Kind", "more"), ("Value Low", -20), ("Value High", -20)))),
    SkillEnchantment(
        "DTH-XB-P-7", "When Carrion Crows ends, the flock strikes every enemy within 5 meters of you for 60%-100% "
        "weapon damage", 4, CROSSBOW_SUPPORT,
        ((("Value Low", 60), ("Value High", 100), ("Action", "smite_nearby"), ("Action Event", "skill_end")),)),
    SkillEnchantment(
        "DTH-DAG-P-2", "When Grave Shroud ends, every Necrosis you have on enemies within 5 meters deals all its "
        "remaining damage at once", 2, DAGGER_SUPPORT,
        ((("Value Low", 100), ("Value High", 100), ("Action", "dot_remaining_nearby"), ("Action Event", "skill_end"),
          ("Ailment", "Necrosis")),)),
    # WORDED TO THE ROW ZONE: 1.5 m in radius (`RowZoneRadiusCm`) and 10% of the skill's hit a sweep, at the caster's
    # feet, carrying the skill's damage type. The pool's sentence stated neither its size nor what it is.
    SkillEnchantment(
        "DTH-GS-H-6", "Your Gravebell leaves a patch of grave-cold 3 meters across at your feet for 3-5 seconds", 4,
        GREATSWORD_HEAVY,
        ((("Stat", "zone_at_impact_seconds"), ("Value Kind", "flat"), ("Value Low", 3), ("Value High", 5)),)),
    SkillEnchantment(
        "DTH-WHP-U-7", "Your Last Toll leaves a patch of grave-cold 3 meters across at your feet, where it piled "
        "everything, for 3-5 seconds", 4, WHIP_ULTIMATE,
        ((("Stat", "zone_at_impact_seconds"), ("Value Kind", "flat"), ("Value Low", 3), ("Value High", 5)),)),
    # NO Requires=Target: that is a shape parameter, and it turns this path off. The path asks for line of sight.
    SkillEnchantment(
        "DTH-DAG-M-4", "Veilstep takes you behind the enemy you aim at within 12 meters, if you can see it", 3,
        DAGGER_MOVEMENT,
        ((("Stat", "movement_targets_an_enemy_within_metres"), ("Value Kind", "flat"), ("Value Low", 12),
          ("Value High", 12)),)),
)


def _enchantments(book, plan: _Plan, enchantments: tuple = SKILL_ENCHANTMENTS) -> None:
    """Plan the benefits' cells. `enchantments` lets slice 2's script reuse this with its own rows."""
    sheet = book["Enchantments"]
    taken: set[int] = set()
    for each in enchantments:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) > 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}. Nothing was written")
        if found:
            row = found[0]
        else:
            row = _row_after_the_last(sheet, POSITIVES, taken,
                                      (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET))
            taken.add(row)
        where = f"Enchantments {each.pool_id}"
        plan.cell(sheet, row, POSITIVES, each.sentence, f"{where} sentence")
        plan.cell(sheet, row, KIND, BENEFIT_TYPE, f"{where} type")
        plan.cell(sheet, row, WEIGHT, each.weight, f"{where} weight")
        plan.cell(sheet, row, TAGS, each.skill_tags, f"{where} tags")
        plan.cell(sheet, row, ROLLS_DOWN, None, f"{where} rolls down")
        plan.cell(sheet, row, POSITIVE_SET, None, f"{where} set")


def _effects(book, plan: _Plan, enchantments: tuple = SKILL_ENCHANTMENTS) -> None:
    """Plan the effect rows' cells. `enchantments` as `_enchantments`."""
    sheet = book["Enchantment Effects"]
    headers = _headers(sheet)
    key = headers["Enchantment"]
    taken: set[int] = set()
    for each in enchantments:
        found = _rows_where(sheet, key, each.key)
        if found and len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}, not 0 or "
                              f"{len(each.effects)}. Nothing was written")
        rows = found
        if not found:
            rows = []
            for _ in each.effects:
                row = _row_after_the_last(sheet, key, taken, tuple(headers.values()))
                taken.add(row)
                rows.append(row)
        for number, (row, effect) in enumerate(zip(rows, each.effects, strict=True), start=1):
            values = {"Enchantment": each.key, "Effect": each.sentence, "Required Tags": each.skill_tags,
                      **dict(effect)}
            # EVERY OTHER CELL OF THE ROW STAYS EMPTY, checked, so a row another branch half-wrote is refused.
            for header, column in headers.items():
                plan.cell(sheet, row, column, values.get(header),
                          f"Enchantment Effects {each.pool_id} row {number} {header}")


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the nine; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _Plan()
    _enchantments(book, plan)
    _effects(book, plan)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before the nine, for tests: the benefits' cells cleared, the effect rows
    deleted. A copy that does not hold every one of them, with every effect row, is refused rather than half undone."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(sheet, POSITIVES, each.sentence)
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}; cannot take the nine out")
        for column in (POSITIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, POSITIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    key = _headers(effects)["Enchantment"]
    gone = []
    for each in SKILL_ENCHANTMENTS:
        found = _rows_where(effects, key, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take the nine out")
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
