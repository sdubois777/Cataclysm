"""Write the eight data-only drawbacks of 2026-12-18 into the design workbook.

    python tools/apply_data_only_drawbacks_2026_12_18.py
    python tools/apply_data_only_drawbacks_2026_12_18.py --check

The owner approved 22 new drawbacks on 2026-12-18. These eight need no new game code: each is a row the generator and
the game already read. Two more of the 22 that were planned as data (D2-2, the first hit's damage, and D3-2, melee
reach) moved to the new-code slices, because neither does what its words say as data: a hit of no damage never marks
its enemy as struck, and a negative reach cannot shorten one (the reach bonus is floored at 0). The ids are the
proposal's; the sentences are the approved ones, with the rewordings the coordinating session accepted.

| Id | Sentence | Weight | Effect |
|---|---|---|---|
| D1-6 | Silenced 2-3 s below 50% health | 1 | `skill_locked` 1 as an own stack for 2-3 s on `health_falls_below` 50, once each 10 s |
| D1-7 | You never deal critical strikes | 1 | `max_crit_chance` flat -100: a ceiling of 0 |
| D2-3 | Each skill lowers attack speed 4-6% for 4 s, up to 8 | 2 | `attack_speed` increased -4/-6 per own stack on `skill_use` |
| D2-7 | Hits taken drain 10-20% of current mana | 2 | the `mana` action on `hit_taken`, of current, trigger cooldown 0 |
| D2-8 | Skills cost health instead of mana | 2 | `skill_cost_paid_from_health` flat 1 |
| D3-1 | Area skills cover 30-50% less area | 3 | `area_of_effect` more -30/-50 |
| D3-3 | Ranged skills lose 3-5% per metre, up to 30-50% | 3 | attack and spell damage more -3/-5 per metre, at most 10 |
| D3-6 | 20-35% more damage taken for 4 s after a hit | 3 | `damage_taken` more 20/35 under `seconds_after_hit_taken` 4 |

D1-6 IS A SKILL LOCK, NOT A SILENCE. The Silence status does nothing to a player (`CataclysmSilence.h`), and
`skill_locked` locks every skill but the basic attack. D2-7 WRITES ITS TRIGGER COOLDOWN OF 0: a hit-fired action row
takes 0.25 seconds unless it says otherwise, and the sibling health row drains on every hit (ruled 2026-12-18). D1-7's
number is in `RULED_NUMBERS`.

THE DRAWBACKS GO AFTER THE LAST ROW OF THE DRAWBACK LIST, columns F to J; the benefit list beside them is not touched.
The effect rows go after the last row of the Enchantment Effects sheet.

IDEMPOTENT AND REFUSING, as the earlier scripts are: a cell already holding the new value is left alone, an empty one
is written, and one holding anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK
and plans again, and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would
be written. It changes no existing row and no existing cell.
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
    RulingError,
    _headers,
    _Plan,
    _row_after_the_last,
    _rows_where,
    enchantment_key,
)

#: THE DRAWBACK LIST BY POSITION, as the generator reads it: F to J, and the drawback's set in L.
NEGATIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, NEGATIVE_SET = 6, 7, 8, 9, 10, 12
DRAWBACK_TYPE = "Generic"


@dataclass(frozen=True)
class Drawback:
    ident: str
    sentence: str
    weight: int
    tags: str | None
    effects: tuple[tuple[tuple[str, object], ...], ...]

    @property
    def key(self) -> str:
        return enchantment_key("Negative", self.sentence)


def _row(**cells: object) -> tuple[tuple[str, object], ...]:
    return tuple(cells.items())


def _both_damages(**cells: object) -> tuple[tuple[tuple[str, object], ...], ...]:
    return tuple(_row(Stat=stat, **cells) for stat in ("attack_damage", "spell_damage"))


# The Enchantment Effects sheet's own header names, so each is checked against the sheet.
DRAWBACKS = (
    Drawback("D1-6", "When your health falls below 50%, you are silenced for 2-3 seconds and cannot use skills "
                     "(at most once every 10 seconds)", 1, "Trigger.LowLife, Keyword.CC",
             (_row(**{"Stat": "skill_locked", "Value Kind": "flat", "Value Low": 1, "Value High": 1,
                      "Scale": "own_stacks", "Scale Step": 1, "Action Event": "health_falls_below",
                      "Event Value": 50, "Scale Max Steps": 1, "Stack Seconds": 2, "Stack Seconds High": 3,
                      "Trigger Cooldown": 10}),)),
    Drawback("D1-7", "You never deal critical strikes", 1, "Stat.Offense.Crit",
             (_row(**{"Stat": "max_crit_chance", "Value Kind": "flat", "Value Low": -100, "Value High": -100}),)),
    Drawback("D2-3", "Each skill you use reduces your attack speed by 4%-6% for 4 seconds, stacking up to 8 times", 2,
             "Stat.Offense.Speed",
             (_row(**{"Stat": "attack_speed", "Value Kind": "increased", "Value Low": -4, "Value High": -6,
                      "Scale": "own_stacks", "Scale Step": 1, "Action Event": "skill_use", "Scale Max Steps": 8,
                      "Stack Seconds": 4}),)),
    Drawback("D2-7", "Hits you take drain 10%-20% of your current mana", 2, "Stat.Resource.Mana",
             (_row(**{"Action": "mana", "Action Event": "hit_taken", "Fraction Of": "current", "Value Low": -10,
                      "Value High": -20, "Trigger Cooldown": 0}),)),
    Drawback("D2-8", "Your skills cost health instead of mana", 2, "Stat.Resource.HP, Stat.Defense.Life",
             (_row(**{"Stat": "skill_cost_paid_from_health", "Value Kind": "flat", "Value Low": 1,
                      "Value High": 1}),)),
    Drawback("D3-1", "Your area skills cover 30%-50% less area", 3, None,
             (_row(**{"Stat": "area_of_effect", "Value Kind": "more", "Value Low": -30, "Value High": -50}),)),
    Drawback("D3-3", "Your ranged skills deal 3%-5% less damage for each metre to the target, up to 30%-50% less", 3,
             "Type.Ranged, Stat.Offense.Global",
             _both_damages(**{"Value Kind": "more", "Value Low": -3, "Value High": -5,
                              "Required Tags": "Type.Ranged", "Scale": "metres_to_target", "Scale Step": 1,
                              "Scale Max Steps": 10})),
    Drawback("D3-6", "For 4 seconds after you take a hit, you take 20%-35% more damage", 3,
             "Trigger.OnHit, Stat.Defense.Global",
             (_row(**{"Stat": "damage_taken", "Value Kind": "more", "Value Low": 20, "Value High": 35,
                      "Condition": "seconds_after_hit_taken", "Condition Value": 4}),)),
)


def _drawbacks(book, plan: _Plan) -> None:
    sheet = book["Enchantments"]
    taken: set[int] = set()
    for each in DRAWBACKS:
        found = _rows_where(sheet, NEGATIVES, each.sentence)
        if len(found) > 1:
            raise RulingError(f"Enchantments: {len(found)} rows hold {each.sentence!r}. Nothing was written")
        if found:
            row = found[0]
        else:
            row = _row_after_the_last(sheet, NEGATIVES, taken, (NEGATIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN,
                                                                 NEGATIVE_SET))
            taken.add(row)
        where = f"Enchantments {each.ident}"
        plan.cell(sheet, row, NEGATIVES, each.sentence, f"{where} sentence")
        plan.cell(sheet, row, KIND, DRAWBACK_TYPE, f"{where} type")
        plan.cell(sheet, row, WEIGHT, each.weight, f"{where} weight")
        plan.cell(sheet, row, TAGS, each.tags, f"{where} tags")
        plan.cell(sheet, row, ROLLS_DOWN, None, f"{where} rolls down")
        plan.cell(sheet, row, NEGATIVE_SET, None, f"{where} set")


def _effects(book, plan: _Plan) -> None:
    sheet = book["Enchantment Effects"]
    headers = _headers(sheet)
    key = headers["Enchantment"]
    taken: set[int] = set()
    for each in DRAWBACKS:
        found = _rows_where(sheet, key, each.key)
        if found and len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}, not {len(each.effects)}. "
                              "Nothing was written")
        for index, cells in enumerate(each.effects):
            if found:
                row = found[index]
            else:
                row = _row_after_the_last(sheet, key, taken, tuple(headers.values()))
                taken.add(row)
            values = {"Enchantment": each.key, "Effect": each.sentence, **dict(cells)}
            unknown = set(values) - set(headers)
            if unknown:
                raise RulingError(f"Enchantment Effects has no column {sorted(unknown)}. Nothing was written")
            # EVERY OTHER CELL OF THE ROW STAYS EMPTY, checked, so a row another branch half-wrote is refused.
            for header, column in headers.items():
                plan.cell(sheet, row, column, values.get(header),
                          f"Enchantment Effects {each.ident} ({index + 1}) {header}")


def _plan(book) -> _Plan:
    plan = _Plan()
    _drawbacks(book, plan)
    _effects(book, plan)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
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
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused.

    `take_out_rows` in the base script handles the benefit list only, so the drawbacks are taken out here: each
    drawback's cells F to J and L cleared, and its effect rows deleted."""
    book = openpyxl.load_workbook(path)
    sheet = book["Enchantments"]
    for each in DRAWBACKS:
        found = [row for row in range(2, sheet.max_row + 1)
                 if isinstance(sheet.cell(row, NEGATIVES).value, str)
                 and enchantment_key("Negative", sheet.cell(row, NEGATIVES).value) == each.key]
        if len(found) != 1:
            raise RulingError(f"Enchantments: {len(found)} rows are named {each.key}; cannot take the drawbacks out")
        for column in (NEGATIVES, KIND, WEIGHT, TAGS, ROLLS_DOWN, NEGATIVE_SET):
            sheet.cell(found[0], column).value = None
    effects = book["Enchantment Effects"]
    column = _headers(effects)["Enchantment"]
    gone = []
    for each in DRAWBACKS:
        found = _rows_where(effects, column, each.key)
        if len(found) != len(each.effects):
            raise RulingError(f"Enchantment Effects: {len(found)} rows hold {each.key}; cannot take the drawbacks out")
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
