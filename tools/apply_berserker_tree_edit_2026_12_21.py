"""The Berserker tree edit of 2026-12-21, in the Berserker's tree file: apply it, or take it out for tests.

    python tools/apply_berserker_tree_edit_2026_12_21.py            # write the sentences into docs/
    python tools/apply_berserker_tree_edit_2026_12_21.py --check    # say whether docs/ holds them

WHAT IT WRITES. The sentences and two names of `docs/Berserker_Class_Tree_Final.json` the owner approved on 2026-12-21
("Yes, recommended"), with three additions the building session made so that no rule has to be found by testing: what
Thick Skin's barrier does beside Open Wounds, that an attack Unstoppable counts adds no more of them, and what Eternal
Hunger stops. Each is an exact piece of text before and after; nothing else in the file changes. The rows behind the
sentences are `tools/reapply_berserker_tree_edit_workbook.py`'s, and `docs/DECISIONS.md` has the record.

`take_out` IS FOR TESTS. Earlier scripts are held to reproduce the repository's files from the state they were written
against, and this edit rewrites rows and sentences theirs wrote. They compare against copies with later scripts taken
out, made by `tools/tests/without_the_war_trees_rows.py` and its siblings, which take this one out first because it is
the latest. A tree file that does not hold every sentence of the edit is refused rather than half undone. In the workbook
the rows are put back as they were; a workbook that does not yet hold the edit's rows is left as it is, because the
workbook is written after the code merges.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import reapply_berserker_tree_edit_workbook as rows  # noqa: E402

base = rows.base

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = REPO_ROOT / "docs"
TREE = "Berserker_Class_Tree_Final.json"


class EditError(Exception):
    """A file that does not hold what the edit expects, so it is refused rather than half changed."""


#: (before, after): exact pieces of the tree file. Each must occur exactly once.
SENTENCES: tuple[tuple[str, str], ...] = (
    # THE TWO RENAMES: each repeated another node's name (Open Wounds, Hair Trigger). The node ids stay.
    ('"name": "Open Wound"', '"name": "Gash"'),
    ('"name": "Hair-Trigger"', '"name": "Quickened Edge"'),
    # THICK SKIN.
    ('"description": "You gain 1% damage reduction for every 4% of your maximum Fervour you currently hold, up to '
     '25% at maximum Fervour."',
     '"description": "Each critical strike you deal adds 1% of your Maximum HP to a barrier, up to 20% of your '
     'Maximum HP. Damage you take removes the barrier before your health. The barrier is lost 4 seconds after your '
     'last critical strike. With Open Wounds, critical strikes and overleech fill one barrier: it holds up to 30%, and '
     'after those 4 seconds it decays as overleech does instead of being lost."'),
    # OVERWHELMING FORCE.
    ('"description": "Two-handed weapons only. When you attack at maximum Fervour, the force of the attack releases '
     'a shockwave that deals 30% of your attack damage per point to all enemies within 5 meters."',
     '"description": "Two-handed weapons only. When you attack at maximum Fervour, the force of the attack releases '
     'a shockwave that deals 30% of your attack damage to all enemies within 5 meters."'),
    # CRIMSON TIDE.
    ('"description": "+0.5% life leech on melee attacks per point. At 5 points: Life leech is applied instantly '
     'rather than over time. Every 10 Fervour you spend or drain generates a heal equal to 0.5% of your maximum HP '
     'per point."',
     '"description": "+0.5% life leech on melee attacks per point. Every 10 Fervour you spend or drain heals you for '
     '0.5% of your maximum HP per point. At 5 points: Life leech is applied instantly rather than over time."'),
    # IRON WILL.
    ('"description": "Your maximum HP bonus from all sources also increases your maximum Fervour by 1 point for '
     'every 2% maximum HP bonus you have."',
     '"description": "20% of the damage your hits deal beyond an enemy\'s remaining life is leeched as life. While '
     'you are leeching life, you cannot be stunned."'),
    # VITAL STRIKES (THE FIRST OATH, OPTION 3).
    ('"description": "While above 50% Fervour, all incoming damage is reduced by your current life leech '
     'percentage."',
     '"description": "Your attack at maximum Fervour is always a critical strike, and its life leech is increased by '
     '1% for every 2 maximum Fervour you have."'),
    # UNSTOPPABLE (THE SECOND OATH, OPTION 1).
    ('"description": "Two-handed weapons only. While above 75% Fervour you cannot be slowed, rooted, or knocked '
     'back."',
     '"description": "Two-handed weapons only. After an attack at maximum Fervour, your next attacks also count as '
     'attacks at maximum Fervour: one for every 25 maximum Fervour you have. Attacks counted this way do not add '
     'more."'),
    # CUT AND RUN (THE SECOND OATH, OPTION 2).
    ('"description": "Dual wield only. While in Frenzy, your movement speed is increased by 5% for each enemy within '
     'melee range."',
     '"description": "Dual wield only. While in Frenzy, each enemy you kill moves you to the nearest other enemy '
     'you can see within 6 metres of it."'),
    # CRIMSON PACT (THE THIRD OATH, OPTION 3).
    ('"description": "Your critical strike multiplier is increased by 10% for every 1% of life leech you have."',
     '"description": "Only your critical strikes leech life, and they leech twice as much."'),
    # ETERNAL HUNGER (THE FINAL OATH, OPTION 3).
    ('"description": "Life leech can heal you up to 100% above your Maximum HP. Health above your maximum decays at '
     '1% of your Maximum HP per second while you are not leeching, and damage you take removes it first. Your life '
     'leech is increased by 50%."',
     '"description": "Your life leech is doubled and applied instantly. You cannot recover life in any other way: '
     'regeneration, potions, healing and life on kill restore nothing, and neither do Undying, Crimson Tide or '
     'Feast."'),
)


def _swap(text: str, pairs, backwards: bool, where: str) -> str:
    for before, after in pairs:
        find, put = (after, before) if backwards else (before, after)
        count = text.count(find)
        if count != 1:
            raise EditError(f"{where}: expected one {find[:70]!r} and found {count}")
        text = text.replace(find, put)
    return text


def apply(folder: pathlib.Path = DOCS, check_only: bool = False) -> bool:
    """Write the edit into the tree file in `folder`; return whether anything was (or would be) written."""
    path = folder / TREE
    text = path.read_bytes().decode("utf-8")
    # A SENTENCE ALREADY WRITTEN IS LEFT ALONE; every other must be found exactly once as it was.
    pending = tuple(pair for pair in SENTENCES if text.count(pair[1]) != 1)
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
