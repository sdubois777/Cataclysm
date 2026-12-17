"""Write the Heavy cooldown rows of 2026-12-16 into the design workbook: five enchantments and one passive node that
reset, cut or added charges to a Heavy skill's cooldown give Heavy skills attack speed or damage instead.

    python tools/apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py
    python tools/apply_heavy_cooldown_rows_to_attack_speed_2026_12_16.py --check

THE OWNER, 2026-12-16, chose "No cooldown, slower swing (Recommended)": Heavy skills lose their cooldowns, each takes
longer to use than a basic attack, attack speed shortens that time, and the enchantments and nodes that reset or cut
Heavy cooldowns are rewritten. This script is that last part, the first of the two pull requests; the cooldowns
themselves go in the second. The coordinating session approved each new meaning on 2026-12-16, and approved the
mechanisms the same day: rows 358 and 365 grant the speed by an own stack on their event, with no new condition, and
row 746 grants it on Recoil Dash's use alone through the new Event Tags column.

    Row  Before                                                   After
    358  "Blocking an attack has a 20%-40% chance to reset your   "Blocking an attack grants your heavy attack 20%-40%
          heavy attack cooldown"                                    increased attack speed for 3 seconds"
    361  "Hitting a staggered enemy resets your heavy attack      "Your heavy attack deals 25% more damage to staggered
          cooldown"                                                 enemies" (two rows: attacks and spells)
    365  "Your heavy attack cooldown is reduced by 1-2 seconds    "Critical strikes grant your heavy attack 10%-20%
          each time you land a critical strike"                     increased attack speed for 3 seconds"
    377  "Your heavy attack has 1-2 additional charges"           "Your heavy attack has 10%-20% increased attack speed"
    746  "Using Recoil Dash resets your heavy attack's cooldown"  "Using Recoil Dash grants your heavy attack 30% increased
                                                                    attack speed for 3 seconds"
    Wind Up (Ravager_basic_b_c0) "+3% Cooldown Reduction per point for Heavy skills."
                              -> "+3% increased Attack Speed per point for Heavy skills."

"YOUR HEAVY ATTACK" IS THE SLOT, as the other Heavy enchantments say it ("Your heavy attack deals 30%-60% increased
damage"): every skill tagged `Slot.Heavy`, spells included. So row 361 is two effect rows, `attack_damage` and
`spell_damage`, as "Staggered enemies take 20%-35% increased damage" is, and four Heavy skills are spells (Malefice,
Hungering Soul, Compel, Marrow Lance).

THE TIMED ROWS ARE OWN STACKS, as "Critical strikes grant a stack of power increasing all damage by 3%-5% for 5
seconds, up to 5 stacks" is: Scale `own_stacks`, a step and a cap of 1, Stack Seconds 3, and the event in Action Event.
The Required Tags (`Slot.Heavy`) scope the speed and not the grant, so every block or critical strike grants it.
Row 746 needs its grant scoped to Recoil Dash, so it writes Recoil Dash's three tags in the new EVENT TAGS column, which
this script adds after Removes Tags; `CataclysmItem.cpp` hands them to the stack action that `PoolActionAllowed` judges.

ROW 746 IS ALSO WRITTEN IN `apply_war_skill_enchantments_batch1_2026_12_09.py` (WAR-2HXB-M-6), the script that first
wrote it, as Shield Bash's reword of 2026-12-10 was written into its own script: that script's test checks that the
repository's workbook holds what it writes. So `take_out` here leaves row 746 and the Event Tags column alone, as that
script now states them, and takes out the rest.

THE NODE'S SENTENCE IS IN `docs/Ravager_Class_Tree_Final.json`, which this script writes too, byte for byte except the
sentence.

A REWORD, SO EACH CELL MUST HOLD THE OLD VALUE OR THE NEW ONE. The old value is written over, the new one is left
alone, and anything else is refused and nothing is saved. AFTER SAVING, IT READS THE WORKBOOK BACK and plans again,
and refuses unless that plan writes nothing. `--check` writes nothing and exits 1 when anything would be written; exit
2 is a refusal. `take_out` puts a copy back as it was, for tests.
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

from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _headers,
    enchantment_key,
)

#: The column this script adds to the Enchantment Effects sheet, and the one it goes after.
EVENT_TAGS = "Event Tags"
EVENT_TAGS_AFTER = "Removes Tags"

#: The tags of Recoil Dash, War's two-handed crossbow movement skill, which alone grants row 746's speed.
RECOIL_DASH = "Item.Weapon.2HCrossbow, Element.War, Slot.Movement"

HEAVY = "Slot.Heavy"
#: How long each timed row's speed lasts, in seconds; each sentence says "for 3 seconds".
SECONDS = 3


@dataclass(frozen=True)
class Reword:
    """One enchantment's sentence, before and after."""

    before: str
    after: str

    @property
    def key_before(self) -> str:
        return enchantment_key("Positive", self.before)

    @property
    def key_after(self) -> str:
        return enchantment_key("Positive", self.after)


BLOCK = Reword("Blocking an attack has a 20%-40% chance to reset your heavy attack cooldown",
               "Blocking an attack grants your heavy attack 20%-40% increased attack speed for 3 seconds")
STAGGERED = Reword("Hitting a staggered enemy resets your heavy attack cooldown",
                   "Your heavy attack deals 25% more damage to staggered enemies")
CRITICAL = Reword("Your heavy attack cooldown is reduced by 1-2 seconds each time you land a critical strike",
                  "Critical strikes grant your heavy attack 10%-20% increased attack speed for 3 seconds")
CHARGES = Reword("Your heavy attack has 1-2 additional charges",
                 "Your heavy attack has 10%-20% increased attack speed")
RECOIL = Reword("Using Recoil Dash resets your heavy attack's cooldown",
                "Using Recoil Dash grants your heavy attack 30% increased attack speed for 3 seconds")

REWORDS = (BLOCK, STAGGERED, CRITICAL, CHARGES, RECOIL)

#: The rewords `take_out` puts back. Row 746 is the batch 1 script's now; see the module's docstring.
TAKEN_OUT = (BLOCK, STAGGERED, CRITICAL, CHARGES)

#: Every Enchantment Effects column a row below may write. A cell not named for a row must be empty before and after.
COLUMNS = ("Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Condition", "Scale", "Scale Step",
           "Action", "Action Event", "Scale Max Steps", "Stack Seconds", EVENT_TAGS)


def _own_stack(low: float, high: float, event: str, event_tags: str | None = None) -> dict[str, object]:
    """A stat row raising Heavy skills' attack speed for `SECONDS` after `event`, as one own stack."""
    return {"Stat": "attack_speed", "Value Kind": "increased", "Value Low": low, "Value High": high,
            "Required Tags": HEAVY, "Scale": "own_stacks", "Scale Step": 1, "Scale Max Steps": 1,
            "Stack Seconds": SECONDS, "Action Event": event, EVENT_TAGS: event_tags}


def _more_to_staggered(stat: str) -> dict[str, object]:
    return {"Stat": stat, "Value Kind": "more", "Value Low": 25, "Value High": 25, "Required Tags": HEAVY,
            "Condition": "target_is_staggered"}


@dataclass(frozen=True)
class EffectRow:
    """One effect row: its enchantment, what the row held before (None for a row this script adds), and after."""

    reword: Reword
    before: dict[str, object] | None
    after: dict[str, object]

    def cells(self) -> dict[str, tuple[object, object]]:
        """Every column in `COLUMNS`, (before, after); an absent value is None."""
        before = self.before or {}
        return {column: (before.get(column), self.after.get(column)) for column in COLUMNS}


EFFECT_ROWS = (
    EffectRow(BLOCK, {"Value Low": 20, "Value High": 40, "Action": "cooldown_reset_heavy", "Action Event": "block"},
              _own_stack(20, 40, "block")),
    EffectRow(STAGGERED, {"Value Low": 100, "Value High": 100, "Condition": "target_is_staggered",
                          "Action": "cooldown_reset_heavy", "Action Event": "hit_dealt"},
              _more_to_staggered("attack_damage")),
    # THE SPELL HALF, A ROW THIS SCRIPT ADDS, directly under the attack half, so every row after it keeps its order.
    EffectRow(STAGGERED, None, _more_to_staggered("spell_damage")),
    EffectRow(CRITICAL, {"Value Low": 1, "Value High": 2, "Action": "cooldown_reduce_heavy",
                         "Action Event": "critical_strike"},
              _own_stack(10, 20, "critical_strike")),
    EffectRow(CHARGES, {"Stat": "skill_charges_bonus", "Value Kind": "flat", "Value Low": 1, "Value High": 2,
                        "Required Tags": HEAVY},
              {"Stat": "attack_speed", "Value Kind": "increased", "Value Low": 10, "Value High": 20,
               "Required Tags": HEAVY}),
    EffectRow(RECOIL, {"Value Low": 100, "Value High": 100, "Required Tags": RECOIL_DASH,
                       "Action": "cooldown_reset_heavy", "Action Event": "skill_use"},
              _own_stack(30, 30, "skill_use", RECOIL_DASH)),
)

#: Wind Up, the Ravager node, on the Passive Effects sheet and in its tree file.
WIND_UP = "Ravager_basic_b_c0"
WIND_UP_CELLS = (("Stat", "cooldown_reduction", "attack_speed"), ("Value Kind", "flat", "increased"))
WIND_UP_TREE = "Ravager_Class_Tree_Final.json"
WIND_UP_BEFORE = "+3% Cooldown Reduction per point for Heavy skills."
WIND_UP_AFTER = "+3% increased Attack Speed per point for Heavy skills."


def _empty(value: object) -> object:
    return None if value == "" else value


class _Plan:
    """The writes a run would make, collected before any is made, and the report."""

    def __init__(self) -> None:
        self.writes: list[tuple[object, int, int, object]] = []
        #: (sheet, row) under which a row must be inserted before the writes can be made.
        self.inserts: list[tuple[object, int]] = []
        self.tree: tuple[pathlib.Path, bytes] | None = None
        self.report: list[str] = []

    def reword(self, sheet, row: int, column: int, before: object, after: object, where: str) -> None:
        current = _empty(sheet.cell(row, column).value)
        if current == after:
            return
        if current == before:
            self.writes.append((sheet, row, column, after))
            self.report.append(f"{where}: {before!r} -> {after!r}")
            return
        raise RulingError(f"{where} is {current!r}, neither {before!r} nor {after!r}. Nothing was written")

    @property
    def pending(self) -> int:
        return len(self.writes) + len(self.inserts) + (1 if self.tree else 0)


def _one_row(sheet, where: str, matches) -> int | None:
    found = [row for row in range(2, sheet.max_row + 1) if matches(row)]
    if len(found) > 1:
        raise RulingError(f"{where}: {len(found)} rows match; expected one. Nothing was written")
    return found[0] if found else None


def _event_tags_column(sheet, plan: _Plan, backwards: bool) -> int | None:
    """The Event Tags column; planned in after Removes Tags going forwards. None going backwards when it is absent."""
    headers = _headers(sheet)
    if EVENT_TAGS in headers:
        return headers[EVENT_TAGS]
    if backwards:
        return None
    if EVENT_TAGS_AFTER not in headers:
        raise RulingError(f"Enchantment Effects has no {EVENT_TAGS_AFTER!r} column. Nothing was written")
    column = headers[EVENT_TAGS_AFTER] + 1
    if any(_empty(sheet.cell(row, column).value) is not None for row in range(1, sheet.max_row + 1)):
        raise RulingError(f"Enchantment Effects column {column}, after {EVENT_TAGS_AFTER!r}, is not empty. "
                          "Nothing was written")
    plan.writes.append((sheet, 1, column, EVENT_TAGS))
    plan.report.append(f"Enchantment Effects: column {column} {EVENT_TAGS!r} added")
    return column


def _plan(book, trees: pathlib.Path | None, backwards: bool = False,
          rewords: tuple[Reword, ...] = REWORDS) -> _Plan:
    """Every write, forwards (the ruling) or backwards (`take_out`, which passes `TAKEN_OUT`)."""
    plan = _Plan()

    sheet = book["Enchantments"]
    positives = _headers(sheet)["Positives"]
    for each in rewords:
        before, after = (each.after, each.before) if backwards else (each.before, each.after)
        row = _one_row(sheet, f"Enchantments {each.before!r}",
                       lambda r, b=before, a=after: sheet.cell(r, positives).value in (b, a))
        if row is None:
            raise RulingError(f"Enchantments: no row holds {before!r} or {after!r}. Nothing was written")
        plan.reword(sheet, row, positives, before, after, f"Enchantments row {row}")

    effects = book["Enchantment Effects"]
    event_tags = _event_tags_column(effects, plan, backwards)
    headers = _headers(effects)
    if event_tags is not None:
        headers[EVENT_TAGS] = event_tags
    key, stat = headers["Enchantment"], headers["Stat"]
    attack_half: int | None = None
    for each in EFFECT_ROWS:
        if each.reword not in rewords:
            continue
        names = (each.reword.key_before, each.reword.key_after)
        is_spell_half = each.before is None
        wanted = {each.after["Stat"]} if is_spell_half else {(each.before or {}).get("Stat"), each.after["Stat"]}
        where = f"Enchantment Effects {each.reword.key_after} {each.after['Stat']}"
        row = _one_row(effects, where, lambda r, names=names, wanted=wanted: effects.cell(r, key).value in names
                       and _empty(effects.cell(r, stat).value) in wanted)
        if is_spell_half:
            if backwards:
                if row is not None:
                    plan.inserts.append((effects, -row))
                    plan.report.append(f"Enchantment Effects row {row}: deleted")
                continue
            if row is None:
                if attack_half is None:
                    raise RulingError(f"{where}: the attack half was not found first. Nothing was written")
                plan.inserts.append((effects, attack_half + 1))
                plan.report.append(f"Enchantment Effects row {attack_half + 1}: inserted for the spell half")
                continue
        if row is None:
            raise RulingError(f"{where}: no row found. Nothing was written")
        if each.reword is STAGGERED and not is_spell_half:
            attack_half = row
        # A ROW THIS SCRIPT ADDS WAS EMPTY BEFORE IT, its name and words included.
        cells = {"Enchantment": (None if is_spell_half else each.reword.key_before, each.reword.key_after),
                 "Effect": (None if is_spell_half else each.reword.before, each.reword.after), **each.cells()}
        for column, (before, after) in cells.items():
            if column == EVENT_TAGS and event_tags is None:
                continue
            if backwards:
                before, after = after, before
            plan.reword(effects, row, headers[column], before, after, f"Enchantment Effects row {row} {column}")

    passives = book["Passive Effects"]
    headers = _headers(passives)
    node, pstat = headers["Node"], headers["Stat"]
    olds = {value for column, *values in WIND_UP_CELLS if column == "Stat" for value in values}
    row = _one_row(passives, f"Passive Effects {WIND_UP}",
                   lambda r: passives.cell(r, node).value == WIND_UP and passives.cell(r, pstat).value in olds)
    if row is None:
        raise RulingError(f"Passive Effects: no {WIND_UP} row on {sorted(olds)}. Nothing was written")
    for column, before, after in WIND_UP_CELLS:
        if backwards:
            before, after = after, before
        plan.reword(passives, row, headers[column], before, after, f"Passive Effects row {row} {column}")

    if trees is not None:
        before, after = (WIND_UP_AFTER, WIND_UP_BEFORE) if backwards else (WIND_UP_BEFORE, WIND_UP_AFTER)
        path = trees / WIND_UP_TREE
        raw = path.read_bytes()
        quoted_before, quoted_after = (f'"{text}"'.encode() for text in (before, after))
        if raw.count(quoted_after) == 1 and quoted_before not in raw:
            pass
        elif raw.count(quoted_before) == 1 and quoted_after not in raw:
            plan.tree = (path, raw.replace(quoted_before, quoted_after))
            plan.report.append(f"{WIND_UP_TREE}: Wind Up {before!r} -> {after!r}")
        else:
            raise RulingError(f"{WIND_UP_TREE} holds neither exactly one {before!r} nor exactly one {after!r}. "
                              "Nothing was written")
    return plan


def _write(path: pathlib.Path, trees: pathlib.Path | None, backwards: bool, check_only: bool,
           rewords: tuple[Reword, ...] = REWORDS) -> list[str]:
    book = openpyxl.load_workbook(path)
    plan = _plan(book, trees, backwards, rewords)
    if plan.pending and not check_only:
        # THE ROW IS INSERTED OR DELETED FIRST, and the cells planned again on the sheet as it then stands, so that no
        # planned row number points at a row the insertion moved.
        for sheet, row in plan.inserts:
            if row > 0:
                # THE NEW ROW IS NAMED AT ONCE, so that planning again finds it as the spell half; every other cell of
                # it is planned from empty.
                sheet.insert_rows(row)
                headers = _headers(sheet)
                sheet.cell(row, headers["Enchantment"]).value = STAGGERED.key_after
                sheet.cell(row, headers["Stat"]).value = "spell_damage"
            else:
                sheet.delete_rows(-row)
        if plan.inserts:
            report = plan.report
            plan = _plan(book, trees, backwards, rewords)
            plan.report = report
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        if plan.tree:
            plan.tree[0].write_bytes(plan.tree[1])
        # READ BACK: a fresh load of the saved files must need nothing more.
        again = _plan(openpyxl.load_workbook(path), trees, backwards, rewords)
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
    """Write the rows and the node's sentence; return the report. The last line says whether anything was or would
    be written. `trees` is the folder holding the class tree files; None leaves them alone."""
    return _write(path, trees, backwards=False, check_only=check_only)


def take_out(path: pathlib.Path, trees: pathlib.Path | None = None) -> list[str]:
    """Put a workbook (and, given `trees`, the Ravager's tree file) back as they stood before this script, for tests,
    except row 746 and the Event Tags column, which the batch 1 script now writes. A copy that does not hold this
    script's rows is refused, as the other scripts' `take_out` refuses a copy missing what it takes out."""
    if not _plan(openpyxl.load_workbook(path), trees, backwards=True, rewords=TAKEN_OUT).pending:
        raise RulingError(f"{path.name} does not hold the Heavy cooldown rows; cannot take them out")
    return _write(path, trees, backwards=True, check_only=False, rewords=TAKEN_OUT)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--trees", type=pathlib.Path, default=DOCS,
                        help="the folder holding the class tree files")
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
