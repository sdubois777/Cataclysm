"""The Ravager's six new capstone options of 2026-12-21, in the workbook and the tree file: apply them, or take them out.

    python tools/apply_ravager_capstones_2026_12_22.py            # write the rows and the sentences into docs/
    python tools/apply_ravager_capstones_2026_12_22.py --check    # say whether docs/ holds them; exit 1 if not

WHAT IT WRITES. The six sentences the owner approved on 2026-12-21 ("Yes, all three"), in
`docs/Ravager_Class_Tree_Final.json`, and the rows behind them in the "Passive Effects" sheet: eight rows change in place
and five are added below the sheet's last one. Afterwards run `tools/generate_datatables.py`. `docs/DECISIONS.md` has the
record.

A ROW IS FOUND BY WHAT IT HOLDS, WHOLE, so this works on a newer workbook. It is refused, with nothing written, when a row
is there neither as it was nor as it becomes, or more than once. A second run changes nothing.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. The copies those tests compare with
(`tools/tests/without_the_every_point_pays_batch.py` and its siblings) take this one out first, because it is the latest.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

DOCS = pathlib.Path(__file__).resolve().parents[1] / "docs"
BOOK = "All_Things_Cataclysm.xlsx"
TREE = "Ravager_Class_Tree_Final.json"
#: Each option's sentence before and after, in the order of the tree file. Each must occur exactly once.
WORDS: tuple[tuple[str, str], ...] = (
    # NEVER LETS GO.
    ("Enemies you hit are Crippled for 4 seconds, and your attacks deal 20% more damage to Crippled "
     "enemies.",
     "Enemies you hit are Crippled for 4 seconds. When you walk away from an enemy within 4 metres that "
     "carries your Cripple, it is dragged along at the same distance, unless it is preparing an attack "
     "marked on the ground. A Movement skill leaves it behind."),
    # HEADLONG.
    ("+25% increased Movement Speed. Your first melee attack after moving 5 metres deals 50% more damage.",
     "Each melee attack reaches 1 metre further for every 2 metres you have moved on foot since your last "
     "one, up to 5 metres. Movement skills get no extra reach."),
    # RENDERING BLOWS.
    ("Every third melee hit on the same enemy removes 20% of its Armor for 6 seconds.",
     "Every third melee hit on the same enemy removes half its Armor for 6 seconds, and for those 6 "
     "seconds you have that Armor yourself."),
    # LONG HOLD.
    ("Killing an enemy restores 1% of your maximum health for each enemy within 4 metres of you.",
     "While an enemy is within 4 metres of you, half of what each hit would take from your health is held "
     "back, up to half your maximum health. Each kill removes held-back damage worth 2% of your maximum "
     "health for every enemy within 4 metres. Once no enemy is that close, the rest is taken from you over"
     " 4 seconds, and that can kill you."),
    # THRONGED.
    ("Your Ultimate costs 5 less Fervour for each enemy within 4 metres of you when you use it.",
     "Your Ultimate's cooldown no longer runs down by itself. Once the Ultimate has ended, every enemy "
     "within 4 metres of you takes half a second off it each second, up to 3 seconds for six enemies or "
     "more."),
    # NOTHING STOPS IT.
    ("A single hit that would kill you leaves you at 1 health instead, and you take no damage for 2 "
     "seconds. This happens no more than once every 20 seconds.",
     "If your Ultimate is ready and you can pay for it, a single hit that would kill you uses it at once "
     "instead: you are left at 1 health and take no damage for 3 seconds."),
)

SHEET = "Passive Effects"
NEAR = {"Scale": "enemies_in_reach", "Scale Step": 1, "Reach Metres": 4}


def row(tier, option, name, stat, value, kind="flat", **more):
    more = {key.replace("_", " "): held for key, held in more.items()}
    return {"Node": f"Ravager_capstone_{tier}", "Stat": stat, "Value Kind": kind, "Value Per Point": value,
            "Option": option, "Node Name": name, **more}


#: (the row as it was, the row as it becomes)
CHANGED = [
    (row(25, 3, "Headlong", "movement_speed", 25, "increased"),
     row(25, 3, "Headlong", "melee_reach_metres", 1, Required_Tags="Type.Melee", Scale="metres_moved_since_melee_attack",
         Scale_Step=2, Scale_Max_Steps=5)),
    (row(25, 3, "Headlong", "attack_damage", 50, "more", Required_Tags="Type.Melee", Condition="metres_moved_before_attack",
         Condition_Value=5),
     row(25, 2, "Never Lets Go", "enemies_with_your_cripple_dragged_within_metres", 4)),
    (row(100, 2, "Thronged", "ultimate_fervour_cost_reduction", 5, **NEAR),
     row(100, 2, "Thronged", "ultimate_cooldown_stands_still", 1)),
    (row(50, 3, "Long Hold", "health_restored_on_kill_at_no_cost", 1, **NEAR),
     row(50, 3, "Long Hold", "damage_held_while_enemies_near_percent", 50)),
    (row(25, 2, "Never Lets Go", "attack_damage", 20, "more", Condition="target_carries_cripple"),
     row(50, 1, "Rendering Blows", "armor", 1, Scale="armour_taken_from_enemies", Scale_Step=1)),
    (row(200, 3, "Nothing Stops It", "lethal_hit_survived_every_seconds", 20),
     row(200, 3, "Nothing Stops It", "lethal_hit_uses_ultimate", 1)),
    (row(200, 3, "Nothing Stops It", "damage_immunity_after_lethal_hit_seconds", 2),
     row(200, 3, "Nothing Stops It", "damage_immunity_after_lethal_hit_seconds", 3)),
    (row(50, 1, "Rendering Blows", "third_melee_hit_armour_removed_percent", 20),
     row(50, 1, "Rendering Blows", "third_melee_hit_armour_removed_percent", 50)),
]
ADDED = [
    row(50, 3, "Long Hold", "damage_held_within_metres", 4),
    row(50, 3, "Long Hold", "damage_held_most_health_percent", 50),
    row(50, 3, "Long Hold", "damage_held_released_seconds", 4),
    row(50, 3, "Long Hold", "damage_held_removed_on_kill_health_percent", 2),
    row(100, 2, "Thronged", "ultimate_cooldown_taken_off_per_second", 0.5, **NEAR, Scale_Max_Steps=6),
]


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


def _held(sheet) -> tuple[dict[str, int], dict[int, dict]]:
    """Each column's number by its name, and what each row holds, by row number."""
    header = [cell.value for cell in sheet[1]]
    at = {name: index + 1 for index, name in enumerate(header) if name}
    wanted = {key for pair in CHANGED for held in pair for key in held} | {key for held in ADDED for key in held}
    for name in wanted:
        if header.count(name) != 1:
            raise EditError(f"{SHEET!r} has {header.count(name)} columns called {name!r}")
    rows: dict[int, dict] = {}
    for cells in sheet.iter_rows(min_row=2):
        held = {name: cells[index - 1].value for name, index in at.items() if cells[index - 1].value not in (None, "")}
        if held:
            rows[cells[0].row] = held
    return at, rows


def _where(rows: dict[int, dict], wanted: dict) -> int | None:
    found = [number for number, held in rows.items() if held == wanted]
    if len(found) > 1:
        raise EditError(f"rows {found} all hold {wanted}")
    return found[0] if found else None


def _rewrite(sheet, backwards: bool, check_only: bool = False) -> int:
    """Turn each changed row into its other state; return how many rows changed. Every row is checked before the first is
    written."""
    at, rows = _held(sheet)
    pending = []
    for before, after in CHANGED:
        old, new = (after, before) if backwards else (before, after)
        was, now = _where(rows, old), _where(rows, new)
        if (was is None) == (now is None):
            raise EditError(f"the row to change is at {was} and the row it becomes at {now}: {old}")
        if was is not None:
            pending.append((was, new))
    added = [(_where(rows, row), row) for row in ADDED]
    if backwards and any(number is None for number, _ in added):
        raise EditError("a row the edit added is missing")
    if check_only:
        return len(pending) + sum(number is None for number, _ in added)
    for number, new in pending:
        for name, column in at.items():
            sheet.cell(number, column).value = new.get(name)
    if backwards:
        for number in sorted((number for number, _ in added), reverse=True):
            sheet.delete_rows(number)
        return len(pending) + len(added)
    missing = [row for number, row in added if number is None]
    for number, row in enumerate(missing, start=max(rows) + 1):
        for name, value in row.items():
            sheet.cell(number, at[name]).value = value
    return len(pending) + len(missing)


def _swap(text: str, backwards: bool, where: str) -> str:
    """The tree file's text with every sentence in its other state. A sentence already in it is left alone going forwards."""
    for before, after in WORDS:
        find, put = (f'"description": "{each}"' for each in ((after, before) if backwards else (before, after)))
        if not backwards and text.count(put) == 1:
            continue
        if text.count(find) != 1:
            raise EditError(f"{where}: expected one {find[:80]!r} and found {text.count(find)}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> int:
    """Write the edit into the workbook and the tree file in `folder`; return how many rows and sentences it changed (or
    would change)."""
    tree, workbook = folder / TREE, folder / BOOK
    text = tree.read_bytes().decode("utf-8")
    new_text = _swap(text, backwards=False, where=str(tree))
    book = openpyxl.load_workbook(workbook)
    rows = _rewrite(book[SHEET], backwards=False, check_only=check_only)
    sentences = sum(text.count(f'"description": "{before}"') for before, _ in WORDS)
    if not check_only:
        if rows:
            book.save(workbook)
        if sentences:
            tree.write_bytes(new_text.encode("utf-8"))
    return rows + sentences


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the workbook's rows, and the tree file in `folder`, back as they were before the edit."""
    tree = folder / TREE
    text = _swap(tree.read_bytes().decode("utf-8"), backwards=True, where=str(tree))
    book = openpyxl.load_workbook(workbook)
    _rewrite(book[SHEET], backwards=True)
    book.save(workbook)
    tree.write_bytes(text.encode("utf-8"))


def sentence_now(sentence: str) -> str:
    """`sentence`, as an earlier script wrote it, as the repository holds it: this edit's own where it rewrote it."""
    return dict(WORDS).get(sentence, sentence)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if docs/ lacks the edit")
    args = parser.parse_args(argv)
    try:
        changed = apply(check_only=args.check)
    except EditError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    print(f"{changed} rows and sentences {'to write' if args.check else 'written'}")
    return 1 if (args.check and changed) else 0


if __name__ == "__main__":
    sys.exit(main())
