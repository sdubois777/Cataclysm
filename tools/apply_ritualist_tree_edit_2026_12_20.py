"""The owner's Ritualist tree edit of 2026-12-20, in the Ritualist's tree file: apply it, or take it out for tests.

    python tools/apply_ritualist_tree_edit_2026_12_20.py            # write the sentences into docs/
    python tools/apply_ritualist_tree_edit_2026_12_20.py --check    # say whether docs/ holds them

WHAT IT WRITES. The node names and sentences the owner changed in `docs/Ritualist_Class_Tree_Final.json`, each as an
exact piece of text before and after. Nothing else in the file: the owner's copy also carried the editor's view
(canvas position and zoom, four nodes' drawn sizes) and wrote whole numbers without `.0`; those are not design and are
left as `development` held them. The rows behind the sentences are `tools/reapply_ritualist_tree_edit_workbook.py`'s.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against (`tools/tests/test_apply_demonic_tree_rework_2026_11_24.py`, `test_reapply_demonic_tree_rework_workbook.py`
and their siblings), and this edit renames and rewords nodes theirs wrote. They compare against copies with later
scripts taken out, made by `tools/tests/without_the_war_trees_rows.py`, which takes this one out first because it is
the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the
workbook the rows are put back as they were; a workbook that does not yet hold the edit's rows is left as it is,
because the workbook is written after the code merges (the batch order the coordinating session set on 2026-12-20).
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_demonic_tree_rework_workbook as rows_base  # noqa: E402
import reapply_ritualist_tree_edit_workbook as rows  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
TREE = "Ritualist_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: (before, after): exact pieces of the tree file, written with "\n" line breaks. Each must occur exactly once.
SENTENCES: tuple[tuple[str, str], ...] = (
    # ROOM FOR ONE MORE: wording only.
    ('"description": "+30 maximum Fervour, which is 30 more for your minions to reserve."',
     '"description": "+30 maximum Fervour."'),
    # THE SWARM BECOMES THE MADDENING SWARM. "Madness" capitalised and the trailing space dropped, as every other
    # sentence names an ailment.
    ('"name": "The Swarm",\n'
     '        "description": "When you or one of your minions kills an enemy, a new minion is summoned where it fell, '
     'if your Fervour has room for it."',
     '"name": "The Maddening Swarm",\n'
     '        "description": "Your minions have a 30% chance to inflict Madness on hit."'),
    # CAST FROM WARD BECOMES FOR THE HORDE, in the sentence the coordinating session ruled on 2026-12-20 from the owner's
    # "Instead you gain maximum Fervour equal to half of your maximum energy shield".
    ('"name": "Cast from Ward",\n'
     '            "description": "A skill may be paid for with Energy Shield when your mana is not enough."',
     '"name": "For the Horde",\n'
     '            "description": "You have no energy shield. Instead you gain maximum Fervour equal to half the maximum '
     'Energy Shield you would otherwise have."'),
    # PRESS-GANGED BECOMES HIVE MIND, in the owner's own sentence.
    ('"name": "Press-Ganged",\n'
     '        "description": "When one of your minions dies, a new minion is summoned where it died at no cost, no more '
     'than once every 10 seconds."',
     '"name": "Hive Mind",\n'
     '        "description": "All of your minions reserve 10 more fervour than they normally would, but each one '
     'replicates your auras."'),
    # DOMINION KEEPS ITS NAME AND TAKES THE OWNER'S NEW SENTENCE. The 10 m reach and the larger-of reserve were ruled by
    # the coordinating session the same day and live in the code, not the sentence.
    ('"name": "Dominion",\n'
     '        "description": "A blow that leaves a target below 65% health can take it, rather than below half."',
     '"name": "Dominion",\n'
     '        "description": "When one of your minions dies, it possesses the nearest non boss enemy. The possessed '
     'enemy reserves the same amount of fervour as the original minion."'),
    # QUICK WARD BECOMES RENEWING WARD, a name only: the owner gave "Quick Ward" to the Shadow tree's new keystone.
    ('"name": "Quick Ward",\n'
     '        "description": "+3% increased Energy Shield Regeneration per point."',
     '"name": "Renewing Ward",\n'
     '        "description": "+3% increased Energy Shield Regeneration per point."'),
)

#: The `Node Name` each node's rows carried before the edit, for putting the workbook back.
LABELS_BEFORE: dict[tuple[str, int], str] = {
    (rows.T + "keystone_b_kA", 0): "The Swarm",
    (rows.T + "capstone_50", 3): "Cast from Ward",
    (rows.T + "keystone_a_kB", 0): "Press-Ganged",
    (rows.T + "basic_c_stem1", 0): "Quick Ward",
}


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    crlf = "\r\n" in text
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        if crlf:
            find, put = find.replace("\n", "\r\n"), put.replace("\n", "\r\n")
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the tree file in `folder`; return whether anything was (or would be) written."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    newline = "\r\n" if "\r\n" in text else "\n"
    # A SENTENCE ALREADY WRITTEN IS LEFT ALONE, so the edit can be applied a node at a time; every other must be found
    # exactly once as it was.
    pending = tuple(pair for pair in SENTENCES if text.count(pair[1].replace("\n", newline)) != 1)
    if not pending:
        return False
    if not check_only:
        path.write_bytes(_swap(text, pending, backwards=False, where=str(path)).encode("utf-8"))
    return True


def take_out(workbook: pathlib.Path, folder: pathlib.Path) -> None:
    """Put the tree file in `folder`, and the workbook's rows if it holds them, back as before the edit."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    path.write_bytes(_swap(text, SENTENCES, backwards=True, where=str(path)).encode("utf-8"))

    reverse = tuple(rows_base.Change(c.node, c.option, (c.after,), c.before[0],
                                     LABELS_BEFORE.get((c.node, c.option)))
                    for c in rows.CHANGES)
    book = openpyxl.load_workbook(workbook)
    the_plan = rows_base.plan(book[rows_base.SHEET], reverse)
    if the_plan.changed:
        rows_base.write(book[rows_base.SHEET], the_plan)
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
