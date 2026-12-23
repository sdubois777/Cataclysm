"""The Ravager tree edit of 2026-12-21, in three tree files: apply it, or take it out for tests.

    python tools/apply_ravager_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_ravager_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The sentences the owner approved on 2026-12-21: twelve in `docs/Ravager_Class_Tree_Final.json`, one in the
Bulwark's file (Immovable Object, which also answers what the Ravager's two immunities stop) and three in the Shadow's
(whose Fervour "decays" rather than "drains", so that No Ground Given's "Your Fervour does not decay" names it). Each is an
exact piece of text before and after; nothing else in the files changes. The rows behind the sentences are
`tools/reapply_ravager_tree_edit_workbook.py`'s, and `docs/DECISIONS.md` has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken
out, made by `tools/tests/without_the_every_point_pays_batch.py` and its siblings, which take this one out first because
it is the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the
workbook the rows are put back as they were; a workbook that does not yet hold the edit's rows is left as it is.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_ravager_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
RAVAGER = "Ravager_Class_Tree_Final.json"
BULWARK = "Bulwark_Class_Tree_Final.json"
SHADOW = "Shadow_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: The sentence of each node or capstone option, before and after, by tree file.
WORDS: dict[str, tuple[tuple[str, str], ...]] = {
    RAVAGER: (
        # UNBREAKING.
        ("You take 15% less damage while three or more enemies are within 4 metres of you.",
         "While three or more enemies are within 4 metres of you, no single hit can take more than a quarter of your "
         "maximum health. A Boss's hits are not limited."),
        # NOTHING MOVES YOU.
        ("Crowd control effects on you last half as long, and one ends entirely when you kill the enemy that applied it. "
         "While you have 50 or more Fervour, no crowd control can be applied to you.",
         "At 50 or more Fervour, nothing lowers your Movement Speed and no crowd control can be applied to you. At any "
         "Fervour, when any immunity of yours stops an enemy's crowd control, that enemy is stunned for 1 second, unless "
         "it is a Boss."),
        # OVERREACH.
        ("Your melee attacks reach 2 metres further than the skill states.",
         "Your melee attacks reach 2 metres further and pull each enemy they hit to within 2 metres of you. Attacks that "
         "already move enemies get only the reach, and Movement skills get neither."),
        # IN AMONG THEM. "to repeat at once at no cost" until bug batch 10 of 2026-12-23: a repeat starts when the first
        # blow has landed. The sentence docs/ holds now stands here, so `take_out` finds it.
        ("You deal 2% more damage for each enemy within 4 metres of you.",
         "Each enemy within 4 metres of you gives your melee basic attack and melee Heavy skills a 4% chance to repeat at "
         "no cost, up to 40%. A repeat gives no further chance. Heavy skills that hold you in place never "
         "repeat."),
        # UNSTOPPABLE.
        ("You cannot be stunned, slowed, knocked back or knocked down while an enemy is within 4 metres of you.",
         "While an enemy is within 4 metres of you, nothing lowers your Movement Speed and no crowd control can be applied "
         "to you."),
        # FOLLOW THROUGH.
        ("Killing an enemy with a melee attack immediately repeats that attack at no cost, no more than once every 3 "
         "seconds. A minion's kill repeats nothing, having no attack of yours to repeat.",
         "Killing an enemy with a melee attack immediately repeats that attack at no cost, no more than once every 3 "
         "seconds. Kills by a minion, a Movement skill or an attack that holds you in place repeat nothing."),
        # WADE IN (25 POINTS, OPTION 1).
        ("Each enemy within 4 metres of you grants 2% more Attack Damage and 3% increased Armor.",
         "Every second, each enemy within 4 metres of you takes 5% of your weapon damage for each enemy within 4 metres, "
         "up to 50%. This is damage over time, not a hit."),
        # RENDERING BLOWS (50 POINTS, OPTION 1).
        ("Every third melee attack against the same enemy removes 20% of its Armor for 6 seconds.",
         "Every third melee hit on the same enemy removes 20% of its Armor for 6 seconds."),
        # NOTHING WASTED (50 POINTS, OPTION 2).
        ("Damage your Armor and Damage Reduction remove is added to your next melee attack, up to 100% of that attack's "
         "damage.",
         "Damage your Armor and Damage Reduction remove is added to the first blow of your next melee attack, up to 100% of "
         "that blow's damage. That blow uses up all of it, even if the enemy evades."),
        # GROUND DOWN (100 POINTS, OPTION 1).
        ("Enemies within 4 metres of you have 15% reduced Movement Speed and 15% reduced Attack Speed.",
         "Each second an enemy stays within 4 metres of you, it moves and attacks 3% slower, up to 30%. It recovers when it "
         "leaves."),
        # SHOULDER THROUGH (100 POINTS, OPTION 3).
        ("Moving into an enemy pushes it aside and deals your melee damage to it.",
         "Moving into an enemy pushes it aside and deals your melee damage to it, no more than once a second for each enemy. "
         "It does nothing while a Movement skill carries you or while you walk to an enemy you clicked."),
        # NOTHING STOPS IT (200 POINTS, OPTION 3).
        ("You cannot be brought below 1 health by a single hit. When a hit would have done so you take no damage for 2 "
         "seconds, no more than once every 20 seconds.",
         "A single hit that would kill you leaves you at 1 health instead, and you take no damage for 2 seconds. This "
         "happens no more than once every 20 seconds."),
    ),
    BULWARK: (
        # IMMOVABLE OBJECT.
        ("While above 50% health, you are immune to crowd control. Each crowd control effect you are immune to this way "
         "deals damage equal to 3% of your Maximum HP to the enemy that applied it.",
         "While above 50% health, you are immune to crowd control. Each crowd control effect that any immunity of yours "
         "stops deals damage equal to 3% of your Maximum HP to the enemy that applied it."),
    ),
    SHADOW: (
        # FERVOUR, THE STARTING NODE.
        ("Kills generate Fervour: 10 for each enemy you kill, 25 for each Elite or stronger enemy you kill, and 2 for each "
         "critical strike you land. While you have this, Fervour drains at 10 per second once 4 seconds have passed since "
         "your last kill.",
         "Kills generate Fervour: 10 for each enemy you kill, 25 for each Elite or stronger enemy you kill, and 2 for each "
         "critical strike you land. While you have this, Fervour decays at 10 per second once 4 seconds have passed since "
         "your last kill."),
        # MOMENTUM.
        ("Fervour begins to drain 6 seconds after your last kill, rather than 4.",
         "Fervour begins to decay 6 seconds after your last kill, rather than 4."),
        # SIEGE OF ONE.
        ("While you have hit a Boss in the last 2 seconds, Fervour drains 8% slower per point.",
         "While you have hit a Boss in the last 2 seconds, Fervour decays 8% slower per point."),
    ),
}

#: (before, after): exact pieces of each tree file. Each must occur exactly once.
SENTENCES: dict[str, tuple[tuple[str, str], ...]] = {
    tree: tuple((f'"description": "{before}"', f'"description": "{after}"') for before, after in pairs)
    for tree, pairs in WORDS.items()}


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the tree files in `folder`; return whether anything was (or would be) written."""
    written: dict[pathlib.Path, str] = {}
    for tree, sentences in SENTENCES.items():
        path = folder / tree
        text = path.read_bytes().decode("utf-8")
        # A SENTENCE ALREADY WRITTEN IS LEFT ALONE; every other must be found exactly once as it was.
        pending = tuple(pair for pair in sentences if text.count(pair[1]) != 1)
        if pending:
            written[path] = _swap(text, pending, backwards=False, where=str(path))
    # EVERY FILE IS READ AND CHECKED BEFORE THE FIRST IS WRITTEN, so a refusal leaves all three as they were.
    if not check_only:
        for path, text in written.items():
            path.write_bytes(text.encode("utf-8"))
    return bool(written)


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree files in `folder`, and the workbook's rows if it holds them, back as before the edit."""
    for tree, sentences in SENTENCES.items():
        path = folder / tree
        text = path.read_bytes().decode("utf-8")
        path.write_bytes(_swap(text, sentences, backwards=True, where=str(path)).encode("utf-8"))

    backwards = tuple(base.Node(node.key, node.label, node.before[0], node.option, before=(node.rows,))
                      for node in rows.NODES)
    book = openpyxl.load_workbook(workbook)
    effects = base.plan_effects(book[base.EFFECTS_SHEET], backwards, any_tree=True)
    if effects.changed not in (0, len(rows.NODES)):
        raise EditError(f"{effects.changed} of the edit's {len(rows.NODES)} nodes would be taken out; the workbook "
                        f"holds part of the edit")
    if effects.changed:
        base._write(book[base.EFFECTS_SHEET], effects)
        book.save(workbook)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if docs/ lacks the edit")
    args = parser.parse_args(argv)
    try:
        changed = apply(check_only=args.check)
    except EditError as error:
        print(f"Refused: {error}", file=sys.stderr)
        return 2
    print(("would write" if args.check else "wrote") + " the edit" if changed else "docs/ already holds the edit")
    return 1 if (args.check and changed) else 0


if __name__ == "__main__":
    sys.exit(main())
