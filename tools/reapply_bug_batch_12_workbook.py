"""Bug batch 12 in the workbook, 2026-12-23: the bleeding rule (issue #2929), the ranged weapons' reach (#2948) and what
Funereal Procession does (#3025).
`docs/DECISIONS.md` has an entry for each.

    python tools/reapply_bug_batch_12_workbook.py            # write, then run tools/generate_datatables.py
    python tools/reapply_bug_batch_12_workbook.py --check    # say what would change, write nothing

WHY A SCRIPT: `docs/All_Things_Cataclysm.xlsx` is a binary git cannot merge, so whichever workbook the joined branch holds,
this is run on it and redoes these cells and nothing else.

WHAT IT WRITES:

- DOTS, BLEED'S DESCRIPTION: a bleed always ticks, and deals double damage while its target moves. The owner, 2026-11-25:
  "Correction, bleeds still tick, their magnitude increases against moving targets though".
- WEAPON SKILLS, SKILL DESCRIPTION of Severing Rush, which said that a Bleed hurts only while its victim moves.
- WEAPON SKILLS, the damage of the Heavy skills that the damage method (`tools/skill_damage.py`) now gives another figure,
  because a bleed is worth more: nine skills, by one to four points of about 300. Two of them lay no bleed (Searing Lash
  and Wild Lash): the method keeps two skills from stating one figure, and theirs move with it. ASKED OF THE METHOD AND NOT WRITTEN HERE,
  so a joined workbook with more Heavy skills gets the figures of its own rows.
- DUNGEON MODIFIERS, the words of Funereal Procession: six Boss pole-bearers and a coffin, in place of a line that burned
  and feared whoever it touched.
- WEAPON SKILLS, Requiem and Grave Return: more damage for the Death Wand's two weakest skills (#3019).
- WEAPON MESHES, MESH of the Wand and the Whip: our own two models, in place of None (#3180).
- ITEM BASES, BASIC SHAPE PARAMS of the Staff, the Wand and the two Crossbows: how far their basic attack reaches.

Cells are found by what they hold, never by position. It refuses a cell that holds neither the old nor the new, reads the file back
and refuses if any other cell changed. Run on a workbook that already holds the edit, it finds nothing to write.
"""

from __future__ import annotations

import argparse
import math
import pathlib
import subprocess
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import skill_damage  # noqa: E402
from reapply_skill_damage_workbook import refuse_what_a_save_would_lose, snapshot, with_param  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

#: (the sheet, how the cell starts (either of two ways where the change is at its start), the words before, the words after).
#: Each sheet has ONE cell that starts so.
TEXTS = (
    ("DoTs", "Bleed: ",
     "Deals a base of 20 damage a second for 5 seconds, and ticks only while the affected target is moving, stopping "
     "after 4 seconds of movement.",
     "Deals a base of 20 damage a second for 5 seconds, and double damage while the affected target is moving."),
    ("Weapon Skills", "Rush 12 meters through everything in your way,",
     "A Bleed hurts only while its victim moves, so whatever chases you pays for it.",
     "A Bleed deals double damage while its victim moves, so whatever chases you pays more for it."),
    ("Dungeon Modifiers", ("A slow-moving line of spectral pallbearers", "Six Boss pole-bearers carry a coffin"),
     "A slow-moving line of spectral pallbearers moves through the dungeon; contact causes heavy damage and fear.",
     "Six Boss pole-bearers carry a coffin across the floor to the way out, and harm nobody until one of them is struck. "
     "If they reach it, those still alive do it again on the next floor. The coffin cannot be damaged until all six are "
     "dead. Each bearer and the coffin always drop items of high rarity, once in the dungeon."),
)

#: The Death Wand's two skills that deal more (#3019): the skill, its Damage Percent before (None: the slot's own) and after, and
#: the mana by the cost method, the words and the Shape Params that follow it, each before and after. The words are what a player
#: reads. Requiem's mana and cooldown stay as they are, below the method's (`STATED_BELOW_THE_METHOD` in test_skill_costs.py).
STRONGER = (
    ("Requiem", 250, 400, None,
     ("for 250% weapon damage, 1% more for every Fervour spent, to at most 700%,",
      "for 400% weapon damage, 1% more for every Fervour spent, to at most 1100%,"),
     ("MaxDamagePercent=700", "MaxDamagePercent=1100")),
    ("Grave Return", None, 150, (17, 22),
     ("As you arrive it bursts, throwing every enemy", "As you arrive it bursts for 150% weapon damage, throwing every enemy"),
     None),
)

#: How far each ranged weapon's basic attack reaches: (the base's name, the words before, the words after).
REACHES = (
    ("Staff", "Range=7.2;", "Range=12;"),
    ("Wand", "Range=8.4;", "Range=12;"),
    ("Crossbow", "Range=10;", "Range=14;"),
    ("Two-Handed Crossbow", "Range=12;", "Range=14;"),
)

#: Our own models for the two weapons that drew nothing: the base's name and the mesh. Scale 1 and a grip of nought stand already.
MODELS = (
    ("Wand", "/Game/Models/Weapons/SM_Weapon_Wand"),
    ("Whip", "/Game/Models/Weapons/SM_Weapon_Whip"),
)

#: What the damage method counted for a bleed's movement until this change: half its ticks, and none doubled.
WORTH_BEFORE = 0.5

#: THE SPREAD A ROLL KEEPS around the method's figure, as shares of it (ruled Q5 of 2026-12-03: Wild Lash rolled 50 to 450
#: around 250). Not read from the row, whose two whole numbers move the spread a little at each rewriting.
RULED_SPREAD = {"Wild Lash": (0.2, 1.8)}


class ApplyError(RuntimeError):
    """The workbook does not hold what this expects."""


def columns(sheet) -> dict[object, int]:
    return {cell.value: cell.column for cell in sheet[1] if cell.value is not None}


def method_figures(rows: list[skill_damage.Row], worth: float | None = None) -> dict[str, skill_damage.Figure]:
    """The method's figure for each skill it sets; `worth` in place of what it counts for a bleed today."""
    today = skill_damage.BLEED_WORTH_OF_MOVEMENT
    try:
        if worth is not None:
            skill_damage.BLEED_WORTH_OF_MOVEMENT = worth
        found: dict[str, skill_damage.Figure] = {}
        for slot in skill_damage.BATCH_SLOTS:
            found.update(skill_damage.figures(rows, slot))
        return found
    finally:
        skill_damage.BLEED_WORTH_OF_MOVEMENT = today


def rolled(figure: skill_damage.Figure) -> tuple[int, int]:
    """The lowest and the highest a rolling skill states, in whole percent."""
    low, high = RULED_SPREAD[figure.name]
    return math.floor(figure.damage * low + 0.5), math.floor(figure.damage * high + 0.5)


def plan(book) -> dict[tuple[str, int, int], object]:
    """Every cell to write, by sheet, row and column, with its new value."""
    refuse_what_a_save_would_lose(book)
    writes: dict[tuple[str, int, int], object] = {}
    for name, starts, old, new in TEXTS:
        cells = [cell for row in book[name].iter_rows() for cell in row
                 if isinstance(cell.value, str) and cell.value.startswith(starts)]
        if len(cells) != 1:
            raise ApplyError(f"{len(cells)} cells of {name} start with {starts!r}")
        text = cells[0].value
        if text.count(new) == 1:
            continue
        if text.count(old) != 1:
            raise ApplyError(f"{name} holds neither text: {text}")
        writes[name, cells[0].row, cells[0].column] = text.replace(old, new)

    sheet = book["Item Bases"]
    at = columns(sheet)
    for base, old, new in REACHES:
        rows_of_it = [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, at["Base Name"]).value == base]
        if len(rows_of_it) != 1:
            raise ApplyError(f"Item Bases has {len(rows_of_it)} rows called {base!r}")
        cell = sheet.cell(rows_of_it[0], at["Basic Shape Params"])
        if cell.value.startswith(new):
            continue
        if not cell.value.startswith(old):
            raise ApplyError(f"{base} reaches neither {old} nor {new}: {cell.value}")
        writes["Item Bases", cell.row, cell.column] = new + cell.value[len(old):]

    sheet = book["Weapon Meshes"]
    at = columns(sheet)
    for base, mesh in MODELS:
        rows_of_it = [row for row in range(2, sheet.max_row + 1) if sheet.cell(row, at["Base Name"]).value == base]
        if len(rows_of_it) != 1:
            raise ApplyError(f"Weapon Meshes has {len(rows_of_it)} rows called {base!r}")
        cell = sheet.cell(rows_of_it[0], at["Mesh"])
        if cell.value == mesh:
            continue
        if cell.value != "None":
            raise ApplyError(f"{base} already draws {cell.value}")
        writes["Weapon Meshes", cell.row, cell.column] = mesh

    sheet = book["Weapon Skills"]
    at = columns(sheet)
    held: dict[str, tuple[int, float | None]] = {}
    rows = []
    for row in range(2, sheet.max_row + 1):
        name, slot, shape, params, damage, use_time, weapon = (
            sheet.cell(row, at[column]).value for column in
            ("Skill Name", "Slot", "Shape", "Shape Params", "Damage Percent", "Use Time", "Weapon Type"))
        if not name:
            continue
        stated = None if damage in (None, "") else float(damage)
        held[name] = (row, stated)
        rows.append(skill_damage.Row(name, slot or "", shape or "", params or "", stated,
                                     None if use_time in (None, "") or float(use_time) <= 0.0 else float(use_time),
                                     weapon or ""))
    for name, old, new, mana, words, params in STRONGER:
        row, stated = held[name]
        if stated not in (old, new):
            raise ApplyError(f"{name} states {stated}, neither {old} nor {new}")
        if stated != new:
            writes["Weapon Skills", row, at["Damage Percent"]] = new
        if mana is not None:
            costs = sheet.cell(row, at["Mana Cost"]).value
            if costs not in mana:
                raise ApplyError(f"{name} costs {costs} mana, neither {mana[0]} nor {mana[1]}")
            if costs != mana[1]:
                writes["Weapon Skills", row, at["Mana Cost"]] = mana[1]
        for column, pair in (("Skill Description", words), ("Shape Params", params)):
            text = sheet.cell(row, at[column]).value
            if pair is None or text.count(pair[1]) == 1:
                continue
            if text.count(pair[0]) != 1:
                raise ApplyError(f"{name}'s {column} holds neither text: {text}")
            writes["Weapon Skills", row, at[column]] = text.replace(*pair)

    before = method_figures(rows, WORTH_BEFORE)
    for name, figure in method_figures(rows).items():
        row, stated = held[name]
        if figure.roll is not None:
            # A SKILL THAT ROLLS ITS DAMAGE states the lowest and the highest in its Shape Params and in its words.
            (least, most), (was_least, was_most) = rolled(figure), rolled(before[name])
            params = sheet.cell(row, at["Shape Params"]).value
            now = with_param(with_param(params, "DamageRollMin", least), "DamageRollMax", most)
            if now == params:
                continue
            words = sheet.cell(row, at["Skill Description"]).value
            said = f"{was_least}% to {was_most}%"
            if words.count(said) != 1 or with_param(with_param(params, "DamageRollMin", was_least),
                                                    "DamageRollMax", was_most) != params:
                raise ApplyError(f"{name} does not roll {said} before this change: {params}; {words}")
            writes["Weapon Skills", row, at["Shape Params"]] = now
            writes["Weapon Skills", row, at["Skill Description"]] = words.replace(said, f"{least}% to {most}%")
            continue
        if stated is None or stated == figure.damage:
            continue
        if stated != before[name].damage:
            raise ApplyError(f"{name} states {stated:g}, and the method gives {before[name].damage} before this change "
                             f"and {figure.damage} after it")
        writes["Weapon Skills", row, at["Damage Percent"]] = figure.damage
    return writes


def apply(path: pathlib.Path) -> dict[tuple[str, int, int], object]:
    book = openpyxl.load_workbook(path)
    before = snapshot(book)
    writes = plan(book)
    if not writes:
        return writes
    for (sheet, row, column), value in writes.items():
        book[sheet].cell(row, column).value = value
    book.save(path)
    after = snapshot(openpyxl.load_workbook(path))
    changed = {key for key in before.keys() | after.keys() if before.get(key) != after.get(key)}
    if changed != set(writes):
        raise ApplyError(f"the save changed {sorted(changed - set(writes))} and missed {sorted(set(writes) - changed)}")
    return writes


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    parser.add_argument("--no-generate", action="store_true")
    args = parser.parse_args(argv)
    if args.check:
        writes = plan(openpyxl.load_workbook(args.workbook))
    else:
        writes = apply(args.workbook)
    for (sheet, row, column), value in writes.items():
        print(f"{sheet}, row {row}, column {column}: ...{str(value)[-110:]}")
    print(f"{len(writes)} cells {'would change' if args.check else 'written'}")
    if writes and not args.check and not args.no_generate:
        subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "generate_datatables.py")], check=True)
    return 1 if args.check and writes else 0


if __name__ == "__main__":
    raise SystemExit(main())
