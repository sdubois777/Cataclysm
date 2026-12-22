"""What the owner's Necromancer tree edit of 2026-12-21 rewrote, for tests that read the generated tables.

WHY. The same reason as `without_the_berserker_tree_edit.py`, whose shape this has: tests hold an earlier script's rows and
sentences against `game/Data/PassiveEffects.csv` and `PassiveNodes.csv` (the Death finish's `test_death_finish_b_scripts.py`
and `test_death_remains_rows.py`), and the edit (`tools/reapply_necromancer_tree_edit_workbook.py` and
`tools/apply_necromancer_tree_edit_2026_12_21.py`) came after them and rewrote some of those rows and sentences. The workbook
and tree file copies those tests read have the edit taken out, first of all, by `without_the_every_point_pays_batch.docs()`
and `without_the_war_trees_rows.docs()`. The generated tables are not taken back, so a test reading one holds what the edit
left: `replaced` says which of an older script's rows are gone, and `sentence_before` gives the sentence it was written to.
"""

from __future__ import annotations

import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_necromancer_tree_edit_2026_12_21 as sentences  # noqa: E402
import reapply_necromancer_tree_edit_workbook as edit  # noqa: E402
from without_the_bulwark_tree_edit import _fields  # noqa: E402

#: Every (node, option) whose rows the edit rewrote; option 0 for a node with no options.
REPLACED = frozenset((node.key, node.option) for node in edit.NODES)

#: Every node the edit rewrote rows on, whatever the option.
REPLACED_NODES = frozenset(node.key for node in edit.NODES)


def rows_now(node: str, option: int = 0) -> tuple:
    """The rows the edit writes on `node` (and `option`)."""
    (found,) = [each.rows for each in edit.NODES if (each.key, each.option) == (node, option)]
    return found


def replaced(node: str, option: int, row) -> bool:
    """Whether an older script's `row` on `node` (and `option`) is gone from the generated table: true when the edit
    rewrote that node's rows and its own rows do not include it."""
    if (node, option) not in REPLACED:
        return False
    return _fields(row) not in {_fields(mine) for mine in rows_now(node, option)}


def sentence_now(sentence: str) -> str:
    """`sentence`, as an earlier script wrote it, as the repository holds it: the edit's own text where it rewrote it."""
    return next((after for before, after in sentences.WORDS if before == sentence), sentence)


def sentence_before(sentence: str) -> str:
    """`sentence`, as the repository holds it, before the edit: the edit's own old text where it rewrote it, else itself."""
    return next((before for before, after in sentences.WORDS if after == sentence), sentence)
